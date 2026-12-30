#include "render/room_image.hpp"

#include "game/level.hpp"

namespace gd {
namespace {

constexpr std::uint8_t kBlack = 0x0F;
constexpr int kBackgroundTileBase = 256; // The background uses the second pattern table.
constexpr int kColorsPerPalette = 4;

} // namespace

namespace {

// A tile of the background at a screen tile position.
void draw_cell(const assets::Tile &tile, const assets::Palette &palette, int set, int column,
               int row, IndexedImage &image) {
    for (int y = 0; y < game::kTileSize; ++y) {
        for (int x = 0; x < game::kTileSize; ++x) {
            const int value = tile[static_cast<std::size_t>(y * game::kTileSize + x)];
            // Value 0 shows the colour shared by all background palettes.
            const int color = value == 0 ? 0 : set * kColorsPerPalette + value;
            const int at =
                (row * game::kTileSize + y) * kScreenWidth + column * game::kTileSize + x;
            image[static_cast<std::size_t>(at)] = palette.colors[static_cast<std::size_t>(color)];
        }
    }
}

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
            draw_cell(tiles[static_cast<std::size_t>(kBackgroundTileBase + cell.tile)], *palette,
                      cell.palette, column, row, image);
        }
    }
    return image;
}

void draw_tiles(const assets::AssetPack &pack, const assets::Area &area, std::size_t screen,
                std::span<const std::uint8_t> numbers, std::uint8_t attribute, int left, int top,
                IndexedImage &image) {
    const assets::Theme &theme = pack.themes[area.screens[screen].theme];
    const assets::Palette *palette = game::find_palette(pack, theme.palette_ids[area.layer]);
    if (palette == nullptr) {
        return;
    }
    const auto tiles = game::compose_tiles(pack, theme);
    const int width = width_of(image);
    for (std::size_t i = 0; i < numbers.size(); ++i) {
        const int across = static_cast<int>(i) % assets::kBlockTiles;
        const int down = static_cast<int>(i) / assets::kBlockTiles;
        const assets::Tile &tile =
            tiles[static_cast<std::size_t>(kBackgroundTileBase + numbers[i])];
        const int set = attribute >> ((down / 2 * 2 + across / 2) * 2) & 3;
        for (int y = 0; y < game::kTileSize; ++y) {
            for (int x = 0; x < game::kTileSize; ++x) {
                const int column = left + across * game::kTileSize + x;
                const int row = top + down * game::kTileSize + y;
                if (column < 0 || column >= width || row < 0 || row >= kScreenHeight) {
                    continue;
                }
                const int value = tile[static_cast<std::size_t>(y * game::kTileSize + x)];
                const int color = value == 0 ? 0 : set * kColorsPerPalette + value;
                image[static_cast<std::size_t>(row * width + column)] =
                    palette->colors[static_cast<std::size_t>(color)];
            }
        }
    }
}

void draw_block(const assets::AssetPack &pack, const assets::Area &area, std::size_t screen,
                std::size_t block, std::uint8_t id, IndexedImage &image) {
    const assets::Theme &theme = pack.themes[area.screens[screen].theme];
    const assets::Palette *palette = game::find_palette(pack, theme.palette_ids[area.layer]);
    if (palette == nullptr || id >= theme.blocks.size()) {
        return;
    }
    const auto tiles = game::compose_tiles(pack, theme);
    const assets::Block &source = theme.blocks[id];
    const int left = static_cast<int>(block) % assets::kScreenColumns * assets::kBlockTiles;
    const int top = game::kPlayfieldGridRow +
                    static_cast<int>(block) / assets::kScreenColumns * game::kBlockRowTiles;
    for (int y = 0; y < assets::kBlockTiles; ++y) {
        for (int x = 0; x < assets::kBlockTiles; ++x) {
            const std::uint8_t tile =
                source.tiles[static_cast<std::size_t>(y * assets::kBlockTiles + x)];
            draw_cell(tiles[static_cast<std::size_t>(kBackgroundTileBase + tile)], *palette,
                      source.attribute >> ((y / 2 * 2 + x / 2) * 2) & 3, left + x, top + y, image);
        }
    }
}

} // namespace gd
