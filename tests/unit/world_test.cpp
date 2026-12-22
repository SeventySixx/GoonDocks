// Synthetic areas only: no ROM content may appear in the tests.
#include "game/world.hpp"

#include <doctest/doctest.h>

using namespace gd;
using namespace gd::game;

namespace {

assets::AssetPack areas() {
    assets::AssetPack pack;
    for (const auto &[layer, index] : {std::pair{0, 3}, {0, 4}, {0, 5}, {2, 3}, {2, 4}}) {
        assets::Area area;
        area.layer = static_cast<std::uint8_t>(layer);
        area.index = static_cast<std::uint8_t>(index);
        area.screens.resize(8);
        pack.areas.push_back(area);
    }
    return pack;
}

Player climber(int column) {
    return Player{.camera = column * kSubpixels,
                  .y = 0xD4 * kSubpixels + 0x60,
                  .state = PlayerState::Climbing};
}

} // namespace

TEST_CASE("ladders lead to the area with the next number") {
    const assets::AssetPack pack = areas();
    Player player = climber(0x120);
    CHECK(cross_area(pack, 0, AreaExit::Below, player) == 1);
    CHECK(player.camera == 0x120 * kSubpixels);
    CHECK(player.y == 0x28 * kSubpixels + 0x60);
    CHECK(cross_area(pack, 1, AreaExit::Above, player) == 0);
    CHECK(player.y == 0xD4 * kSubpixels + 0x60);
}

TEST_CASE("the upper floors of the east side are in layer 2") {
    const assets::AssetPack pack = areas();
    Player player = climber(0x700);
    CHECK(cross_area(pack, 2, AreaExit::Above, player) == 4);
    CHECK(player.camera == 0x60 * kSubpixels);
    CHECK(cross_area(pack, 3, AreaExit::Below, player) == 1);
    CHECK(player.camera == 0x700 * kSubpixels);
}

TEST_CASE("a way that leads nowhere changes nothing") {
    const assets::AssetPack pack = areas();
    Player player = climber(0);
    const Player before = player;
    CHECK_FALSE(cross_area(pack, 0, AreaExit::Above, player));
    CHECK_FALSE(cross_area(pack, 0, AreaExit::None, player));
    CHECK(player == before);
}

TEST_CASE("a door is entered within a few pixels of it") {
    assets::AssetPack pack = areas();
    pack.interiors.doors = {{.layer = 0, .area = 3, .x = 288, .y = 96, .room = 9}};
    const auto at = [&pack](int x, int y) {
        const Player player{
            .camera = 176 * kSubpixels, .x = (x - 176) * kSubpixels, .y = y * kSubpixels};
        return find_door(pack, 0, player, Objects{});
    };
    CHECK(at(304, 112) == 9);
    CHECK(at(301, 109) == 9);
    CHECK(at(308, 116) == 9);
    CHECK_FALSE(at(300, 112));
    CHECK_FALSE(at(309, 112));
    CHECK_FALSE(at(304, 117));
}

TEST_CASE("the theme in view decides what the player moves in") {
    assets::Area area;
    area.first_screen = 2;
    area.screens.resize(2);
    area.screens[0].theme = 4;
    area.screens[1].theme = 2;
    CHECK(medium_at(area, 2 * 256) == Medium::Ice);
    CHECK(medium_at(area, 3 * 256 - 1) == Medium::Ice);
    CHECK(medium_at(area, 3 * 256) == Medium::Water);
}

TEST_CASE("a dive comes out where it went in, on the other side") {
    const assets::AssetPack pack = areas();
    Player player{
        .camera = 0x135 * kSubpixels, .y = 0x44 * kSubpixels, .state = PlayerState::Loading};
    CHECK(cross_area(pack, 0, AreaExit::Below, player) == 1);
    CHECK(player.y == 0x44 * kSubpixels);
    CHECK(player.camera == 0x135 * kSubpixels);
}

TEST_CASE("a locked door opens to a bomb going off next to it") {
    assets::AssetPack pack = areas();
    pack.interiors.doors = {
        {.layer = 0, .area = 3, .x = 288, .y = 96, .room = 9, .lock = assets::kBombDoor}};
    Objects objects;
    const Player player{.camera = 176 * kSubpixels, .x = 128 * kSubpixels, .y = 112 * kSubpixels};
    CHECK_FALSE(find_door(pack, 0, player, objects));
    objects.arms[0] = {.type = Arm::kBomb, .x = 128 << 8, .y = 112 << 8};
    open_doors(objects, pack, 0, 176, 1); // Not gone off yet.
    CHECK_FALSE(objects.opened[0]);
    objects.arms[0].state = 2;
    open_doors(objects, pack, 0, 176, 2); // Looked at on odd frames only.
    CHECK_FALSE(objects.opened[0]);
    open_doors(objects, pack, 0, 176, 1);
    CHECK(objects.opened[0]);
    CHECK(find_door(pack, 0, player, objects) == 9);
}

