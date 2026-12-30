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

TEST_CASE("widescreen fills the window at the scale of its height, within limits") {
    using gd::widescreen_width;
    CHECK(widescreen_width(1280, 720, PixelAspect::Square) == 426);
    CHECK(widescreen_width(1920, 1080, PixelAspect::Square) == 480);
    CHECK(widescreen_width(1920, 1080, PixelAspect::Ntsc) == 420);
    CHECK(widescreen_width(768, 720, PixelAspect::Square) == 256);  // Never under the original.
    CHECK(widescreen_width(5000, 720, PixelAspect::Square) == 560); // Nor over 21:9.
    CHECK(compute_viewport(1280, 720, PixelAspect::Square, 426) == Viewport{1, 0, 1278, 720});
}
