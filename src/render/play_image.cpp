#include "render/play_image.hpp"

#include "game/level.hpp"

#include <algorithm>

namespace gd {
namespace {

constexpr int kSpritePaletteBase = 16;
constexpr int kColorsPerPalette = 4;
constexpr int kPieceHeight = 2 * game::kTileSize;
constexpr std::uint8_t kPaletteMask = 0x03;
constexpr std::uint8_t kMirrorAcross = 0x40;
constexpr std::uint8_t kMirrorDown = 0x80;

// Copies the two screens under the camera side by side.
void draw_background(const assets::AssetPack &pack, const assets::Area &area, int camera,
                     IndexedImage &image) {
    const int screens = static_cast<int>(area.screens.size());
    const int left = camera / kScreenWidth - area.first_screen;
    const int shift = camera % kScreenWidth;
    for (int i = 0; i < 2; ++i) {
        const int screen = left + i;
        if (screen < 0 || screen >= screens) {
            continue;
        }
        const IndexedImage room = draw_room(pack, area, static_cast<std::size_t>(screen));
        const int from = i == 0 ? shift : 0;
        const int to = i == 0 ? 0 : kScreenWidth - shift;
        const int width = i == 0 ? kScreenWidth - shift : shift;
        for (int y = 0; y < kScreenHeight; ++y) {
            const auto row = static_cast<std::size_t>(y) * kScreenWidth;
            std::copy_n(room.begin() + static_cast<std::ptrdiff_t>(row) + from, width,
                        image.begin() + static_cast<std::ptrdiff_t>(row) + to);
        }
    }
}

void draw_piece(const assets::SpritePiece &piece,
                const std::array<assets::Tile, assets::kTileCount> &tiles,
                const assets::Palette &palette, int left, int top, bool mirrored,
                IndexedImage &image) {
    const bool across = mirrored != ((piece.attributes & kMirrorAcross) != 0);
    const bool down = (piece.attributes & kMirrorDown) != 0;
    const int base = kSpritePaletteBase + (piece.attributes & kPaletteMask) * kColorsPerPalette;
    for (int y = 0; y < kPieceHeight; ++y) {
        for (int x = 0; x < game::kTileSize; ++x) {
            const int source_x = across ? game::kTileSize - 1 - x : x;
            const int source_y = down ? kPieceHeight - 1 - y : y;
            const assets::Tile &tile =
                tiles[static_cast<std::size_t>(piece.tile + source_y / game::kTileSize)];
            const int value = tile[static_cast<std::size_t>(
                source_y % game::kTileSize * game::kTileSize + source_x)];
            // The screen wraps around horizontally, as sprite columns are a single byte.
            const int column = (left + x) & 0xFF;
            const int row = top + y;
            if (value != 0 && row >= 0 && row < kScreenHeight) {
                image[static_cast<std::size_t>(row * kScreenWidth + column)] =
                    palette.colors[static_cast<std::size_t>(base + value)];
            }
        }
    }
}

void draw_player(const assets::AssetPack &pack, const assets::Area &area,
                 const game::Player &player, IndexedImage &image) {
    const int column = player.x / game::kSubpixels;
    const int world = player.camera / game::kSubpixels + column;
    const int screen = std::clamp(world / kScreenWidth - area.first_screen, 0,
                                  static_cast<int>(area.screens.size()) - 1);
    const assets::Theme &theme = pack.themes[area.screens[static_cast<std::size_t>(screen)].theme];
    const assets::Palette *palette = game::find_palette(pack, theme.palette_ids[area.layer]);
    const auto sprite =
        std::find_if(pack.sprites.begin(), pack.sprites.end(), [&player](const assets::Sprite &s) {
            return s.id == player.animation.sprite;
        });
    // Palettes without the second half have no sprite colours.
    if (palette == nullptr || palette->colors.size() < 2 * kSpritePaletteBase ||
        sprite == pack.sprites.end()) {
        return;
    }
    const auto tiles = game::compose_tiles(pack, theme);
    // The hardware shows a sprite one row below its position.
    const int row = player.y / game::kSubpixels + 1;
    // Earlier pieces are in front, so they are drawn last.
    for (auto piece = sprite->pieces.rbegin(); piece != sprite->pieces.rend(); ++piece) {
        const int offset = player.facing_left ? -(piece->x + game::kTileSize) : piece->x;
        draw_piece(*piece, tiles, *palette, column + offset, row + piece->y, player.facing_left,
                   image);
    }
}

} // namespace

IndexedImage draw_play(const assets::AssetPack &pack, const assets::Area &area,
                       const game::Player &player) {
    constexpr std::uint8_t kBlack = 0x0F;
    IndexedImage image(static_cast<std::size_t>(kScreenWidth) * kScreenHeight, kBlack);
    draw_background(pack, area, player.camera / game::kSubpixels, image);
    draw_player(pack, area, player, image);
    return image;
}

} // namespace gd
