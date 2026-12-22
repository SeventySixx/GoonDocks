#pragma once

#include "assets/asset_pack.hpp"
#include "core/screen.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace gd {

// A logical screen of NES master colour indices, row by row. No SDL involved.
using IndexedImage = std::vector<std::uint8_t>;

// The background of one screen of an area. Rows outside the playfield are black.
[[nodiscard]] IndexedImage draw_room(const assets::AssetPack &pack, const assets::Area &area,
                                     std::size_t screen);

// Draws one of the theme's blocks over a place of a screen: `block` counts them row by row.
void draw_block(const assets::AssetPack &pack, const assets::Area &area, std::size_t screen,
                std::size_t block, std::uint8_t id, IndexedImage &image);

} // namespace gd
