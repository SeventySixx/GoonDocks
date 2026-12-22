// Synthetic rooms only: no ROM content may appear in the tests.
#include "game/state.hpp"

#include <doctest/doctest.h>

using namespace gd;
using namespace gd::game;

namespace {

// Two screens with a floor at row 192, a door where the player stands and a room that leads back.
assets::AssetPack door_pack() {
    assets::AssetPack pack;
    assets::Theme theme;
    theme.collision_limits = {1, 2, 3};
    theme.blocks.resize(2);
    theme.blocks[1].tiles.fill(2); // solid
    pack.themes = {theme};
    assets::Screen screen;
    for (std::size_t column = 0; column < 8; ++column) {
        screen.blocks[5 * 8 + column] = 1;
    }
    pack.areas.resize(1);
    pack.areas[0].screens = {screen, screen};
    pack.animations = {{.id = 0, .holds = true, .sprites = {7}}};
    pack.interiors.doors = {{.x = 112, .y = 160}};
    pack.interiors.rooms = {{.character = 3}};
    assets::RoomView hall{.character = 3, .dark = false, .blocks = {}, .exits = {}};
    hall.exits = {{.direction = assets::Direction::Down, .column = 20, .row = 176}};
    pack.interiors.views = {hall};
    return pack;
}

GameState standing() {
    GameState state;
    state.player.x = 128 * kSubpixels;
    state.player.y = 176 * kSubpixels;
    return state;
}

} // namespace

TEST_CASE("energy lasts through a room") {
    const assets::AssetPack pack = door_pack();
    GameState state = standing();
    enter_area(state, pack);
    state.inventory.energy = 10;
    const auto tap = [&](Button button) {
        InputFrame input;
        input.press(button);
        step(state, pack, input);
        step(state, pack, {});
    };
    tap(Button::Up);
    REQUIRE(state.visit);
    tap(Button::A);
    tap(Button::Down);
    REQUIRE_FALSE(state.visit);
    CHECK(state.inventory.energy == 10);
}

TEST_CASE("a life is lost, then the player comes back; after the last one, Start goes on") {
    assets::AssetPack pack = door_pack();
    pack.areas[0].restarts = {{.page = 0, .column = 64, .row = 176}};
    GameState state = standing();
    enter_area(state, pack);
    state.inventory.keys = 3;
    const auto die = [&] {
        state.inventory.energy = 0;
        step(state, pack, {});
        REQUIRE(state.death);
        for (int i = 0; i < 300 && state.death && state.death->stage != Death::Stage::Over; ++i) {
            step(state, pack, {});
        }
    };
    die();
    CHECK_FALSE(state.death);
    CHECK(state.inventory.lives == kStartLives - 1);
    CHECK(state.inventory.energy == kStartEnergy);
    CHECK(state.inventory.keys == 3);
    CHECK(state.player.x == 64 * kSubpixels);
    die();
    die();
    REQUIRE(state.death);
    InputFrame start;
    start.press(Button::Start);
    step(state, pack, start);
    CHECK_FALSE(state.death);
    CHECK(state.inventory.lives == kStartLives);
    CHECK(state.inventory.keys == 0);
}

TEST_CASE("a way up that has to be opened does not let out until it is") {
    assets::AssetPack pack = door_pack();
    pack.interiors.views[0].exits = {{.direction = assets::Direction::Up,
                                      .column = 20,
                                      .row = 176,
                                      .opening = assets::Opening::Hidden}};
    GameState state = standing();
    enter_area(state, pack);
    const auto tap = [&](Button button) {
        InputFrame input;
        input.press(button);
        step(state, pack, input);
        step(state, pack, {});
    };
    tap(Button::Up);
    REQUIRE(state.visit);
    tap(Button::A);
    tap(Button::Up);
    REQUIRE(state.visit);
    state.visit->up_open = true;
    tap(Button::Up);
    CHECK_FALSE(state.visit);
}
