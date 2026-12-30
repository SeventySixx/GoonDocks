#include "render/sprite_image.hpp"

#include "core/screen.hpp"
#include "game/level.hpp"

namespace gd {
namespace {

constexpr int kSpritePaletteBase = 16;
constexpr int kColorsPerPalette = 4;
constexpr int kPieceHeight = 2 * game::kTileSize;
constexpr std::uint8_t kPaletteMask = 0x03;
constexpr std::uint8_t kMirrorAcross = 0x40;
constexpr std::uint8_t kMirrorDown = 0x80;

void draw_piece(const assets::SpritePiece &piece,
                const std::array<assets::Tile, assets::kTileCount> &tiles,
                const assets::Palette &palette, int left, int top, bool mirrored,
                IndexedImage &image, int tint) {
    const bool across = mirrored != ((piece.attributes & kMirrorAcross) != 0);
    const bool down = (piece.attributes & kMirrorDown) != 0;
    const int base =
        kSpritePaletteBase + ((piece.attributes | tint) & kPaletteMask) * kColorsPerPalette;
    for (int y = 0; y < kPieceHeight; ++y) {
        for (int x = 0; x < game::kTileSize; ++x) {
            const int source_x = across ? game::kTileSize - 1 - x : x;
            const int source_y = down ? kPieceHeight - 1 - y : y;
            const assets::Tile &tile =
                tiles[static_cast<std::size_t>(piece.tile + source_y / game::kTileSize)];
            const int value = tile[static_cast<std::size_t>(
                source_y % game::kTileSize * game::kTileSize + source_x)];
            // The screen wraps around horizontally, as sprite columns are a single byte.
            const int column = left + x;
            if (column < 0 || column >= width_of(image)) {
                continue;
            }
            const int row = top + y;
            if (value != 0 && row >= 0 && row < kScreenHeight) {
                image[static_cast<std::size_t>(row * width_of(image) + column)] =
                    palette.colors[static_cast<std::size_t>(base + value)];
            }
        }
    }
}

} // namespace

void draw_sprite(const assets::Sprite &sprite,
                 const std::array<assets::Tile, assets::kTileCount> &tiles,
                 const assets::Palette &palette, int x, int y, bool mirrored, IndexedImage &image,
                 int tint) {
    // Earlier pieces are in front, so they are drawn last.
    for (auto piece = sprite.pieces.rbegin(); piece != sprite.pieces.rend(); ++piece) {
        const int offset = mirrored ? -(piece->x + game::kTileSize) : piece->x;
        draw_piece(*piece, tiles, palette, x + offset, y + piece->y, mirrored, image, tint);
    }
}

} // namespace gd
