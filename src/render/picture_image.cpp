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
            // What scrolls off the bottom comes back at the top.
            const int to = (y + picture.drop) % kScreenHeight * kScreenWidth + x;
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
            image[static_cast<std::size_t>(to)] =
                picture.colors[static_cast<std::size_t>(color)];
        }
    }
    return image;
}

IndexedImage draw_written(const assets::AssetPack &pack, std::uint8_t id,
                          std::span<const assets::Cell> cells) {
    const assets::Picture *picture = find_picture(pack, id);
    if (picture == nullptr || picture->screen.size() != assets::kStaticScreenBytes) {
        return IndexedImage(static_cast<std::size_t>(kScreenWidth) * kScreenHeight, kBlack);
    }
    assets::Picture written = *picture;
    for (const assets::Cell &cell : cells) {
        written.screen[cell.offset % assets::kStaticScreenBytes] = cell.value;
    }
    return draw_picture(pack, written);
}

void draw_caption(const assets::AssetPack &pack, const assets::Picture &picture,
                  std::string_view words, int x, int y, IndexedImage &image) {
    constexpr std::uint8_t kWhite = 0x30;
    constexpr int kFirstLetter = 0x0B; // Of the background tiles of a picture with text.
    const auto tiles = load_tiles(pack, picture);
    const int width = static_cast<int>(words.size()) * game::kTileSize;
    const auto ink = [&](int across, int down) {
        if (across < 0 || across >= width || down < 0 || down >= game::kTileSize) {
            return false;
        }
        const char letter = words[static_cast<std::size_t>(across / game::kTileSize)];
        if (letter < 'A' || letter > 'Z') {
            return false;
        }
        const assets::Tile &tile = tiles[static_cast<std::size_t>(kBackgroundTileBase +
                                                                  kFirstLetter + (letter - 'A'))];
        return tile[static_cast<std::size_t>(down * game::kTileSize + across % game::kTileSize)] !=
               0;
    };
    for (int down = -1; down <= game::kTileSize; ++down) {
        for (int across = -1; across <= width; ++across) {
            const int column = x + across;
            const int row = y + down;
            if (column < 0 || column >= kScreenWidth || row < 0 || row >= kScreenHeight) {
                continue;
            }
            bool edge = false;
            for (int dy = -1; dy <= 1; ++dy) {
                for (int dx = -1; dx <= 1; ++dx) {
                    edge = edge || ink(across + dx, down + dy);
                }
            }
            if (edge) {
                image[static_cast<std::size_t>(row * kScreenWidth + column)] =
                    ink(across, down) ? kWhite : kBlack;
            }
        }
    }
}

void draw_menu_pointer(const assets::AssetPack &pack, const assets::Picture &picture, int x, int y,
                       IndexedImage &image) {
    if (picture.colors.size() != assets::kPictureColors) {
        return;
    }
    assets::Sprite pointer;
    pointer.pieces.push_back({.x = 0, .y = 0, .tile = kPointerTile, .attributes = 0});
    draw_picture_sprite(pack, picture, pointer, x, y, image);
}

void draw_picture_sprite(const assets::AssetPack &pack, const assets::Picture &picture,
                         const assets::Sprite &sprite, int x, int y, IndexedImage &image) {
    if (picture.colors.size() != assets::kPictureColors) {
        return;
    }
    assets::Palette palette;
    palette.colors = picture.colors;
    draw_sprite(sprite, load_tiles(pack, picture), palette, x, y, false, image);
}

} // namespace gd
