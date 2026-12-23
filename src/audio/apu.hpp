#pragma once

#include <array>
#include <cstdint>
#include <span>

// The console's sound chip as far as the game uses it: two pulse channels, the triangle and the
// noise, set through their registers and turned into samples. Not the sample channel.
namespace gd::audio {

class Apu {
public:
    explicit Apu(int sample_rate);

    // `reg` is the low byte of a register's address, $4000-$400F.
    void write(std::uint8_t reg, std::uint8_t value);
    // Lets the chip run for as long as these samples last, filling them.
    void render(std::span<float> samples);

private:
    struct Envelope {
        std::uint8_t control = 0; // Volume or decay period, constant and hold flags.
        std::uint8_t divider = 0;
        std::uint8_t decay = 0;
        bool start = false;
        [[nodiscard]] int volume() const;
        void clock();
    };
    struct Pulse {
        Envelope envelope;
        std::uint8_t sweep = 0;
        std::uint8_t sweep_divider = 0;
        bool sweep_reload = false;
        std::uint16_t period = 0;
        int timer = 0;
        int step = 0;
        int length = 0;
        [[nodiscard]] int target(bool ones_complement) const;
        [[nodiscard]] int output(bool ones_complement) const;
        void clock_sweep(bool ones_complement);
    };
    struct Triangle {
        std::uint8_t control = 0;
        std::uint16_t period = 0;
        int timer = 0;
        int step = 15; // Where its wave is at nothing: no click before the first note.
        int length = 0;
        int linear = 0;
        bool reload = false;
    };
    struct Noise {
        Envelope envelope;
        std::uint8_t mode = 0;
        int timer = 0;
        std::uint16_t shift = 1;
        int length = 0;
    };

    void cycle();
    void quarter_frame();
    void half_frame();
    [[nodiscard]] float mix() const;

    std::array<Pulse, 2> pulses_{};
    Triangle triangle_{};
    Noise noise_{};
    int frame_cycle_ = 0;
    double cycles_per_sample_;
    double owed_ = 0.0; // Cycles due for the samples produced so far.
    float input_ = 0.0F;
    float output_ = 0.0F; // Of the filter that takes away the constant part.
};

} // namespace gd::audio
