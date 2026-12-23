// Synthetic rooms only: no ROM content may appear in the tests.
#include "app/play_session.hpp"
#include "render/play_image.hpp"

#include <doctest/doctest.h>

using namespace gd;

namespace {

constexpr std::uint8_t kBlack = 0x0F;
constexpr std::uint8_t kBackground = 1;
constexpr std::uint8_t kSprite = 2;

// Two screens with a floor at row 192, and a one-piece sprite whose top left pixel is opaque.
assets::AssetPack floor_pack() {
    assets::AssetPack pack;
    assets::Tile dot{};
    dot[0] = 1;
    pack.graphics_sets = {assets::GraphicsSet{{assets::TilePatch{0, {dot}}}}};
    std::vector<std::uint8_t> colors(32, kBackground);
    colors[17] = kSprite;
    pack.palettes = {{0, colors}};
    assets::Theme theme;
    theme.collision_limits = {1, 2, 3};
    theme.blocks.resize(2);
    theme.blocks[1].tiles.fill(2); // solid, drawn with an empty tile
    pack.themes = {theme};
    assets::Screen screen;
    for (std::size_t column = 0; column < 8; ++column) {
        screen.blocks[5 * 8 + column] = 1;
    }
    pack.areas.resize(1);
    pack.areas[0].screens = {screen, screen};
    pack.sprites = {{7, {{.x = 0, .y = 0, .tile = 0}}}};
    pack.animations = {{.id = 0, .holds = true, .sprites = {7}}};
    return pack;
}

std::uint8_t at(const IndexedImage &image, int x, int y) {
    return image[static_cast<std::size_t>(y * kScreenWidth + x)];
}

} // namespace

TEST_CASE("the sprite is drawn one row below the player, mirrored when facing left") {
    const assets::AssetPack pack = floor_pack();
    game::Player player{.x = 100 * game::kSubpixels, .y = 100 * game::kSubpixels};
    player.animation.sprite = 7;
    IndexedImage image = draw_play(pack, pack.areas[0], player, {});
    CHECK(at(image, 100, 101) == kSprite);
    CHECK(at(image, 100, 100) == kBackground);
    CHECK(at(image, 100, 10) == kBlack); // status bar rows

    player.facing_left = true;
    image = draw_play(pack, pack.areas[0], player, {});
    CHECK(at(image, 99, 101) == kSprite);
}

TEST_CASE("a session puts the player on the floor, and Start pauses") {
    const assets::AssetPack pack = floor_pack();
    PlaySession session(pack);
    const game::Player start = session.player();
    CHECK(start.x == 0x80 * game::kSubpixels);
    CHECK(start.y == 176 * game::kSubpixels);
    CHECK(start.animation.sprite == 7);

    InputFrame right;
    right.press(Button::Right);
    for (int i = 0; i < 20; ++i) {
        session.step(right);
    }
    CHECK(session.player().x > start.x);

    InputFrame pause;
    pause.press(Button::Start);
    session.step(pause);
    const game::Player paused = session.player();
    for (int i = 0; i < 20; ++i) {
        session.step(right);
    }
    CHECK(session.player() == paused);
    session.step({});
    // The menu is drawn in the dark first, and only then heard; leaving it takes a moment too.
    for (int i = 0; i < 16; ++i) {
        session.step({});
    }
    session.step(pause);
    for (int i = 0; i < 30; ++i) {
        session.step(right);
    }
    CHECK(session.player().x > paused.x);
    CHECK_FALSE(session.select(0, 0, 2));
    CHECK(session.select(0, 0, 1));
    CHECK(session.player().camera == 256 * game::kSubpixels);
}

TEST_CASE("Up at a door leads into a room, and GO leads out of it") {
    assets::AssetPack pack = floor_pack();
    // The player appears at (128, 176): the door for that place has its corner 16 up and left.
    pack.interiors.doors = {{.x = 112, .y = 160}};
    pack.interiors.rooms = {{.character = 3}};
    assets::RoomView hall{.character = 3, .dark = false, .blocks = {}, .exits = {}};
    hall.exits = {{.direction = assets::Direction::Right, .inner = true, .target = 9}};
    assets::RoomView back{.character = 9, .dark = false, .blocks = {}, .exits = {}};
    back.exits = {{.direction = assets::Direction::Down, .column = 20, .row = 176}};
    pack.interiors.views = {hall, back};

    PlaySession session(pack);
    const auto tap = [&session](Button button) {
        InputFrame input;
        input.press(button);
        session.step(input);
        session.step({});
    };
    tap(Button::Up);
    CHECK_FALSE(session.room()); // The door opens and closes first.
    for (int i = 0; i < 100 && !session.room(); ++i) {
        session.step({});
    }
    REQUIRE(session.room() == 0);
    tap(Button::Right); // GO has not been chosen yet.
    tap(Button::A);
    tap(Button::Down); // Not a way out of the first view.
    CHECK(session.room() == 0);
    tap(Button::Right);
    CHECK(session.room() == 0);
    tap(Button::A);
    tap(Button::Down);
    CHECK_FALSE(session.room());
    // Column 20 is 320 pixels into the world: the camera centres it.
    CHECK(session.player().camera == 192 * game::kSubpixels);
    CHECK(session.player().x == 128 * game::kSubpixels);
    CHECK(session.player().y == 176 * game::kSubpixels);
}
