// Synthetic areas only: no ROM content may appear in the tests.
#include "game/objects.hpp"
#include "game/player.hpp"

#include <doctest/doctest.h>

#include <algorithm>

using namespace gd;
using namespace gd::game;

namespace {

// Three screens of empty blocks, so there are no walls.
struct Sky {
    assets::AssetPack pack;
    assets::Area area;

    explicit Sky(assets::PlatformSpawn platform) {
        assets::Theme theme;
        theme.collision_limits = {1, 2, 3};
        theme.blocks.resize(1);
        pack.themes = {theme};
        area.screens.assign(3, assets::Screen{});
        area.platforms = {platform};
    }
};

constexpr std::size_t kSlot = kFirstPlatformSlot;

} // namespace

TEST_CASE("platforms appear and leave with the camera") {
    const Sky sky({.x = 0x180, .y = 100, .type = 0x38});
    Objects objects = load_objects(sky.area, 0);
    CHECK(objects.slots[kSlot].type == ObjectType::None);
    for (int column = 1; column <= 0x200; ++column) {
        step_objects(objects, sky.pack, sky.area, column * kSubpixels);
        const bool there = objects.slots[kSlot].type == ObjectType::Bobbing;
        // From its column entering on the right until it is well past the left side. It appears
        // a pixel short, as in the original, so it leaves a pixel early.
        CHECK(there == (column >= 0x180 - 0xF0 && column < 0x180 + 64));
    }
}

TEST_CASE("a bobbing platform swings around a point below where it starts") {
    const Sky sky({.x = 0x80, .y = 100, .type = 0x38});
    Objects objects = load_objects(sky.area, 0);
    int highest = 255;
    int lowest = 0;
    for (int i = 0; i < 600; ++i) {
        step_objects(objects, sky.pack, sky.area, 0);
        highest = std::min(highest, objects.slots[kSlot].y);
        lowest = std::max(lowest, objects.slots[kSlot].y);
    }
    // Rounding makes the swing a little uneven.
    CHECK(highest >= 96);
    CHECK(highest <= 104);
    CHECK(lowest >= 100 + 2 * 0x38 - 4);
    CHECK(lowest <= 100 + 2 * 0x38 + 10);
}

TEST_CASE("a timed platform goes, rests and comes back") {
    const Sky sky({.x = 0x40, .y = 100, .type = 0x3A});
    Objects objects = load_objects(sky.area, 0);
    const auto run = [&](int frames) {
        for (int i = 0; i < frames; ++i) {
            step_objects(objects, sky.pack, sky.area, 0);
        }
        return objects.slots[kSlot].x;
    };
    const int start = run(1); // Getting ready.
    const int far = run(64);
    CHECK(far == start + 63 * 0xC0);
    CHECK(run(32) == far);
    CHECK(run(63) == start);
}
