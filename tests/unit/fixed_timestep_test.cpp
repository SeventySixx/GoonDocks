#include "core/fixed_timestep.hpp"

#include <doctest/doctest.h>

using namespace std::chrono_literals;

TEST_CASE("timestep accumulates partial frames") {
    gd::FixedTimestep timestep(10ns, 5);
    CHECK(timestep.advance(9ns) == 0);
    CHECK(timestep.advance(1ns) == 1);
    CHECK(timestep.advance(25ns) == 2);
    CHECK(timestep.advance(5ns) == 1);
}

TEST_CASE("timestep drops the backlog after a stall") {
    gd::FixedTimestep timestep(10ns, 5);
    CHECK(timestep.advance(1003ns) == 5);
    CHECK(timestep.advance(7ns) == 1);
}

TEST_CASE("one hour of simulation runs at the NTSC rate") {
    gd::FixedTimestep timestep;
    long long steps = 0;
    for (int ms = 0; ms < 3'600'000; ++ms) {
        steps += timestep.advance(1ms);
    }
    CHECK(steps == 216355); // floor(3600 s * 39375000 / 655171)
}
