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
constexpr std::uint8_t kBehind = 0x20; // A sprite piece that the background covers.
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
constexpr std::uint8_t kFirstLocator = 0xF0;
constexpr int kOccupantX = 160;
constexpr int kTalkerY = 125;
constexpr int kPrisonerY = 105;
constexpr int kLadderX = 160; // Where a ladder is put, high or low.
constexpr int kLadderHighY = 57;
constexpr int kLadderLowY = 129;
constexpr std::uint8_t kLadderHighSprite = 0xAF;
constexpr std::uint8_t kLadderLowSprite = 0x9C;
constexpr std::uint8_t kFistSprite = 0xAD;
constexpr std::uint8_t kHammerSprite = 0xAC;
constexpr std::array<int, 4> kPatchRows{2, 0, 2, 3}; // Of the view's blocks, by place.
constexpr int kPatchColumn = 1;
constexpr std::size_t kUpperDoor = 5; // Of the view's blocks.
constexpr std::size_t kLowerDoor = 9;
// The menu of tools, in the box of the messages.
struct Spot {
    int column;
    int row;
};
constexpr std::array<Spot, 2 * game::kToolsPerPage> kToolSpots{{{12, 22}, {12, 24}, {19, 22}, {19, 24},
                                                               {12, 22}, {12, 24}, {12, 26}, {12, 26}}};
constexpr std::uint8_t kToolCursor = 0x42;
constexpr int kKeyCountColumn = 26;
constexpr int kKeyCountRow = 24;
constexpr std::array<Mark, 4> kArrows{{{8, 23, 0x52}, {4, 23, 0x53}, {6, 21, 0x54}, {6, 25, 0x55}}};

