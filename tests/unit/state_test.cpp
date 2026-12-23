// Synthetic rooms only: no ROM content may appear in the tests.
#include "game/death.hpp"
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

// Lets the door a player has asked for open and close.
void go_through(GameState &state, const assets::AssetPack &pack) {
    for (int i = 0; i < 100 && state.door; ++i) {
        step(state, pack, {});
    }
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
    REQUIRE(state.door);
    go_through(state, pack);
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
        while (state.loading > 0) { // The dark of the load.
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
    // No pages in this pack: the question is put at once, and Start answers it.
    step(state, pack, {});
    step(state, pack, start);
    REQUIRE(state.death);
    for (int i = 0; i <= kGameStartFrames; ++i) { // "GAME START".
        REQUIRE(state.death);
        step(state, pack, {});
    }
    CHECK_FALSE(state.death);
    CHECK(state.inventory.lives == kStartLives);
    CHECK(state.inventory.keys == 0);
}

TEST_CASE("after the last life, Select shows the password and then gives the game up") {
    const assets::AssetPack pack = door_pack();
    GameState state = standing();
    enter_area(state, pack);
    state.inventory.lives = 1;
    state.inventory.energy = 0;
    for (int i = 0; i < 300; ++i) {
        step(state, pack, {});
    }
    REQUIRE(state.death);
    InputFrame select;
    select.press(Button::Select);
    step(state, pack, select);
    CHECK(state.death->over.stage == GameOver::Stage::Telling);
    step(state, pack, {});
    CHECK(state.death->over.stage == GameOver::Stage::Shown);
    step(state, pack, select);
    CHECK(state.death->over.stage == GameOver::Stage::Leave);
}

TEST_CASE("the ending is told, its last words stay, and Start leaves it") {
    const assets::AssetPack pack = door_pack();
    GameState state = standing();
    enter_area(state, pack);
    state.ending = begin_ending();
    InputFrame start;
    start.press(Button::Start);
    // No pages in this pack: it is over at once.
    step(state, pack, {});
    CHECK(state.ending->stage == Ending::Stage::Last);
    CHECK_FALSE(state.pause);
    step(state, pack, start);
    CHECK(state.ending->stage == Ending::Stage::Leave);
    CHECK_FALSE(state.pause);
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
    go_through(state, pack);
    REQUIRE(state.visit);
    tap(Button::A);
    tap(Button::Up);
    REQUIRE(state.visit);
    state.visit->up_open = true;
    tap(Button::Up);
    CHECK_FALSE(state.visit);
}

TEST_CASE("the game asks for the music, the door and the menus, and Select stops it") {
    assets::AssetPack pack = door_pack();
    pack.sound.theme_music = {0x56};
    GameState state = standing();
    enter_area(state, pack);
    const auto heard = [&](Button button) {
        InputFrame input;
        input.press(button);
        step(state, pack, input);
        const Sounds sounds = state.sounds;
        step(state, pack, {});
        return sounds.requests;
    };
    step(state, pack, {});
    // A new game opens with its own tune.
    CHECK(state.sounds.requests == std::vector<Request>{{0x60, false}, {0x53, false}});
    // The door is heard at once, what is inside once it has closed.
    CHECK(heard(Button::Up) == std::vector<Request>{{0x2C, false}});
    std::vector<Request> inside;
    for (int i = 0; i < 100 && state.door; ++i) {
        step(state, pack, {});
        inside = state.sounds.requests;
    }
    CHECK(inside == std::vector<Request>{{0x60, false}, {0x3E, false}});
    CHECK(heard(Button::Down) == std::vector<Request>{{0x04, false}});
    CHECK(heard(Button::Up) == std::vector<Request>{{0x04, false}});
    static_cast<void>(heard(Button::A));
    // Out again: the theme's tune, after the door.
    // The pack has no door in the area it leads to by this exit: the area is loaded in the
    // dark, and its tune asked for when that ends.
    CHECK(heard(Button::Down) == std::vector<Request>{{0x60, false}});
    std::vector<Request> loaded;
    while (state.loading > 0) {
        step(state, pack, {});
        loaded = state.sounds.requests;
    }
    CHECK(loaded == std::vector<Request>{{0x60, true}, {0x56, true}});
    CHECK(heard(Button::Select) == std::vector<Request>{{0x5F, false}});
    CHECK(state.frozen);
    CHECK(heard(Button::A).empty());
    CHECK(heard(Button::Select).empty());
    CHECK_FALSE(state.frozen);
    CHECK(heard(Button::A) == std::vector<Request>{{0x16, false}});
}
