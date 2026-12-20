#include "core/fixed_timestep.hpp"

namespace gd {

FixedTimestep::FixedTimestep(std::chrono::nanoseconds step, int max_steps)
    : step_(step), max_steps_(max_steps) {}

int FixedTimestep::advance(std::chrono::nanoseconds elapsed) {
    accumulated_ += elapsed;
    int steps = 0;
    while (accumulated_ >= step_ && steps < max_steps_) {
        accumulated_ -= step_;
        ++steps;
    }
    if (accumulated_ >= step_) {
        accumulated_ %= step_;
    }
    return steps;
}

} // namespace gd
