#include "render/room_image.hpp"

#include "game/level.hpp"

namespace gd {
namespace {

constexpr std::uint8_t kBlack = 0x0F;
constexpr int kBackgroundTileBase = 256; // The background uses the second pattern table.
constexpr int kColorsPerPalette = 4;

} // namespace

IndexedImage draw_room(const assets::AssetPack &pack, const assets::Area &area,
                       std::size_t screen) {
    IndexedImage image(static_cast<std::size_t>(kScreenWidth) * kScreenHeight, kBlack);
    const assets::Theme &theme = pack.themes[area.screens[screen].theme];
    const auto tiles = game::compose_tiles(pack, theme);
    const assets::Palette *palette = game::find_palette(pack, theme.palette_ids[area.layer]);
    if (palette == nullptr) {
        return image;
    }
    for (int row = game::kFirstPlayfieldRow; row <= game::kLastPlayfieldRow; ++row) {
        for (int column = 0; column < game::kScreenTilesWide; ++column) {
            const game::Cell cell = game::playfield_cell(pack, area, screen, column, row);
            const assets::Tile &tile =
                tiles[static_cast<std::size_t>(kBackgroundTileBase + cell.tile)];
            for (int y = 0; y < game::kTileSize; ++y) {
                for (int x = 0; x < game::kTileSize; ++x) {
                    const int value = tile[static_cast<std::size_t>(y * game::kTileSize + x)];
                    // Value 0 shows the colour shared by all background palettes.
                    const int color = value == 0 ? 0 : cell.palette * kColorsPerPalette + value;
                    const int at =
                        (row * game::kTileSize + y) * kScreenWidth + column * game::kTileSize + x;
                    image[static_cast<std::size_t>(at)] =
                        palette->colors[static_cast<std::size_t>(color)];
                }
            }
        }
    }
    return image;
}

} // namespace gd
