#pragma once

#include <chrono>

namespace gd {

// NTSC NES frame rate is 39375000 / 655171 Hz (about 60.0988 Hz).
inline constexpr std::chrono::nanoseconds kSimulationStep{16'639'263};

// Turns variable wall-clock time into a whole number of fixed simulation steps.
class FixedTimestep {
public:
    explicit FixedTimestep(std::chrono::nanoseconds step = kSimulationStep, int max_steps = 5);

    // Adds elapsed time and returns how many steps to simulate now. After a long stall the
    // backlog beyond max_steps is dropped, so the game slows down instead of spiralling.
    [[nodiscard]] int advance(std::chrono::nanoseconds elapsed);

private:
    std::chrono::nanoseconds step_;
    std::chrono::nanoseconds accumulated_{0};
    int max_steps_;
};

} // namespace gd
