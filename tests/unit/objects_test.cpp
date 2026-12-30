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
    mutable Progress progress{};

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
        step_objects(objects, sky.pack, sky.area, {.camera = column * kSubpixels}, {.frame = 1}, {},
                     sky.progress);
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
        step_objects(objects, sky.pack, sky.area, {}, {.frame = 1}, {}, sky.progress);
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
            step_objects(objects, sky.pack, sky.area, {}, {.frame = 1}, {}, sky.progress);
        }
        return objects.slots[kSlot].x;
    };
    const int start = run(1); // Getting ready.
    const int far = run(64);
    CHECK(far == start + 63 * 0xC0);
    CHECK(run(32) == far);
    CHECK(run(63) == start);
}

TEST_CASE("an enemy of the screen appears after a while, away from the player") {
    Sky sky({.x = 0x300, .y = 100, .type = 0x38});
    sky.area.dwellers = {{.x = 0x80, .y = 100, .type = 1, .slot = 2}};
    Objects objects = load_objects(sky.area, 0);
    const Object &slot = objects.slots[kFirstDwellerSlot + 2];
    const auto check = [&](int times, Viewer viewer) {
        for (int i = 0; i < times; ++i) {
            step_objects(objects, sky.pack, sky.area, viewer, {.frame = 0x20}, {}, sky.progress);
        }
    };
    const Viewer away{.x = 0x10 * kSubpixels, .y = 100 * kSubpixels};
    check(5, away);
    CHECK(slot.type == ObjectType::None);
    check(1, away);
    CHECK(slot.type == static_cast<ObjectType>(1));
    CHECK(slot.x == 0x80 * kSubpixels);

    objects = load_objects(sky.area, 0);
    check(10, {.x = 0x80 * kSubpixels, .y = 100 * kSubpixels});
    CHECK(slot.type == ObjectType::None);
}

TEST_CASE("an enemy enters as the screen scrolls towards it") {
    Sky sky({.x = 0x300, .y = 100, .type = 0x38});
    sky.area.intruders = {{}, {.x = 0x180, .y = 80, .type = 8, .slot = 1}};
    Objects objects = load_objects(sky.area, 0);
    const Object &slot = objects.slots[kFirstIntruderSlot + 1];
    int appeared = 0;
    for (int column = 1; column <= 0x100 && appeared == 0; ++column) {
        step_objects(objects, sky.pack, sky.area, {.camera = column * kSubpixels}, {.frame = 1}, {},
                     sky.progress);
        appeared = slot.type == ObjectType::None ? 0 : column;
    }
    CHECK(appeared == 0x80); // Its column at the right edge of the screen.
}

TEST_CASE("the view of a wide image stays within the area") {
    const Sky sky({.x = 0x180, .y = 100, .type = 0x38}); // Three screens.
    CHECK_FALSE(view_of(sky.area, 100, 256).wide());
    CHECK(view_of(sky.area, 0, 426).before == 0); // At the first screen all of it is on the right.
    CHECK(view_of(sky.area, 0, 426).after == 170);
    CHECK(view_of(sky.area, 200, 426).before == 85);
    CHECK(view_of(sky.area, 512, 426).before == 170); // At the last one, on the left.
}

TEST_CASE("in a wide view a platform is there further out, and moves at once") {
    const Sky sky({.x = 0x130, .y = 100, .type = 0x3A}); // Right of the original's screen.
    const View view{0, 170};
    Objects objects = load_objects(sky.area, 0, {}, {}, view);
    const auto run = [&](int frames) {
        for (int i = 0; i < frames; ++i) {
            step_objects(objects, sky.pack, sky.area, {.view = view}, {.frame = 1}, {},
                         sky.progress);
        }
        return objects.slots[kSlot].x;
    };
    const int start = run(1);
    CHECK(objects.slots[kSlot].type == ObjectType::Timed);
    CHECK(run(32) > start);
}

TEST_CASE("a shuttle that appears past where it turns round does not leave for good") {
    const Sky sky({.x = 0x160, .y = 100, .type = 0x39});
    const View view{0, 170};
    Objects objects = load_objects(sky.area, 0, {}, {}, view);
    for (int i = 0; i < 100; ++i) {
        step_objects(objects, sky.pack, sky.area, {.view = view}, {.frame = 1}, {}, sky.progress);
    }
    CHECK(objects.slots[kSlot].type == ObjectType::Shuttle);
    CHECK((objects.slots[kSlot].x >> 8) < 0x160);
}

TEST_CASE("a view widened on the way brings in the platforms now in sight") {
    const Sky sky({.x = 0x120, .y = 100, .type = 0x38});
    Objects objects = load_objects(sky.area, 0);
    CHECK(objects.slots[kSlot].type == ObjectType::None);
    refit_platforms(objects, sky.area, 0, {0, 170});
    CHECK(objects.slots[kSlot].type == ObjectType::Bobbing);
    CHECK((objects.slots[kSlot].x >> 8) == 0x120);
}

TEST_CASE("enemies that appear in place do so as far as is in sight") {
    Sky sky({.x = 0x40, .y = 100, .type = 0x38});
    sky.pack.enemies.resize(2);
    sky.pack.enemies[1].animations = {0};
    sky.area.dwellers = {{.x = 0x128, .y = 40, .type = 1, .slot = 0}};
    for (const View view : {View{}, View{85, 85}}) {
        Objects objects = load_objects(sky.area, 0, {}, {}, view);
        objects.slots[kFirstDwellerSlot].delay = 0;
        step_objects(objects, sky.pack, sky.area, {.view = view}, {.frame = 0}, {}, sky.progress);
        const Object &dweller = objects.slots[kFirstDwellerSlot];
        CHECK((dweller.type != ObjectType::None) == view.wide());
        if (view.wide()) {
            CHECK((dweller.x >> 8) == 0x128);
        }
    }
}
