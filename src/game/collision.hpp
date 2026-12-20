#pragma once

#include "assets/asset_pack.hpp"

// What the background of an area does to whoever touches it.
namespace gd::game {

enum class CellKind : std::uint8_t {
    Empty,
    Ladder,
    Solid,
    SolidAlternate, // Blocks like Solid; how the original tells the two apart is not known yet.
};

// The kind of background at a world pixel column and screen pixel row. Empty outside the area and
// outside the playfield. Requires a valid pack.
[[nodiscard]] CellKind cell_kind(const assets::AssetPack &pack, const assets::Area &area,
                                 int world_x, int y);

[[nodiscard]] constexpr bool is_solid(CellKind kind) {
    return kind == CellKind::Solid || kind == CellKind::SolidAlternate;
}

} // namespace gd::game
