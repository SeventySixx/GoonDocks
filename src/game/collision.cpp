#include "game/collision.hpp"

#include "core/screen.hpp"
#include "game/level.hpp"

namespace gd::game {

CellKind cell_kind(const assets::AssetPack &pack, const assets::Area &area, int world_x, int y) {
    const int screen = world_x / kScreenWidth - area.first_screen;
    const int tile_y = y / kTileSize;
    if (world_x < 0 || screen < 0 || static_cast<std::size_t>(screen) >= area.screens.size() ||
        y < 0 || tile_y < kFirstPlayfieldRow || tile_y > kLastPlayfieldRow) {
        return CellKind::Empty;
    }
    const auto index = static_cast<std::size_t>(screen);
    const std::uint8_t tile =
        playfield_cell(pack, area, index, world_x % kScreenWidth / kTileSize, tile_y).tile;
    const auto &limits = pack.themes[area.screens[index].theme].collision_limits;
    if (tile < limits[0]) {
        return CellKind::Empty;
    }
    if (tile < limits[1]) {
        return CellKind::Ladder;
    }
    return tile < limits[2] ? CellKind::Solid : CellKind::SolidAlternate;
}

} // namespace gd::game
