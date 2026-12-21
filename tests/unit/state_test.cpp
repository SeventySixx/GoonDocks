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
        CHECK(step(state, pack, input) == StepResult::Playing);
        CHECK(step(state, pack, {}) == StepResult::Playing);
    };
    tap(Button::Up);
    REQUIRE(state.visit);
    tap(Button::A);
    tap(Button::Down);
    REQUIRE_FALSE(state.visit);
    CHECK(state.inventory.energy == 10);
}

TEST_CASE("a player with no energy left is lost") {
    const assets::AssetPack pack = door_pack();
    GameState state = standing();
    enter_area(state, pack);
    state.inventory.energy = 0;
    CHECK(step(state, pack, {}) == StepResult::Lost);
}
