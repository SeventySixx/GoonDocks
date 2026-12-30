#pragma once

#include "assets/asset_pack.hpp"
#include "core/screen.hpp"

#include <cstddef>
#include <span>
#include <cstdint>
#include <vector>

namespace gd {

// A logical screen of NES master colour indices, row by row. No SDL involved.
using IndexedImage = std::vector<std::uint8_t>;

// How many columns an image has: a screen's, or more in widescreen.
[[nodiscard]] inline int width_of(const IndexedImage &image) {
    return static_cast<int>(image.size() / kScreenHeight);
}

// The background of one screen of an area. Rows outside the playfield are black.
[[nodiscard]] IndexedImage draw_room(const assets::AssetPack &pack, const assets::Area &area,
                                     std::size_t screen);

// Draws one of the theme's blocks over a place of a screen: `block` counts them row by row.
void draw_block(const assets::AssetPack &pack, const assets::Area &area, std::size_t screen,
                std::size_t block, std::uint8_t id, IndexedImage &image);

// Draws 4x4 tiles of a screen's theme anywhere, cut at the edges of the image.
void draw_tiles(const assets::AssetPack &pack, const assets::Area &area, std::size_t screen,
                std::span<const std::uint8_t> numbers, std::uint8_t attribute, int left, int top,
                IndexedImage &image);

} // namespace gd
