#pragma once

namespace gd {

// Logical resolution of the game, independent from the output window.
inline constexpr int kScreenWidth = 256;
inline constexpr int kScreenHeight = 240;
// The playfield of the widescreen mode goes no wider than this: 21:9 of square pixels.
inline constexpr int kWidestScreen = 560;

} // namespace gd
