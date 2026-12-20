// Synthetic rooms only: no ROM content may appear in the tests.
#include "game/collision.hpp"
#include "game/player.hpp"

#include <doctest/doctest.h>

#include <algorithm>
#include <initializer_list>

using namespace gd;
using namespace gd::game;

namespace {

constexpr std::uint8_t kAir = 0;
constexpr std::uint8_t kLadder = 1;
constexpr std::uint8_t kWall = 2;

// Screens of empty blocks above a floor whose surface is at row 192. A block is 32x32 pixels;
// block row 0 starts at row 32.
struct Room {
    assets::AssetPack pack;
    assets::Area area;
    mutable AreaExit exit = AreaExit::None; // Of the last frame run.
    mutable Objects objects{};

    explicit Room(std::size_t screens = 1, std::uint8_t theme = 0) {
        assets::Theme blocks;
        blocks.collision_limits = {kLadder, kWall, 3};
        for (const std::uint8_t tile : {kAir, kLadder, kWall}) {
            assets::Block block;
            block.tiles.fill(tile);
            blocks.blocks.push_back(block);
        }
        pack.themes.assign(static_cast<std::size_t>(theme) + 1, blocks);
        assets::Screen screen;
        screen.theme = theme;
        for (std::size_t column = 0; column < 8; ++column) {
            screen.blocks[5 * 8 + column] = kWall;
        }
        area.screens.assign(screens, screen);
    }

    void block(std::size_t column, std::size_t row, std::uint8_t id) {
        area.screens[0].blocks[row * 8 + column] = id;
    }

    // Holds `buttons` for some frames; `tapped` are also newly pressed on the first one.
    void run(Player &player, int frames, std::initializer_list<Button> buttons = {},
             std::initializer_list<Button> tapped = {}) const {
        InputFrame held;
        InputFrame pressed;
        for (const Button button : buttons) {
            held.press(button);
        }
        for (const Button button : tapped) {
            held.press(button);
            pressed.press(button);
        }
        for (int i = 0; i < frames; ++i) {
            exit = step_player(player, pack, area, objects, held, pressed);
            pressed = {};
        }
    }
};

Player standing_at(int column) {
    return Player{.x = column * kSubpixels, .y = 176 * kSubpixels};
}

} // namespace

TEST_CASE("background kinds follow the theme's tile ranges") {
    Room room;
    room.block(2, 0, kLadder);
    CHECK(cell_kind(room.pack, room.area, 0, 100) == CellKind::Empty);
    CHECK(cell_kind(room.pack, room.area, 70, 48) == CellKind::Ladder);
    CHECK(cell_kind(room.pack, room.area, 70, 200) == CellKind::Solid);
    CHECK(cell_kind(room.pack, room.area, 300, 200) == CellKind::Empty); // past the area
    CHECK(cell_kind(room.pack, room.area, -1, 200) == CellKind::Empty);
    CHECK(cell_kind(room.pack, room.area, 70, 240) == CellKind::Empty); // below the playfield
}

TEST_CASE("a player without ground falls and lands on the floor") {
    const Room room;
    Player player{.x = 100 * kSubpixels, .y = 100 * kSubpixels};
    room.run(player, 1);
    CHECK(player.state == PlayerState::Falling);
    room.run(player, 100);
    CHECK(player.state == PlayerState::Standing);
    CHECK(player.y == 176 * kSubpixels);
}

TEST_CASE("walking moves one pixel per frame, starting on the second one") {
    const Room room;
    Player player = standing_at(100);
    room.run(player, 11, {Button::Right});
    CHECK(player.state == PlayerState::Walking);
    CHECK(player.x == 110 * kSubpixels);
}

TEST_CASE("walls stop the player") {
    Room room;
    room.block(5, 4, kWall); // columns 160-191
    Player player = standing_at(100);
    room.run(player, 200, {Button::Right});
    CHECK(player.x == 152 * kSubpixels);
}

TEST_CASE("a jump always has the same height") {
    const Room room;
    Player player = standing_at(100);
    room.run(player, 1, {}, {Button::A});
    int highest = player.y;
    for (int i = 0; i < 60; ++i) {
        room.run(player, 1);
        highest = std::min(highest, player.y);
    }
    // 24 rising frames: 24 * 0x2E0 - 0x1E * (1 + ... + 24).
    CHECK(highest == 176 * kSubpixels - 8664);
    CHECK(player.state == PlayerState::Standing);
    CHECK(player.y == 176 * kSubpixels);
}

TEST_CASE("crouching lasts while Down is held") {
    const Room room;
    Player player = standing_at(100);
    room.run(player, 5, {Button::Down});
    CHECK(player.state == PlayerState::Crouching);
    CHECK(player.y == 184 * kSubpixels);
    room.run(player, 1);
    CHECK(player.state == PlayerState::Standing);
    CHECK(player.y == 176 * kSubpixels);
}