// The tile ids and attributes of the whole screen.
std::vector<std::uint8_t> compose_screen(const assets::Interiors &interiors,
                                         const assets::RoomView &view, const game::Visit &visit,
                                         const game::Inventory &inventory,
                                         std::span<const std::uint8_t> text, bool typing,
                                         std::span<const std::array<std::uint8_t, 2>> doors) {
    std::vector<std::uint8_t> screen = interiors.screen;
    std::array<std::uint8_t, assets::kViewBlocks> blocks = view.blocks;
    if (visit.patch >= 0) {
        const auto &patch = interiors.patches[static_cast<std::size_t>(visit.patch)];
        const int first = kPatchRows[static_cast<std::size_t>(visit.patch_place)] *
                              kViewBlocksAcross +
                          kPatchColumn;
        blocks[static_cast<std::size_t>(first)] = patch[0];
        blocks[static_cast<std::size_t>(first) + 1] = patch[1];
    }
    if (visit.finale && visit.character != assets::kFinaleView) {
        // The doors open from the middle, two blocks at a time: the upper pair, then the lower.
        const auto steps = static_cast<std::size_t>(visit.finale->doors);
        for (std::size_t i = 0; i < steps && i < doors.size(); ++i) {
            const std::size_t first = i % 2 == 0 ? kUpperDoor : kLowerDoor;
            blocks[first] = doors[i][0];
            blocks[first + 1] = doors[i][1];
        }
    }
    for (std::size_t i = 0; i < blocks.size(); ++i) {
        const assets::Block &block = interiors.blocks[blocks[i]];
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
    // A new page wipes the last one.
    const auto wiped = std::find(text.rbegin(), text.rend(), assets::kNewPage);
    for (const std::uint8_t byte :
         text.last(static_cast<std::size_t>(wiped - text.rbegin()))) {
        if (byte == assets::kNewLine) {
            column = kTextColumn;
            row += kLineRows;
        } else if (column < kColumns && row < kRows) {
            put({column++, row, byte});
        }
    }
    if (visit.mode == game::Visit::Mode::Tools || visit.mode == game::Visit::Mode::Use) {
        const auto page = static_cast<std::size_t>(visit.tool_page);
        for (int slot = 0; slot < game::kToolsPerPage; ++slot) {
            const std::size_t number = page * game::kToolsPerPage + static_cast<std::size_t>(slot);
            if (number >= interiors.labels.size() ||
                (inventory.tools >> (7 - static_cast<int>(number)) & 1) == 0) {
                continue;
            }
            const assets::Label &label = interiors.labels[number];
            for (std::size_t i = 0; i < label.tiles.size(); ++i) {
                put({label.column + static_cast<int>(i), label.row, label.tiles[i]});
            }
            if (number == static_cast<std::size_t>(game::Tool::Key) && !interiors.digits.empty()) {
                const std::size_t keys = std::min(static_cast<std::size_t>(inventory.keys),
                                                  interiors.digits.size() - 1);
                put({kKeyCountColumn, kKeyCountRow, interiors.digits[keys]});
            }
        }
        const Spot spot =
            kToolSpots[page * game::kToolsPerPage + static_cast<std::size_t>(visit.tool_slot)];
        put({spot.column, spot.row, kToolCursor});
    }
    if (visit.mode == game::Visit::Mode::Way) {
        std::for_each(kArrows.begin(), kArrows.end(), put);
    }
    return screen;
}

// Where the finale's sprites are, in the original's coordinates.
constexpr int kBirdX = 0xB0;
constexpr int kBirdY = 0x77;
constexpr std::uint8_t kLanternSprite = 0xE6; // In the corner, until somebody comes to see.
constexpr int kLanternX = 0xC0;
constexpr int kLanternY = 0x38;
constexpr std::uint8_t kWatcherSprite = 0xE7;
constexpr int kWatcherX = 0xC8;
constexpr int kWatcherY = 0x40;
constexpr std::uint16_t kStarTile = 0x9E; // Of the sprite table, with its pair.
constexpr std::uint8_t kStarAttributes = 0x03;
constexpr int kStarX = 0x88; // It goes up and right, half a pixel a frame each way,
constexpr int kStarY = 0x40;
constexpr int kStarTop = 0x20; // until it is this high.

template <class DrawAt>
void draw_finale(const game::Finale &finale,
                 const std::array<assets::Tile, assets::kTileCount> &tiles,
                 const assets::Palette &palette, const DrawAt &draw_at, IndexedImage &image) {
    for (const assets::TwinkleSprite &sprite : finale.sprites) {
        draw_at(sprite.id, sprite.x, sprite.y + 1);
    }
    draw_at(finale.bird.sprite, kBirdX, kBirdY + 1);
    if (finale.watcher) {
        draw_at(kWatcherSprite, kWatcherX, kWatcherY + 1);
    } else if (finale.stage == game::Finale::Stage::Annie) {
        draw_at(kLanternSprite, kLanternX, kLanternY + 1);
    }
    const int y = (kStarY * 2 - finale.star_frames) / 2;
    if (finale.star && y >= kStarTop) {
        assets::Sprite star;
        star.pieces.push_back(
            {.x = 0, .y = 0, .tile = kStarTile, .attributes = kStarAttributes});
        draw_sprite(star, tiles, palette, (kStarX * 2 + finale.star_frames) / 2, y + 1, false,
                    image);
    }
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

// The room in the middle of a wider image, the colour of its corner filling the sides.
IndexedImage widened(const IndexedImage &room, int width) {
    if (width <= kScreenWidth) {
        return room;
    }
    IndexedImage image(static_cast<std::size_t>(width) * kScreenHeight, room.front());
    for (int y = 0; y < kScreenHeight; ++y) {
        std::copy_n(room.begin() + static_cast<std::ptrdiff_t>(y) * kScreenWidth, kScreenWidth,
                    image.begin() + static_cast<std::ptrdiff_t>(y) * width +
                        (width - kScreenWidth) / 2);
    }
    return image;
}

IndexedImage draw_screen(const assets::AssetPack &pack, const game::Visit &visit,
                         const game::Inventory &inventory, bool other_foot) {
    IndexedImage image(static_cast<std::size_t>(kScreenWidth) * kScreenHeight, kBlack);
    const assets::Room &here = pack.interiors.rooms[visit.room];
    const assets::RoomView *found = game::find_view(pack, visit.character);
    if (found == nullptr) {
        return image;
    }
    const assets::RoomView &view = *found;
    // The finale leaves the menu's cursor where it was.
    const bool typing = visit.typing(pack) && !visit.finale;
    const assets::Palette *palette =
        game::find_palette(pack, view.dark && !visit.lit ? kDarkPalette : here.palette_id);
    // Darkness does not reach the sprites.
    const assets::Palette *lit = game::find_palette(pack, here.palette_id);
    if (palette == nullptr || lit == nullptr || lit->colors.size() < kSpriteColors || palette->colors.size() < kSpriteColors ||
        pack.interiors.screen.empty()) {
        return image;
    }

    const std::vector<std::uint8_t> screen = compose_screen(pack.interiors, view, visit, inventory, visit.text(pack), typing,
                       pack.story.finale.doors);
    assets::Theme graphics;
    graphics.graphics_set = here.graphics_set;
    const auto tiles = game::compose_tiles(pack, graphics);
    std::vector<bool> solid(image.size()); // Where the background covers what is behind it.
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
            solid[static_cast<std::size_t>(y * kScreenWidth + x)] = value != 0;
            image[static_cast<std::size_t>(y * kScreenWidth + x)] =
                palette->colors[static_cast<std::size_t>(color)];
        }
    }

    const auto draw_at = [&](std::uint8_t id, int x, int y) {
        const auto sprite =
            std::find_if(pack.sprites.begin(), pack.sprites.end(),
                         [id](const assets::Sprite &s) { return s.id == id; });
        if (id == 0 || sprite == pack.sprites.end()) {
            return;
        }
        const bool behind = std::any_of(
            sprite->pieces.begin(), sprite->pieces.end(),
            [](const assets::SpritePiece &piece) { return (piece.attributes & kBehind) != 0; });
        if (!behind) {
            draw_sprite(*sprite, tiles, *lit, x, y, false, image);
            return;
        }
        IndexedImage drawn = image;
        draw_sprite(*sprite, tiles, *lit, x, y, false, drawn);
        for (std::size_t i = 0; i < image.size(); ++i) {
            if (!solid[i]) {
                image[i] = drawn[i];
            }
        }
    };
    draw_at(visit.occupant_sprite, kOccupantX,
            view.item >= kFirstPrisoner && !view.has_item ? kPrisonerY : kTalkerY);
    // What has come into sight stays there, even if it cannot be taken.
    if (game::can_take(visit, inventory) || (visit.has_item && visit.item >= kFirstPrisoner &&
                                             visit.item < kFirstLocator)) {
        draw_at(visit.item_sprite, kItemX, kItemY);
    }
    if (visit.ladder == assets::kLadderHigh) {
        draw_at(kLadderHighSprite, kLadderX, kLadderHighY);
    } else if (visit.ladder == assets::kLadderLow) {
        draw_at(kLadderLowSprite, kLadderX, kLadderLowY);
    }
    if (visit.mode == game::Visit::Mode::Hit) {
        draw_at(visit.hammer ? kHammerSprite : kFistSprite, visit.cursor_x, visit.cursor_y + 1);
    }

    if (visit.finale) {
        draw_finale(*visit.finale, tiles, *lit, draw_at, image);
    }

    const std::uint8_t wanted = here.faces_viewer ? kFrontFigure : kBackFigure;
    const auto figure = std::find_if(pack.sprites.begin(), pack.sprites.end(),
                                     [wanted](const assets::Sprite &s) { return s.id == wanted; });
    if (figure != pack.sprites.end()) {
        draw_figure(*figure, tiles, *lit, other_foot, image);
    }
    return image;
}

} // namespace

IndexedImage draw_interior(const assets::AssetPack &pack, const game::Visit &visit,
                           const game::Inventory &inventory, bool other_foot, int width) {
    return widened(draw_screen(pack, visit, inventory, other_foot), width);
}

} // namespace gd
