#pragma once

#include "assets/asset_pack.hpp"

#include <cstddef>

// Read-only queries on the world described by an asset pack.
namespace gd::game {

inline constexpr int kTileSize = 8;
inline constexpr int kScreenTilesWide = assets::kScreenColumns * assets::kBlockTiles;
inline constexpr int kBlockRowTiles = assets::kBlockTiles;
// Screen tile rows covered by the playfield grid: it starts at row 4, and the status bar hides
// its first two rows.
inline constexpr int kPlayfieldGridRow = 4;
inline constexpr int kFirstPlayfieldRow = 6;
inline constexpr int kLastPlayfieldRow = 27;

struct Cell {
    std::uint8_t tile = 0;    // Background tile, 0-255.
    std::uint8_t palette = 0; // Background palette, 0-3.
};

// The background at a screen tile position. Requires a valid pack, screen < area.screens.size(),
// tile_x in [0, 32) and tile_y in [kFirstPlayfieldRow, kLastPlayfieldRow].
[[nodiscard]] Cell playfield_cell(const assets::AssetPack &pack, const assets::Area &area,
                                  std::size_t screen, int tile_x, int tile_y);

// The graphics available while a theme is on screen, as the original composes them.
[[nodiscard]] std::array<assets::Tile, assets::kTileCount>
compose_tiles(const assets::AssetPack &pack, const assets::Theme &theme);

[[nodiscard]] const assets::Palette *find_palette(const assets::AssetPack &pack, std::uint8_t id);

} // namespace gd::game
