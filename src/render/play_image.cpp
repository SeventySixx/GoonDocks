#include "render/play_image.hpp"

#include "game/damage.hpp"
#include "game/level.hpp"
#include "game/world.hpp"
#include "render/sprite_image.hpp"

#include <algorithm>

namespace gd {
namespace {

constexpr int kSpriteColors = 32;

// A locked door that has been opened shows as the theme's doorway.
void draw_opened(const assets::AssetPack &pack, const assets::Area &area, std::size_t screen,
                 const game::Objects &objects, IndexedImage &room) {
    constexpr std::uint8_t kDoorway = 1; // Block.
    constexpr int kBlockPixels = assets::kBlockTiles * game::kTileSize;
    const int first = (area.first_screen + static_cast<int>(screen)) * kScreenWidth;
    for (const assets::Door &door : pack.interiors.doors) {
        const int column = door.x - first;
        const int row = door.y - game::kPlayfieldGridRow * game::kTileSize;
        if (door.layer != area.layer || door.area != area.index ||
            door.lock == assets::kOpenDoor || !game::is_open(door, objects) || column < 0 ||
            column >= kScreenWidth || row < 0) {
            continue;
        }
        draw_block(pack, area, screen,
                   static_cast<std::size_t>(row / kBlockPixels * assets::kScreenColumns +
                                            column / kBlockPixels),
                   kDoorway, room);
    }
}

// Copies side by side the parts of the screens that the image covers, from `left` on.
void draw_background(const assets::AssetPack &pack, const assets::Area &area, int left,
                     const game::Objects &objects, IndexedImage &image) {
    const int width = width_of(image);
    for (std::size_t screen = 0; screen < area.screens.size(); ++screen) {
        // Where this screen begins in the image.
        const int at =
            (area.first_screen + static_cast<int>(screen)) * kScreenWidth - left;
        const int from = std::max(-at, 0);
        const int to = std::min(width - at, kScreenWidth);
        if (from >= to) {
            continue;
        }
        IndexedImage room = draw_room(pack, area, screen);
        draw_opened(pack, area, screen, objects, room);
        for (int y = 0; y < kScreenHeight; ++y) {
            std::copy_n(room.begin() + static_cast<std::ptrdiff_t>(y) * kScreenWidth + from,
                        to - from,
                        image.begin() + static_cast<std::ptrdiff_t>(y) * width + at + from);
        }
    }
}

// The ceilings that have come down, painted over the background a block a frame.
void draw_ceilings(const assets::AssetPack &pack, const assets::Area &area, int camera,
                   const game::Objects &objects, IndexedImage &image) {
    constexpr int kFirstRow = 8 - 4; // Of the name table: every column hangs from there.
    for (const game::ColumnView &column : game::falling_columns(objects, area)) {
        const int left = column.x - camera;
        if (column.frames == 0 || left <= -assets::kBlockTiles * game::kTileSize ||
            left >= width_of(image)) {
            continue;
        }
        const int screen = std::clamp(column.x / kScreenWidth - area.first_screen, 0,
                                      static_cast<int>(area.screens.size()) - 1);
        const std::size_t frames = std::min(static_cast<std::size_t>(column.frames),
                                            pack.ceiling.steps.size());
        for (std::size_t i = 0; i < frames; ++i) {
            const assets::FallStep &step = pack.ceiling.steps[i];
            const assets::FallBlock &block = pack.ceiling.blocks[step.block];
            draw_tiles(pack, area, static_cast<std::size_t>(screen), block.tiles, block.attribute,
                       left, (kFirstRow + step.row) * game::kTileSize, image);
        }
    }
}

// Draws a sprite at a screen position, with the colours and tiles of the theme found there.
void draw_thing(const assets::AssetPack &pack, const assets::Area &area, int camera,
                std::uint8_t id, int column, int row, bool mirrored, IndexedImage &image,
                int tint = 0) {
    const int world = camera + column;
    const int screen = std::clamp(world / kScreenWidth - area.first_screen, 0,
                                  static_cast<int>(area.screens.size()) - 1);
    const assets::Theme &theme = pack.themes[area.screens[static_cast<std::size_t>(screen)].theme];
    const assets::Palette *palette = game::find_palette(pack, theme.palette_ids[area.layer]);
    const auto sprite = std::find_if(pack.sprites.begin(), pack.sprites.end(),
                                     [id](const assets::Sprite &s) { return s.id == id; });
    // Palettes without the second half have no sprite colours.
    if (palette == nullptr || palette->colors.size() < kSpriteColors ||
        sprite == pack.sprites.end()) {
        return;
    }
    // The hardware shows a sprite one row below its position.
    draw_sprite(*sprite, game::compose_tiles(pack, theme), *palette, column, row + 1, mirrored,
                image, tint);
}

// Stands for an enemy whose behaviour is not written yet: a yellow square where it is.
void draw_marker(int x, int y, IndexedImage &image) {
    constexpr std::uint8_t kYellow = 0x28;
    constexpr int kHalf = 4;
    const int width = width_of(image);
    for (int row = std::max(y - kHalf, 0); row < std::min(y + kHalf, kScreenHeight); ++row) {
        for (int column = std::max(x - kHalf, 0); column < std::min(x + kHalf, width); ++column) {
            image[static_cast<std::size_t>(row * width + column)] = kYellow;
        }
    }
}

} // namespace

IndexedImage draw_play(const assets::AssetPack &pack, const assets::Area &area,
                       const game::Player &player, const game::Objects &objects,
                       const DoorShown *door, int width) {
    constexpr std::uint8_t kBlack = 0x0F;
    IndexedImage image(static_cast<std::size_t>(width) * kScreenHeight, kBlack);
    const int camera = player.camera / game::kSubpixels;
    const int left = camera - game::view_of(area, camera, width).before;
    // What the game places on its own screen is this far into the image.
    const int in = camera - left;
    draw_background(pack, area, left, objects, image);
    draw_ceilings(pack, area, left, objects, image);
    if (door != nullptr && door->block >= 0) {
        const int screen = std::clamp(door->x / kScreenWidth - area.first_screen, 0,
                                      static_cast<int>(area.screens.size()) - 1);
        const assets::Theme &theme =
            pack.themes[area.screens[static_cast<std::size_t>(screen)].theme];
        if (static_cast<std::size_t>(door->block) < theme.blocks.size()) {
            const assets::Block &block = theme.blocks[static_cast<std::size_t>(door->block)];
            draw_tiles(pack, area, static_cast<std::size_t>(screen), block.tiles, block.attribute,
                       door->x - left, door->y, image);
        }
    }
    for (const game::Object &object : objects.slots) {
        if (object.type != game::ObjectType::None && object.type != game::ObjectType::Removed &&
            object.unwritten) {
            draw_marker(in + (object.x >> 8), object.y, image);
        } else if (object.type != game::ObjectType::None &&
                   object.type != game::ObjectType::Removed && !object.concealed) {
            // Drawn facing right; looking left, it is mirrored. Platforms look no way.
            const bool platform = object.type == game::ObjectType::Bobbing ||
                                  object.type == game::ObjectType::Shuttle ||
                                  object.type == game::ObjectType::Timed;
            draw_thing(pack, area, left, object.animation.sprite, in + (object.x >> 8), object.y,
                       !platform && object.direction != 0, image, object.blink);
        }
    }
    const game::Yoyo &yoyo = objects.yoyo;
    if (yoyo.flying()) {
        draw_thing(pack, area, left, yoyo.animation.sprite, in + yoyo.x, yoyo.y, yoyo.facing_left,
                   image);
    }
    for (const auto *slots : {&objects.shots, &objects.arms}) {
        for (const game::Arm &arm : *slots) {
            if (arm.type != 0) {
                draw_thing(pack, area, left, arm.animation.sprite, in + (arm.x >> 8),
                           (arm.y >> 8) & 0xFF, arm.left, image);
            }
        }
    }
    // The player, in front of the rest.
    if (door == nullptr || door->player) {
        draw_thing(pack, area, left, player.animation.sprite, in + player.x / game::kSubpixels,
                   player.y / game::kSubpixels, player.facing_left, image, player.blink);
    }
    return image;
}

} // namespace gd
