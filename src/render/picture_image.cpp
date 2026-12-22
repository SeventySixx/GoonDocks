#include "render/picture_image.hpp"

#include "core/screen.hpp"
#include "game/level.hpp"
#include "render/sprite_image.hpp"

#include <algorithm>
#include <array>

namespace gd {
namespace {

constexpr std::uint8_t kBlack = 0x0F;
constexpr int kColorsPerPalette = 4;
constexpr int kBackgroundTileBase = 256; // The background uses the second pattern table.
constexpr int kColumns = kScreenWidth / game::kTileSize;
constexpr int kRows = kScreenHeight / game::kTileSize;
constexpr int kAttributeSize = 4 * game::kTileSize;
constexpr int kAttributesAcross = kScreenWidth / kAttributeSize;
constexpr std::uint16_t kPointerTile = 0x176; // Tile $77 of the sprite table, with its pair.

std::array<assets::Tile, assets::kTileCount> load_tiles(const assets::AssetPack &pack,
                                                        const assets::Picture &picture) {
    std::array<assets::Tile, assets::kTileCount> tiles{};
    for (const std::uint8_t id : picture.sets) {
        for (const assets::TilePatch &patch : pack.graphics_sets[id].patches) {
            std::copy(patch.tiles.begin(), patch.tiles.end(), tiles.begin() + patch.first_tile);
        }
    }
    return tiles;
}

} // namespace

const assets::Picture *find_picture(const assets::AssetPack &pack, std::uint8_t id) {
    const auto found = std::find_if(pack.pictures.begin(), pack.pictures.end(),
                                    [id](const assets::Picture &p) { return p.id == id; });
    return found == pack.pictures.end() ? nullptr : &*found;
}

IndexedImage draw_picture(const assets::AssetPack &pack, const assets::Picture &picture) {
    IndexedImage image(static_cast<std::size_t>(kScreenWidth) * kScreenHeight, kBlack);
    if (picture.screen.size() != assets::kStaticScreenBytes ||
        picture.colors.size() != assets::kPictureColors) {
        return image;
    }
    const auto tiles = load_tiles(pack, picture);
    for (int y = 0; y < kScreenHeight; ++y) {
        for (int x = 0; x < kScreenWidth; ++x) {
            const int cell = y / game::kTileSize * kColumns + x / game::kTileSize;
            const assets::Tile &tile = tiles[static_cast<std::size_t>(
                kBackgroundTileBase + picture.screen[static_cast<std::size_t>(cell)])];
            const int value = tile[static_cast<std::size_t>(y % game::kTileSize * game::kTileSize +
                                                            x % game::kTileSize)];
            const std::uint8_t attribute = picture.screen[static_cast<std::size_t>(
                kRows * kColumns + y / kAttributeSize * kAttributesAcross + x / kAttributeSize)];
            const int half = kAttributeSize / 2;
            const int quadrant = y % kAttributeSize / half * 2 + x % kAttributeSize / half;
            const int number = attribute >> (2 * quadrant) & 0x03;
            const int color = value == 0 ? 0 : number * kColorsPerPalette + value;
            image[static_cast<std::size_t>(y * kScreenWidth + x)] =
                picture.colors[static_cast<std::size_t>(color)];
        }
    }
    return image;
}

void draw_menu_pointer(const assets::AssetPack &pack, const assets::Picture &picture, int x, int y,
                       IndexedImage &image) {
    if (picture.colors.size() != assets::kPictureColors) {
        return;
    }
    assets::Sprite pointer;
    pointer.pieces.push_back({.x = 0, .y = 0, .tile = kPointerTile, .attributes = 0});
    assets::Palette palette;
    palette.colors = picture.colors;
    draw_sprite(pointer, load_tiles(pack, picture), palette, x, y, false, image);
}

} // namespace gd
