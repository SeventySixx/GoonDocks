#include "audio/sound_driver.hpp"

#include <algorithm>
#include <utility>

namespace gd::audio {
namespace {

// Slots.
constexpr std::size_t kTriangle = 2;
constexpr std::size_t kNoise = 3;
constexpr std::size_t kFirstEffect = 4;
constexpr std::array<int, kSlots> kRegisters{0x0, 0x4, 0x8, 0xC, 0x0, 0x4};

// Flags of a slot.
constexpr std::uint8_t kTrack = 0x01;   // Its data are notes, not register values.
constexpr std::uint8_t kCalled = 0x08;  // Inside a called passage.
constexpr std::uint8_t kDetuned = 0x10; // One step up in period.
constexpr std::uint8_t kSwept = 0x80;

// Commands in the data.
constexpr std::uint8_t kCall = 0xFD;
constexpr std::uint8_t kLoop = 0xFE;
constexpr std::uint8_t kEnd = 0xFF;
constexpr std::uint8_t kEffectSweep = 0x10;
constexpr std::uint8_t kEffectDetune = 0x11;
constexpr std::uint8_t kEffectSet = 0x20;  // High nibble: duration and volume follow.
constexpr std::uint8_t kEscape = 0xF8;     // The next byte is a value, whatever it looks like.
constexpr std::uint8_t kInstrument = 0xD0; // High nibble.
constexpr std::uint8_t kOctave = 0xE0;     // High nibble.
constexpr std::uint8_t kTrackDetune = 0xE8;
constexpr std::uint8_t kPlaySecond = 0xE9;
constexpr std::uint8_t kPlayFirst = 0xEA;
constexpr std::uint8_t kTrackSweep = 0xF0;
constexpr int kRest = 0x0C; // High nibble of a note.

constexpr std::uint8_t kConstantVolume = 0x10;
constexpr std::uint8_t kQuiet = 0x30;      // Volume 0, held.
constexpr std::uint8_t kLengthLoad = 0x08; // With the high period bits: the longest length.
constexpr std::uint8_t kSlowDecay = 0x0F;
constexpr int kTopOctave = 4;

constexpr std::uint8_t kPauseSound = 0x5F;
constexpr std::uint8_t kTyping = 0x03;
constexpr std::uint8_t kGameOverTune = 0x59;
constexpr std::uint8_t kRepeatable = 0x06;    // Not restarted while it plays.
constexpr std::uint8_t kForced = 0x67;        // Takes its channel whatever plays there.
constexpr std::uint8_t kEffectChannel = 0x10; // In a record: the first effects' slot.
constexpr std::uint8_t kSecondEffectChannel = 0x14;
// Jingles followed by the music of where the player is.
constexpr std::uint8_t kJingle = 0x0F;
constexpr std::uint8_t kAfterJingle = 0x3E;
constexpr std::uint8_t kOtherJingle = 0x12;
constexpr std::uint8_t kAfterOtherJingle = 0x41;

constexpr std::array<std::uint8_t, 5> kStopsFirst{0x37, 0x2C, 0x15, 0x0F, 0x12};
constexpr std::array<std::uint8_t, 12> kLetInWhileDying{
    0x60, 0x37, 0x59, 0x03, 0x3B, 0x01, 0x02, 0x04, 0x05, 0x06, 0x44, 0x5F};

template <std::size_t N>
[[nodiscard]] bool among(std::uint8_t id, const std::array<std::uint8_t, N> &ids) {
    return std::find(ids.begin(), ids.end(), id) != ids.end();
}

[[nodiscard]] std::uint8_t add(std::uint16_t a, int b) {
    return static_cast<std::uint8_t>(a + b);
}

[[nodiscard]] std::uint16_t after(std::uint16_t at, int bytes) {
    return static_cast<std::uint16_t>(at + bytes);
}

} // namespace

std::uint8_t SoundDriver::byte(std::uint16_t address) const {
    const std::size_t offset = static_cast<std::size_t>(address) - data_.base;
    return address >= data_.base && offset < data_.bytes.size() ? data_.bytes[offset] : kEnd;
}

std::uint16_t SoundDriver::word(std::uint16_t address) const {
    return static_cast<std::uint16_t>(byte(address) | byte(after(address, 1)) << 8);
}

bool SoundDriver::taken(std::size_t slot) const {
    return slot < 2 && slots_[kFirstEffect + slot].sound != 0;
}

void SoundDriver::write(std::size_t slot, int offset, std::uint8_t value,
                        std::vector<RegisterWrite> &out) const {
    if (!taken(slot)) {
        out.push_back({add(static_cast<std::uint16_t>(kRegisters[slot]), offset), value});
    }
}

void SoundDriver::set_paused(bool paused) {
    silence_due_ = silence_due_ || paused != paused_;
    paused_ = paused;
}

void SoundDriver::play(std::uint8_t id, std::vector<RegisterWrite> &out) {
    Slot &first = slots_[kFirstEffect];
    Slot &second = slots_[kFirstEffect + 1];
    // The original types no sound while the triangle plays the game over tune.
    if (id == kTyping && slots_[kTriangle].sound == kGameOverTune) {
        return;
    }
    if (id == kSilence) {
        waiting_.clear();
        first.sound = 0;
        second.sound = 0;
    } else if (id == kRepeatable && first.sound == id) {
        return;
    }
    // The pause's own sound is let through as well: the list has it last.
    if (restricted_ && !among(id, kLetInWhileDying)) {
        return;
    }
    if (among(id, kStopsFirst)) {
        play(kSilence, out);
    }
    // Three bytes a sound: channel and count of further records, then where the data are.
    const auto record = after(data_.base, 3 * id);
    const int further = byte(record) >> 6;
    for (int i = 0; i <= further; ++i) {
        const auto entry = after(record, 3 * i);
        std::uint8_t channel = byte(entry) & 0x3F;
        // A sound that already plays as an effect goes back where it is; the original looks
        // only for the first record.
        if (i == 0 && id == first.sound) {
            channel = kEffectChannel;
        } else if (i == 0 && id == second.sound) {
            channel = kSecondEffectChannel;
        } else if (id != kForced && channel == kEffectChannel && first.sound != 0 &&
                   first.sound >= id) {
            continue;
        }
        const std::size_t slot = std::min<std::size_t>(channel >> 2, kSlots - 1);
        if (id != 0 && id < slots_[slot].sound) {
            continue;
        }
        start(id, slot, word(after(entry, 1)), out);
        if (slots_[slot].sound == 0) {
            id = 0; // Empty data: nothing further plays.
        }
    }
}

void SoundDriver::start(std::uint8_t id, std::size_t slot, std::uint16_t at,
                        std::vector<RegisterWrite> &out) {
    Slot &channel = slots_[slot];
    channel.sound = 0;
    channel.at = at;
    channel.timer = 1;
    channel.loops = 0;
    if (slot < 2) {
        low_[slot] = 0;
    }
    if (slot != kTriangle) {
        channel.high = 0;
    }
    std::uint8_t sound = id;
    if (slot != kNoise) {
        const std::uint8_t lead = byte(at);
        if (lead == 0) {
            sound = 0;
        }
        channel.flags = (lead & 0xF0) == kEffectSet ? 0 : kTrack;
    }
    // Quiet the channel, unless an effect holds it.
    if (!(slot < 2 && slots_[kFirstEffect + slot].sound != 0)) {
        const std::uint8_t value = slot == kTriangle ? 0 : kQuiet;
        const auto base = static_cast<std::uint16_t>(kRegisters[slot]);
        out.push_back({add(base, 0), value});
        out.push_back({add(base, 1), value});
    }
    channel.sound = sound;
}

void SoundDriver::restore(std::size_t slot, std::vector<RegisterWrite> &out) {
    const Slot &channel = slots_[slot];
    const auto base = static_cast<std::uint16_t>(kRegisters[slot]);
    out.push_back({add(base, 1), 0});
    out.push_back({add(base, 2), low_[slot]});
    out.push_back({add(base, 3), channel.high});
    out.push_back({add(base, 0), paused_ ? static_cast<std::uint8_t>(channel.volume & 0xF0)
                                         : channel.volume});
}

void SoundDriver::tick(std::vector<RegisterWrite> &out) {
    // Coming out of the pause the game itself (7:E3F0) quiets the first pulse and writes to the
    // triangle's register what the second effect last wrote as its volume.
    if (silence_due_ && !paused_) {
        out.push_back({0x0, kQuiet});
        out.push_back({0x8, slots_[kFirstEffect + 1].volume});
    }
    if (!waiting_.empty() && !paused_ && slots_[kFirstEffect].sound == 0 &&
        slots_[kFirstEffect + 1].sound == 0) {
        // Silence comes first among them, and would forget the rest.
        const std::vector<std::uint8_t> due = std::move(waiting_);
        waiting_.clear();
        for (const std::uint8_t id : due) {
            play(id, out);
        }
    }
    if (silence_due_) {
        if (paused_) {
            out.push_back({0x0, kQuiet});
            out.push_back({0x4, kQuiet});
            out.push_back({0xC, kQuiet});
            out.push_back({0x8, 0});
        } else {
            for (std::size_t slot = 0; slot < 2; ++slot) {
                if (slots_[kFirstEffect + slot].sound != kPauseSound) {
                    restore(slot, out);
                }
            }
            silence_due_ = false;
        }
    }
    for (std::size_t slot = 0; slot < kSlots; ++slot) {
        if (slots_[slot].sound != 0) {
            step(slot, out);
        }
    }
}

void SoundDriver::step(std::size_t slot, std::vector<RegisterWrite> &out) {
    Slot &channel = slots_[slot];
    if (paused_) {
        // The first slot to come here only ends the silencing.
        if (silence_due_) {
            silence_due_ = false;
            return;
        }
        if (slot < kFirstEffect) {
            return;
        }
    }
    if (--channel.timer != 0) {
        fade(slot, out);
        return;
    }
    std::uint16_t at = channel.at;
    // Jumps and octaves are read through; the bound only guards against broken data.
    for (int guard = 0; guard < 256; ++guard) {
        const std::uint8_t command = byte(at);
        if (command == kCall) {
            channel.flags |= kCalled;
            channel.back = after(at, 3);
            at = word(after(at, 1));
        } else if (command == kLoop) {
            const std::uint8_t times = byte(after(at, 1));
            std::uint8_t done = add(channel.loops, 1);
            if (done == times) {
                channel.loops = 0;
                at = after(at, 4);
            } else {
                // A count of $FF is never reached: for ever.
                if ((add(done, -times) & 0x80) == 0) {
                    done = add(done, -1);
                }
                channel.loops = done;
                at = word(after(at, 2));
            }
        } else if (command == kEnd && slot != kNoise && (channel.flags & kCalled) != 0) {
            channel.flags = static_cast<std::uint8_t>(channel.flags & ~kCalled);
            at = channel.back;
        } else if (command == kEnd) {
            finish(slot, out);
            return;
        } else if (slot != kNoise && (channel.flags & kTrack) != 0) {
            if (note(slot, at, out)) {
                return;
            }
            continue;
        } else {
            effect(slot, at, out);
            return;
        }
        channel.at = at;
        channel.timer = 0;
    }
    channel.sound = 0;
}

void SoundDriver::finish(std::size_t slot, std::vector<RegisterWrite> &out) {
    Slot &channel = slots_[slot];
    const std::uint8_t ended = channel.sound;
    channel.sound = 0;
    if (ended == kJingle) {
        play(kAfterJingle, out);
    } else if (ended == kOtherJingle) {
        play(kAfterOtherJingle, out);
    } else if (slot >= kFirstEffect && slots_[slot - kFirstEffect].sound != 0) {
        restore(slot - kFirstEffect, out);
    } else {
        // The original writes the sound's number to the triangle.
        std::uint8_t value = ended;
        if (slot != kTriangle) {
            channel.high = 0;
            value = kQuiet;
        }
        if (slot != kNoise) {
            channel.flags = 0;
        }
        write(slot, 0, value, out);
    }
}

void SoundDriver::effect(std::size_t slot, std::uint16_t at, std::vector<RegisterWrite> &out) {
    Slot &channel = slots_[slot];
    for (;;) {
        if ((byte(at) & 0xF0) == kEffectSet) {
            channel.unit = byte(at) & 0x0F;
            const std::uint8_t value = byte(after(at, 1));
            write(slot, 0, value, out);
            if (slot != kTriangle) {
                channel.volume = value;
            }
            at = after(at, 2);
        }
        channel.timer = channel.unit;
        if (slot == kTriangle || byte(at) != kEffectDetune) {
            break;
        }
        channel.flags |= kDetuned;
        at = after(at, 1);
    }
    if (slot != kTriangle) {
        if (byte(at) == kEffectSweep) {
            write(slot, 1, byte(after(at, 1)), out);
            channel.flags |= kSwept;
            at = after(at, 2);
        }
        if ((channel.volume & kConstantVolume) != 0) {
            if (byte(at) == kEscape) {
                at = after(at, 1);
            }
            channel.volume =
                static_cast<std::uint8_t>((channel.volume & 0xF0) | (byte(at) >> 4));
            write(slot, 0, channel.volume, out);
        }
    }
    set_period(slot, byte(at) & 0x07, byte(after(at, 1)), out);
    channel.at = after(at, 2);
}

bool SoundDriver::note(std::size_t slot, std::uint16_t &at, std::vector<RegisterWrite> &out) {
    Slot &channel = slots_[slot];
    for (;;) {
        if ((byte(at) & 0xF0) == kInstrument) {
            channel.unit = byte(at) & 0x0F;
            channel.instrument = byte(after(at, 1));
            at = after(at, 2);
            if (slot != kTriangle) {
                channel.attack = byte(at) >> 4;
                channel.decay = byte(at) & 0x0F;
                at = after(at, 1);
            }
        }
        if (slot != kTriangle && byte(at) == kTrackSweep) {
            write(slot, 1, byte(after(at, 1)), out);
            channel.flags |= kSwept;
            at = after(at, 2);
        }
        while (byte(at) == kPlaySecond || byte(at) == kPlayFirst) {
            play(byte(at) == kPlaySecond ? 2 : 1, out);
            at = after(at, 1);
        }
        if (byte(at) != kTrackDetune) {
            break;
        }
        channel.flags |= kDetuned;
        at = after(at, 1);
    }
    const std::uint8_t command = byte(at);
    if ((command & 0xF0) == kOctave) {
        channel.octave = command & 0x0F;
        at = after(at, 1);
        return false;
    }
    channel.at = after(at, 1);

    // The low nibble is the length less one, in units; the original's sum keeps the carry.
    int length = channel.unit;
    int carry = 0;
    for (int i = command & 0x0F; i > 0; --i) {
        const int sum = length + channel.unit + carry;
        carry = sum > 0xFF ? 1 : 0;
        length = sum & 0xFF;
    }
    channel.timer = static_cast<std::uint8_t>(length);

    const int pitch = command >> 4;
    if (pitch == kRest) {
        std::uint8_t value = 0;
        if (slot != kTriangle) {
            value = kQuiet;
            channel.volume = value;
        }
        write(slot, 0, value, out);
        return true;
    }
    if (slot != kTriangle) {
        channel.envelope = add(channel.timer, channel.attack);
        channel.volume = channel.instrument;
    }
    write(slot, 0, channel.instrument, out);
    const int shift = std::max(kTopOctave - channel.octave, 0);
    const int period =
        data_.periods[std::min<std::size_t>(static_cast<std::size_t>(pitch),
                                            data_.periods.size() - 1)] >>
        shift;
    set_period(slot, static_cast<std::uint8_t>(period >> 8), static_cast<std::uint8_t>(period),
               out);
    return true;
}

void SoundDriver::set_period(std::size_t slot, std::uint8_t high, std::uint8_t low,
                             std::vector<RegisterWrite> &out) {
    Slot &channel = slots_[slot];
    if (slot < 2 && (channel.flags & kDetuned) != 0) {
        low = add(low, 1);
        high = add(high, low == 0 ? 1 : 0);
    }
    high |= kLengthLoad;
    // Writing the high register restarts the wave: an unchanged one is left alone where it can be.
    bool wanted = true;
    if (slot != kTriangle) {
        if (high != channel.high) {
            channel.high = high;
        } else if (slot == kNoise || ((channel.volume & kConstantVolume) != 0 &&
                                      (channel.flags & kSwept) == 0)) {
            wanted = false;
        }
    }
    if (wanted) {
        write(slot, 3, high, out);
    }
    if (slot < 2) {
        low_[slot] = low;
    }
    write(slot, 2, low, out);
}

// Between notes, a track's volume falls: at the note's start for the frames of its attack, and
// again when it has fewer frames left than its decay.
void SoundDriver::fade(std::size_t slot, std::vector<RegisterWrite> &out) {
    Slot &channel = slots_[slot];
    if (slot == kNoise || slot == kTriangle || (channel.flags & kTrack) == 0 ||
        (byte(after(channel.at, -1)) & 0xF0) == kRest << 4 ||
        (channel.volume & kConstantVolume) == 0) {
        return;
    }
    channel.envelope = add(channel.envelope, -1);
    if (channel.envelope == channel.timer) {
        if (channel.envelope > channel.decay) {
            return;
        }
    } else {
        channel.envelope = add(channel.envelope, -1);
    }
    if (channel.decay == kSlowDecay && (channel.timer & 3) != 0) {
        return;
    }
    if ((channel.volume & 0x0F) == 0) {
        return;
    }
    channel.volume = add(channel.volume, -1);
    write(slot, 0, channel.volume, out);
}

} // namespace gd::audio
