#include "game/level.hpp"

#include <algorithm>

namespace gd::game {
namespace {

// Sets the original has loaded before the set of a theme: two at power-on, one at game start.
constexpr std::array<std::size_t, 3> kBaseSets{0, 1, 0};

void apply(const assets::GraphicsSet &set, std::array<assets::Tile, assets::kTileCount> &tiles) {
    for (const assets::TilePatch &patch : set.patches) {
        std::copy(patch.tiles.begin(), patch.tiles.end(), tiles.begin() + patch.first_tile);
    }
}

} // namespace

Cell playfield_cell(const assets::AssetPack &pack, const assets::Area &area, std::size_t screen,
                    int tile_x, int tile_y) {
    const assets::Screen &source = area.screens[screen];
    const int grid_y = tile_y - kPlayfieldGridRow;
    const int column = tile_x / assets::kBlockTiles;
    const int row = grid_y / kBlockRowTiles;
    const int inner_x = tile_x % assets::kBlockTiles;
    const int inner_y = grid_y % kBlockRowTiles;
    const std::uint8_t id =
        source.blocks[static_cast<std::size_t>(row * assets::kScreenColumns + column)];
    const assets::Block &block = pack.themes[source.theme].blocks[id];

    const int quadrant = inner_y / 2 * 2 + inner_x / 2;
    return {block.tiles[static_cast<std::size_t>(inner_y * assets::kBlockTiles + inner_x)],
            static_cast<std::uint8_t>(block.attribute >> (quadrant * 2) & 3)};
}

std::array<assets::Tile, assets::kTileCount> compose_tiles(const assets::AssetPack &pack,
                                                           const assets::Theme &theme) {
    std::array<assets::Tile, assets::kTileCount> tiles{};
    for (const std::size_t set : kBaseSets) {
        if (set < pack.graphics_sets.size()) {
            apply(pack.graphics_sets[set], tiles);
        }
    }
    apply(pack.graphics_sets[theme.graphics_set], tiles);
    return tiles;
}

const assets::Palette *find_palette(const assets::AssetPack &pack, std::uint8_t id) {
    const auto found = std::find_if(pack.palettes.begin(), pack.palettes.end(),
                                    [id](const assets::Palette &p) { return p.id == id; });
    return found == pack.palettes.end() ? nullptr : &*found;
}

} // namespace gd::game
