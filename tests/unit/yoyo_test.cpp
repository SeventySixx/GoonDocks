#include "game/yoyo.hpp"

#include <doctest/doctest.h>

using namespace gd;
using namespace gd::game;

namespace {

assets::AssetPack pack_with_yoyo() {
    assets::AssetPack pack;
    // Three poses a frame each, the last one being the one the yo-yo turns on.
    for (const AnimationId id : {AnimationId::YoyoOut, AnimationId::YoyoBack}) {
        pack.animations.push_back(
            {.id = static_cast<std::uint8_t>(id), .duration = 0, .sprites = {1, 2, 3, 4, 5, 6}});
    }
    for (auto &path : pack.yoyo_paths) {
        for (std::size_t pose = 0; pose < path.size(); ++pose) {
            path[pose] = {static_cast<std::uint8_t>(10 + 4 * pose), 8};
        }
    }
    return pack;
}

} // namespace

TEST_CASE("the yo-yo goes out, waits, comes back and ends the attack") {
    const assets::AssetPack pack = pack_with_yoyo();
    Player player{.x = 0x80 * kSubpixels, .y = 100 * kSubpixels, .state = PlayerState::Walking};
    Objects objects;
    throw_yoyo(player, objects);
    CHECK(player.state == PlayerState::Attacking);
    CHECK(player.previous == PlayerState::Walking);
    CHECK(objects.yoyo.stage == Yoyo::Stage::Out);

    int frames = 0;
    bool held = false;
    while (player.state == PlayerState::Attacking && frames < 200) {
        step_yoyo(player, objects, pack);
        held = held || objects.yoyo.stage == Yoyo::Stage::Held;
        ++frames;
    }
    CHECK(held);
    CHECK(player.state == PlayerState::Walking);
    CHECK(objects.yoyo.stage == Yoyo::Stage::Removed);
    step_yoyo(player, objects, pack);
    CHECK(objects.yoyo.stage == Yoyo::Stage::Gone);
}

TEST_CASE("it is thrown ahead of the player, and only once") {
    const assets::AssetPack pack = pack_with_yoyo();
    Player player{.x = 0x80 * kSubpixels, .y = 100 * kSubpixels, .facing_left = true};
    Objects objects;
    throw_yoyo(player, objects);
    step_yoyo(player, objects, pack);
    CHECK(objects.yoyo.x < 0x80);
    CHECK(objects.yoyo.y == 108);
    const Yoyo out = objects.yoyo;
    throw_yoyo(player, objects);
    CHECK(objects.yoyo == out);
}
