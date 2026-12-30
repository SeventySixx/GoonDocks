#pragma once

#include "core/screen.hpp"

namespace gd {

// Square: one logical pixel is square. Ntsc: pixels are 8:7 wide, as on an NTSC television.
enum class PixelAspect { Square, Ntsc };

struct Viewport {
    int x = 0;
    int y = 0;
    int width = 0;
    int height = 0;

    friend bool operator==(const Viewport &, const Viewport &) = default;
};

// The logical width that fills an output of this size, at the integer scale its height allows:
// even, between the original's 256 and kWidestScreen.
[[nodiscard]] int widescreen_width(int output_width, int output_height, PixelAspect aspect);

// Centers the logical screen in the output using the largest integer scale that fits.
// Outputs smaller than the logical screen fall back to a fractional fit.
[[nodiscard]] Viewport compute_viewport(int output_width, int output_height, PixelAspect aspect,
                                        int screen_width = kScreenWidth);

} // namespace gd
