#include "core/viewport.hpp"

#include <doctest/doctest.h>

using gd::compute_viewport;
using gd::PixelAspect;
using gd::Viewport;

TEST_CASE("viewport uses the largest integer scale and centers") {
    CHECK(compute_viewport(1920, 1080, PixelAspect::Square) == Viewport{448, 60, 1024, 960});
    CHECK(compute_viewport(256, 240, PixelAspect::Square) == Viewport{0, 0, 256, 240});
}

TEST_CASE("viewport widens pixels for the NTSC aspect") {
    CHECK(compute_viewport(1920, 1080, PixelAspect::Ntsc) == Viewport{375, 60, 1170, 960});
}

TEST_CASE("viewport shrinks when the output is smaller than the screen") {
    CHECK(compute_viewport(128, 240, PixelAspect::Square) == Viewport{0, 60, 128, 120});
}
