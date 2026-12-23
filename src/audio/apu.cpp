#include "audio/apu.hpp"

namespace gd::audio {
namespace {

constexpr double kClock = 1789772.7; // Of the NTSC console's processor.
// The frame counter in the five-step mode the game sets.
constexpr int kFirstQuarter = 7457;
constexpr int kFirstHalf = 14913;
constexpr int kThirdQuarter = 22371;
constexpr int kLastHalf = 37281;
constexpr int kSequence = 37282;
constexpr float kHighPass = 0.995F;

constexpr std::array<std::uint8_t, 32> kLengths{
    10, 254, 20, 2,  40, 4,  80, 6,  160, 8,  60, 10, 14, 12, 26, 14,
    12, 16,  24, 18, 48, 20, 96, 22, 192, 24, 72, 26, 16, 28, 32, 30};
constexpr std::array<std::array<int, 8>, 4> kDuties{{{0, 1, 0, 0, 0, 0, 0, 0},
                                                     {0, 1, 1, 0, 0, 0, 0, 0},
                                                     {0, 1, 1, 1, 1, 0, 0, 0},
                                                     {1, 0, 0, 1, 1, 1, 1, 1}}};
constexpr std::array<int, 16> kNoisePeriods{4,   8,   16,  32,  64,  96,   128,  160,
                                            202, 254, 380, 508, 762, 1016, 2034, 4068};

constexpr std::uint8_t kConstant = 0x10;
constexpr std::uint8_t kHold = 0x20;
constexpr std::uint8_t kTriangleHold = 0x80;
constexpr std::uint8_t kShortNoise = 0x80;

} // namespace

int Apu::Envelope::volume() const {
    return (control & kConstant) != 0 ? control & 0x0F : decay;
}

void Apu::Envelope::clock() {
    if (start) {
        start = false;
        decay = 15;
        divider = control & 0x0F;
    } else if (divider > 0) {
        --divider;
    } else {
        divider = control & 0x0F;
        if (decay > 0) {
            --decay;
        } else if ((control & kHold) != 0) {
            decay = 15;
        }
    }
}

int Apu::Pulse::target(bool ones_complement) const {
    const int change = period >> (sweep & 0x07);
    if ((sweep & 0x08) == 0) {
        return period + change;
    }
    return period - change - (ones_complement ? 1 : 0);
}

int Apu::Pulse::output(bool ones_complement) const {
    if (length == 0 || period < 8 || target(ones_complement) > 0x7FF) {
        return 0;
    }
    const auto duty = static_cast<std::size_t>(envelope.control >> 6);
    return kDuties[duty][static_cast<std::size_t>(step)] * envelope.volume();
}

void Apu::Pulse::clock_sweep(bool ones_complement) {
    const bool enabled = (sweep & 0x80) != 0 && (sweep & 0x07) != 0;
    if (sweep_divider == 0 && enabled && period >= 8) {
        const int next = target(ones_complement);
        if (next >= 0 && next <= 0x7FF) {
            period = static_cast<std::uint16_t>(next);
        }
    }
    if (sweep_divider == 0 || sweep_reload) {
        sweep_divider = (sweep >> 4) & 0x07;
        sweep_reload = false;
    } else {
        --sweep_divider;
    }
}

Apu::Apu(int sample_rate) : cycles_per_sample_(kClock / sample_rate) {}

void Apu::write(std::uint8_t reg, std::uint8_t value) {
    if (reg < 0x08) {
        Pulse &pulse = pulses_[reg >> 2];
        switch (reg & 3) {
        case 0:
            pulse.envelope.control = value;
            break;
        case 1:
            pulse.sweep = value;
            pulse.sweep_reload = true;
            break;
        case 2:
            pulse.period = static_cast<std::uint16_t>((pulse.period & 0x700) | value);
            break;
        default:
            pulse.period =
                static_cast<std::uint16_t>((pulse.period & 0xFF) | ((value & 0x07) << 8));
            pulse.length = kLengths[value >> 3];
            pulse.step = 0;
            pulse.envelope.start = true;
            break;
        }
        return;
    }
    switch (reg) {
    case 0x08:
        triangle_.control = value;
        break;
    case 0x0A:
        triangle_.period = static_cast<std::uint16_t>((triangle_.period & 0x700) | value);
        break;
    case 0x0B:
        triangle_.period =
            static_cast<std::uint16_t>((triangle_.period & 0xFF) | ((value & 0x07) << 8));
        triangle_.length = kLengths[value >> 3];
        triangle_.reload = true;
        break;
    case 0x0C:
        noise_.envelope.control = value;
        break;
    case 0x0E:
        noise_.mode = value;
        break;
    case 0x0F:
        noise_.length = kLengths[value >> 3];
        noise_.envelope.start = true;
        break;
    default:
        break;
    }
}

void Apu::quarter_frame() {
    for (Pulse &pulse : pulses_) {
        pulse.envelope.clock();
    }
    noise_.envelope.clock();
    if (triangle_.reload) {
        triangle_.linear = triangle_.control & 0x7F;
    } else if (triangle_.linear > 0) {
        --triangle_.linear;
    }
    if ((triangle_.control & kTriangleHold) == 0) {
        triangle_.reload = false;
    }
}

void Apu::half_frame() {
    for (std::size_t i = 0; i < pulses_.size(); ++i) {
        Pulse &pulse = pulses_[i];
        if (pulse.length > 0 && (pulse.envelope.control & kHold) == 0) {
            --pulse.length;
        }
        pulse.clock_sweep(i == 0);
    }
    if (triangle_.length > 0 && (triangle_.control & kTriangleHold) == 0) {
        --triangle_.length;
    }
    if (noise_.length > 0 && (noise_.envelope.control & kHold) == 0) {
        --noise_.length;
    }
}

void Apu::cycle() {
    ++frame_cycle_;
    if (frame_cycle_ == kFirstQuarter || frame_cycle_ == kThirdQuarter) {
        quarter_frame();
    } else if (frame_cycle_ == kFirstHalf || frame_cycle_ == kLastHalf) {
        quarter_frame();
        half_frame();
    } else if (frame_cycle_ >= kSequence) {
        frame_cycle_ = 0;
    }
    for (Pulse &pulse : pulses_) {
        if (pulse.timer == 0) {
            pulse.timer = 2 * (pulse.period + 1) - 1;
            pulse.step = (pulse.step + 1) % 8;
        } else {
            --pulse.timer;
        }
    }
    if (triangle_.timer == 0) {
        triangle_.timer = triangle_.period;
        // The very high tones it cannot sound are left still.
        if (triangle_.length > 0 && triangle_.linear > 0 && triangle_.period >= 2) {
            triangle_.step = (triangle_.step + 1) % 32;
        }
    } else {
        --triangle_.timer;
    }
    if (noise_.timer == 0) {
        noise_.timer = kNoisePeriods[noise_.mode & 0x0F] - 1;
        const int tap = (noise_.mode & kShortNoise) != 0 ? 6 : 1;
        const int feedback = (noise_.shift ^ (noise_.shift >> tap)) & 1;
        noise_.shift = static_cast<std::uint16_t>((noise_.shift >> 1) | (feedback << 14));
    } else {
        --noise_.timer;
    }
}

float Apu::mix() const {
    const int pulses = pulses_[0].output(true) + pulses_[1].output(false);
    const int step = triangle_.step;
    const int triangle = step < 16 ? 15 - step : step - 16;
    const int noise =
        noise_.length > 0 && (noise_.shift & 1) == 0 ? noise_.envelope.volume() : 0;
    const double other = triangle / 8227.0 + noise / 12241.0;
    const double pulse_out = pulses == 0 ? 0.0 : 95.88 / (8128.0 / pulses + 100.0);
    const double other_out = other == 0.0 ? 0.0 : 159.79 / (1.0 / other + 100.0);
    return static_cast<float>(pulse_out + other_out);
}

void Apu::render(std::span<float> samples) {
    for (float &sample : samples) {
        owed_ += cycles_per_sample_;
        float sum = 0.0F;
        int cycles = 0;
        for (; owed_ >= 1.0; owed_ -= 1.0) {
            cycle();
            sum += mix();
            ++cycles;
        }
        const float level = cycles > 0 ? sum / static_cast<float>(cycles) : input_;
        output_ = kHighPass * (output_ + level - input_);
        input_ = level;
        sample = output_;
    }
}

} // namespace gd::audio