TEST_CASE("climbing a ladder to its top") {
    Room room;
    room.block(4, 3, kLadder); // columns 128-159, rows 128-191
    room.block(4, 4, kLadder);
    Player player = standing_at(140);
    room.run(player, 1, {Button::Up});
    CHECK(player.state == PlayerState::Climbing);
    CHECK(player.x == 142 * kSubpixels);
    for (int i = 0; i < 200 && player.state == PlayerState::Climbing; ++i) {
        room.run(player, 1, {Button::Up});
    }
    REQUIRE(player.state == PlayerState::LeavingLadder);
    const int top = player.y;
    room.run(player, 16);
    CHECK(player.state == PlayerState::Standing);
    CHECK(player.y == top - 8 * kSubpixels);
}

TEST_CASE("climbing past an edge leaves the area") {
    Room room;
    for (std::size_t row = 0; row < 5; ++row) { // the floor stays
        room.block(4, row, kLadder);
    }
    Player player = standing_at(140);
    room.run(player, 1, {Button::Up});
    for (int i = 0; i < 400 && room.exit == AreaExit::None; ++i) {
        room.run(player, 1, {Button::Up});
    }
    CHECK(room.exit == AreaExit::Above);
    CHECK(player.y < 0x28 * kSubpixels);
}

TEST_CASE("the camera follows the player and stops at the ends of the area") {
    const Room room(2);
    Player player = standing_at(100);
    room.run(player, 100, {Button::Right});
    CHECK(player.x == 161 * kSubpixels);
    CHECK(player.camera == (99 - 61) * kSubpixels);
    room.run(player, 500, {Button::Right});
    CHECK(player.camera == 256 * kSubpixels);
    CHECK(player.x == 0xE0 * kSubpixels);
    room.run(player, 800, {Button::Left});
    CHECK(player.camera == 0);
    CHECK(player.x == 0x20 * kSubpixels);
}

TEST_CASE("slippery floors give speed and take it away gradually") {
    const Room room(1);
    Player player = standing_at(100);
    player.medium = Medium::Ice;
    room.run(player, 10, {Button::Right});
    CHECK(player.speed_x == 10 * 0x0C);
    room.run(player, 1);
    CHECK(player.speed_x == 10 * 0x0C - 4);
    room.run(player, 100, {Button::Right});
    CHECK(player.speed_x == kSubpixels);
}

TEST_CASE("in water A swims up, and the player keeps drifting") {
    const Room room(1);
    Player player = standing_at(100);
    player.medium = Medium::Water;
    room.run(player, 1, {}, {Button::A});
    CHECK(player.state == PlayerState::Swimming);
    CHECK(player.speed_y == 0x180);
    room.run(player, 10, {Button::Right});
    CHECK(player.speed_x == 10 * 0x08);
    CHECK(player.speed_y == 0x180 - 10 * 0x08);
    room.run(player, 1);
    CHECK(player.speed_x == 10 * 0x08 - 0x02);
}

TEST_CASE("sinking onto a gap in the floor leads to the area below") {
    Room room(1);
    for (std::size_t column = 0; column < 8; ++column) {
        room.block(column, 5, kLadder); // In water, ladder tiles are gaps.
    }
    Player player = standing_at(100);
    player.medium = Medium::Water;
    for (int i = 0; i < 200 && room.exit == AreaExit::None; ++i) {
        room.run(player, 1);
    }
    CHECK(room.exit == AreaExit::Below);
    CHECK(player.state == PlayerState::Loading);
    CHECK(player.y / kSubpixels == 0x44);
}

TEST_CASE("a falling player lands on a platform and is carried by it") {
    const Room room;
    Object &platform = room.objects.slots[kFirstPlatformSlot];
    platform = {
        .type = ObjectType::Shuttle, .x = 100 * kSubpixels, .y = 150, .base_y = 150 * kSubpixels};
    Player player{.x = 100 * kSubpixels, .y = 100 * kSubpixels, .state = PlayerState::Falling};
    for (int i = 0; i < 40 && player.state == PlayerState::Falling; ++i) {
        room.run(player, 1);
    }
    CHECK(player.state == PlayerState::Standing);
    CHECK(player.y / kSubpixels == 150 - 24);
    CHECK(platform.ridden);

    platform.speed_x = 0xC0;
    room.run(player, 1);
    CHECK(player.x == 100 * kSubpixels + 0xC0);

    platform.x = 200 * kSubpixels; // Gone from under his feet.
    room.run(player, 1);
    CHECK(player.state == PlayerState::Falling);
    CHECK_FALSE(platform.ridden);
}

TEST_CASE("a jump into a platform from below stops at it") {
    const Room room;
    room.objects.slots[kFirstPlatformSlot] = {
        .type = ObjectType::Shuttle, .x = 100 * kSubpixels, .y = 150};
    Player player{.x = 100 * kSubpixels,
                  .y = 155 * kSubpixels,
                  .speed_y = 0x200,
                  .state = PlayerState::Jumping};
    room.run(player, 1);
    CHECK(player.speed_y == -30); // Stopped, then one frame of gravity.
}
