#pragma once

#include "assets/asset_pack.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

// The original's sound driver: it turns the sounds asked for and their data, imported from the
// ROM, into writes to the registers of the console's sound chip, once a frame.
namespace gd::audio {

// A write to one of the registers $4000-$400F; `reg` is the low byte of its address.
struct RegisterWrite {
    std::uint8_t reg = 0;
    std::uint8_t value = 0;

    friend bool operator==(const RegisterWrite &, const RegisterWrite &) = default;
};

inline constexpr std::uint8_t kSilence = 0x60; // Stops everything.
inline constexpr std::size_t kSlots = 6;

class SoundDriver {
public:
    // The data must outlive the driver.
    explicit SoundDriver(const assets::SoundData &data) : data_(data) {}

    // Starts a sound, unless something more important holds its channel.
    void play(std::uint8_t id, std::vector<RegisterWrite> &out);
    // Starts it once no effect is playing, as the original waits for a door to be heard. Asking
    // for silence at once forgets what waits.
    void play_after_effects(std::uint8_t id) { waiting_.push_back(id); }
    // One frame.
    void tick(std::vector<RegisterWrite> &out);
    // While the game is paused only the effects go on.
    void set_paused(bool paused);
    // While the player dies only a few sounds are let in.
    void set_restricted(bool restricted) { restricted_ = restricted; }

private:
    // Two pulse channels, triangle and noise for the tracks; then the two pulses for effects,
    // which silence the tracks' while they last.
    struct Slot {
        std::uint8_t sound = 0; // Playing, or 0.
        std::uint8_t timer = 0;
        std::uint16_t at = 0;
        std::uint16_t back = 0; // Where a called passage returns to.
        std::uint8_t loops = 0;
        std::uint8_t flags = 0;
        std::uint8_t high = 0; // Last written to the period's high register.
        std::uint8_t instrument = 0;
        std::uint8_t volume = 0; // Last written to the first register.
        std::uint8_t unit = 0;   // Frames a note of length 0 lasts.
        std::uint8_t octave = 0;
        std::uint8_t envelope = 0;
        std::uint8_t attack = 0;
        std::uint8_t decay = 0;
    };

    [[nodiscard]] std::uint8_t byte(std::uint16_t address) const;
    [[nodiscard]] std::uint16_t word(std::uint16_t address) const;
    [[nodiscard]] bool taken(std::size_t slot) const;
    void write(std::size_t slot, int offset, std::uint8_t value,
               std::vector<RegisterWrite> &out) const;
    void start(std::uint8_t id, std::size_t slot, std::uint16_t at,
               std::vector<RegisterWrite> &out);
    void step(std::size_t slot, std::vector<RegisterWrite> &out);
    void finish(std::size_t slot, std::vector<RegisterWrite> &out);
    void restore(std::size_t slot, std::vector<RegisterWrite> &out);
    void effect(std::size_t slot, std::uint16_t at, std::vector<RegisterWrite> &out);
    // False when the command changed the octave and reading goes on at `at`.
    [[nodiscard]] bool note(std::size_t slot, std::uint16_t &at, std::vector<RegisterWrite> &out);
    void set_period(std::size_t slot, std::uint8_t high, std::uint8_t low,
                    std::vector<RegisterWrite> &out);
    void fade(std::size_t slot, std::vector<RegisterWrite> &out);

    const assets::SoundData &data_;
    std::array<Slot, kSlots> slots_{};
    std::array<std::uint8_t, 2> low_{}; // Of the tracks' pulse periods, to restore them.
    bool paused_ = false;
    bool silence_due_ = false; // Set when the pause begins or ends.
    bool restricted_ = false;
    std::vector<std::uint8_t> waiting_;
};

} // namespace gd::audio
