#include "render/interior_image.hpp"

#include "core/screen.hpp"
#include "game/level.hpp"
#include "game/world.hpp"
#include "render/sprite_image.hpp"

#include <algorithm>
#include <array>
#include <span>
#include <vector>

namespace gd {
namespace {

constexpr std::uint8_t kBlack = 0x0F;
constexpr int kColorsPerPalette = 4;
constexpr int kSpriteColors = 32;
constexpr int kBackgroundTileBase = 256; // The background uses the second pattern table.
constexpr int kColumns = kScreenWidth / game::kTileSize;
constexpr int kRows = kScreenHeight / game::kTileSize;
constexpr int kAttributeSize = 4 * game::kTileSize; // Pixels covered by an attribute byte.
constexpr int kAttributesAcross = kScreenWidth / kAttributeSize;

constexpr int kViewColumn = 12; // Where the view starts, in tiles.
constexpr int kViewRow = 4;
constexpr int kViewBlocksAcross = 4;

constexpr std::uint8_t kDarkPalette = 40;
constexpr std::uint8_t kFrontFigure = 224;
constexpr std::uint8_t kBackFigure = 225;
constexpr int kFigureX = 52;
constexpr int kFigureY = 185;

struct Mark {
    int column;
    int row;
    std::uint8_t tile;
};
constexpr Mark kCursor{3, 7, 0x42}; // Next to GO; the other commands are below.
constexpr int kCommandRows = 2;
constexpr int kTextColumn = 12;
constexpr int kTextRow = 22;
constexpr int kLineRows = 2;
constexpr int kItemX = 128;
constexpr int kItemY = 129;
constexpr std::uint8_t kFirstPrisoner = 0xE0;
constexpr int kOccupantX = 160;
constexpr int kTalkerY = 125;
constexpr int kPrisonerY = 105;
constexpr std::array<Mark, 4> kArrows{{{8, 23, 0x52}, {4, 23, 0x53}, {6, 21, 0x54}, {6, 25, 0x55}}};

// The tile ids and attributes of the whole screen.
std::vector<std::uint8_t> compose_screen(const assets::Interiors &interiors,
                                         const assets::RoomView &view, const game::Visit &visit,
                                         std::span<const std::uint8_t> text, bool typing) {
    std::vector<std::uint8_t> screen = interiors.screen;
    for (std::size_t i = 0; i < view.blocks.size(); ++i) {
        const assets::Block &block = interiors.blocks[view.blocks[i]];
        const int column =
            kViewColumn + static_cast<int>(i) % kViewBlocksAcross * assets::kBlockTiles;
        const int row = kViewRow + static_cast<int>(i) / kViewBlocksAcross * assets::kBlockTiles;
        for (std::size_t tile = 0; tile < block.tiles.size(); ++tile) {
            const int at = (row + static_cast<int>(tile) / assets::kBlockTiles) * kColumns +
                           column + static_cast<int>(tile) % assets::kBlockTiles;
            screen[static_cast<std::size_t>(at)] = block.tiles[tile];
        }
        const int attribute =
            row / assets::kBlockTiles * kAttributesAcross + column / assets::kBlockTiles;
        screen[static_cast<std::size_t>(kRows * kColumns + attribute)] = block.attribute;
    }
    const auto put = [&screen](const Mark &mark) {
        screen[static_cast<std::size_t>(mark.row * kColumns + mark.column)] = mark.tile;
    };
    if (!typing) {
        put({kCursor.column, kCursor.row + visit.command * kCommandRows, kCursor.tile});
    }
    int column = kTextColumn;
    int row = kTextRow;
    for (const std::uint8_t byte : text) {
        if (byte == assets::kNewPage) {
            // The next page starts over the last one.
            column = kTextColumn;
            row = kTextRow;
        } else if (byte == assets::kNewLine) {
            column = kTextColumn;
            row += kLineRows;
        } else if (column < kColumns && row < kRows) {
            put({column++, row, byte});
        }
    }
    if (visit.choosing_way) {
        std::for_each(kArrows.begin(), kArrows.end(), put);
    }
    return screen;
}

// The second pose is the first with the legs mirrored.
void draw_figure(const assets::Sprite &figure,
                 const std::array<assets::Tile, assets::kTileCount> &tiles,
                 const assets::Palette &palette, bool other_foot, IndexedImage &image) {
    assets::Sprite upper;
    assets::Sprite lower;
    for (const assets::SpritePiece &piece : figure.pieces) {
        (piece.y < 0 ? upper : lower).pieces.push_back(piece);
    }
    draw_sprite(upper, tiles, palette, kFigureX, kFigureY, false, image);
    draw_sprite(lower, tiles, palette, kFigureX, kFigureY, other_foot, image);
}

} // namespace

IndexedImage draw_interior(const assets::AssetPack &pack, const game::Visit &visit,
                           const game::Inventory &inventory, bool other_foot) {
    IndexedImage image(static_cast<std::size_t>(kScreenWidth) * kScreenHeight, kBlack);
    const assets::Room &here = pack.interiors.rooms[visit.room];
    const assets::RoomView *found = game::find_view(pack, visit.character);
    if (found == nullptr) {
        return image;
    }
    const assets::RoomView &view = *found;
    const bool typing = visit.typing(pack);
    const assets::Palette *palette =
        game::find_palette(pack, view.dark ? kDarkPalette : here.palette_id);
    // Darkness does not reach the sprites.
    const assets::Palette *lit = game::find_palette(pack, here.palette_id);
    if (palette == nullptr || lit == nullptr || lit->colors.size() < kSpriteColors || palette->colors.size() < kSpriteColors ||
        pack.interiors.screen.empty()) {
        return image;
    }

    const std::vector<std::uint8_t> screen = compose_screen(pack.interiors, view, visit, visit.text(pack), typing);
    assets::Theme graphics;
    graphics.graphics_set = here.graphics_set;
    const auto tiles = game::compose_tiles(pack, graphics);
    for (int y = 0; y < kScreenHeight; ++y) {
        for (int x = 0; x < kScreenWidth; ++x) {
            const int cell = y / game::kTileSize * kColumns + x / game::kTileSize;
            const assets::Tile &tile = tiles[static_cast<std::size_t>(
                kBackgroundTileBase + screen[static_cast<std::size_t>(cell)])];
            const int value = tile[static_cast<std::size_t>(y % game::kTileSize * game::kTileSize +
                                                            x % game::kTileSize)];
            const std::uint8_t attribute = screen[static_cast<std::size_t>(
                kRows * kColumns + y / kAttributeSize * kAttributesAcross + x / kAttributeSize)];
            const int half = kAttributeSize / 2;
            const int quadrant = y % kAttributeSize / half * 2 + x % kAttributeSize / half;
            const int number = attribute >> (2 * quadrant) & 0x03;
            // Value 0 shows the colour shared by all background palettes.
            const int color = value == 0 ? 0 : number * kColorsPerPalette + value;
            image[static_cast<std::size_t>(y * kScreenWidth + x)] =
                palette->colors[static_cast<std::size_t>(color)];
        }
    }

    const auto draw_at = [&](std::uint8_t id, int x, int y) {
        const auto sprite =
            std::find_if(pack.sprites.begin(), pack.sprites.end(),
                         [id](const assets::Sprite &s) { return s.id == id; });
        if (id != 0 && sprite != pack.sprites.end()) {
            draw_sprite(*sprite, tiles, *lit, x, y, false, image);
        }
    };
    draw_at(view.occupant_sprite, kOccupantX,
            view.item >= kFirstPrisoner && !view.has_item ? kPrisonerY : kTalkerY);
    if (game::can_take(view, inventory)) {
        draw_at(view.item_sprite, kItemX, kItemY);
    }

    const std::uint8_t wanted = here.faces_viewer ? kFrontFigure : kBackFigure;
    const auto figure = std::find_if(pack.sprites.begin(), pack.sprites.end(),
                                     [wanted](const assets::Sprite &s) { return s.id == wanted; });
    if (figure != pack.sprites.end()) {
        draw_figure(*figure, tiles, *lit, other_foot, image);
    }
    return image;
}

} // namespace gd
