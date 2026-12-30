// Synthetic rooms only: no ROM content may appear in the tests.
#include "game/collision.hpp"
#include "game/weapons.hpp"

#include <doctest/doctest.h>

#include <algorithm>

using namespace gd;
using namespace gd::game;

namespace {

// One screen with a floor at row 192.
assets::AssetPack floor_pack() {
    assets::AssetPack pack;
    pack.graphics_sets = {assets::GraphicsSet{}};
    assets::Theme theme;
    theme.collision_limits = {1, 2, 3};
    theme.blocks.resize(2);
    theme.blocks[1].tiles.fill(2); // Solid.
    pack.themes = {theme};
    assets::Screen screen;
    for (std::size_t column = 0; column < 8; ++column) {
        screen.blocks[5 * 8 + column] = 1;
    }
    pack.areas.resize(1);
    pack.areas[0].screens = {screen};
    return pack;
}

Player standing(int x, int y) {
    return Player{.x = x * kSubpixels, .y = y * kSubpixels};
}

// Runs the frames with the player away from the bomb.
void run(Objects &objects, Player &player, Inventory &inventory, const assets::AssetPack &pack,
         int frames) {
    for (int i = 0; i < frames; ++i) {
        step_arms(player, objects, inventory, pack, pack.areas[0], 0, 1);
    }
}

} // namespace

TEST_CASE("a bomb takes ammunition, falls, waits, goes off and goes away") {
    const assets::AssetPack pack = floor_pack();
    Objects objects;
    Player player = standing(40, 150);
    Inventory inventory;
    inventory.sub_weapon = 1;
    inventory.ammo_1 = 2;
    throw_arm(player, objects, inventory);
    CHECK(inventory.ammo_1 == 1);
    CHECK(objects.arms[0].type == Arm::kBomb);
    CHECK(player.state == PlayerState::Standing); // A bomb is not an attack.

    // Away from the player, which it would hurt.
    player.x = 200 * kSubpixels;
    run(objects, player, inventory, pack, 45);
    CHECK(objects.arms[0].state == 1);
    CHECK(((objects.arms[0].y >> 8) & 0xFF) % 8 == 0);
    CHECK(objects.arms[0].timer < 60);

    run(objects, player, inventory, pack, 20);
    CHECK(objects.arms[0].state == 2); // Gone off.
    run(objects, player, inventory, pack, 70);
    CHECK(objects.arms[0].type == 0);
}

TEST_CASE("no ammunition, no throw; two weapons at most") {
    const assets::AssetPack pack = floor_pack();
    Objects objects;
    Player player = standing(40, 100);
    Inventory inventory;
    inventory.sub_weapon = 1;
    throw_arm(player, objects, inventory);
    CHECK(objects.arms[0].type == 0);
    inventory.ammo_1 = 5;
    for (int i = 0; i < 3; ++i) {
        throw_arm(player, objects, inventory);
    }
    CHECK(inventory.ammo_1 == 3);
    CHECK(objects.arms[1].type == Arm::kBomb);
}

TEST_CASE("a flame makes the player attack for 16 frames and flies off the screen") {
    const assets::AssetPack pack = floor_pack();
    Objects objects;
    Player player = standing(40, 100);
    Inventory inventory;
    inventory.sub_weapon = 2;
    inventory.ammo_2 = 1;
    throw_arm(player, objects, inventory);
    CHECK(player.state == PlayerState::Attacking);
    CHECK(player.attack_timer == 16);
    CHECK(objects.arms[0].type == Arm::kFire);
    CHECK_FALSE(objects.arms[0].left);
    player.x = 10 * kSubpixels;
    run(objects, player, inventory, pack, 200);
    // It rose faster than it fell back, and left through the top or the edge.
    CHECK(objects.arms[0].type == 0);
}

TEST_CASE("a bomb that goes off next to the player hurts, once the player is not safe") {
    const assets::AssetPack pack = floor_pack();
    Objects objects;
    Player player = standing(40, 100);
    Inventory inventory;
    inventory.sub_weapon = 1;
    inventory.ammo_1 = 1;
    throw_arm(player, objects, inventory);
    player.y = 190 * kSubpixels; // Next to where it falls.
    const int before = inventory.energy;
    run(objects, player, inventory, pack, 140);
    CHECK(inventory.energy == before - 8);
    CHECK(player.safety > 0);
}

TEST_CASE("the slingshot shoots twice at once, and the last shot gives the yo-yo back") {
    const assets::AssetPack pack = floor_pack();
    Objects objects;
    Player player = standing(100, 150);
    Inventory inventory;
    inventory.weapon = 1;
    inventory.has_slingshot = true;
    inventory.slingshot_shots = 2;
    throw_weapon(player, objects, inventory, {});
    CHECK(player.state == PlayerState::Attacking);
    throw_weapon(player, objects, inventory, {});
    CHECK(objects.shots[0].type == Arm::kShot);
    CHECK(objects.shots[1].type == Arm::kShot);
    CHECK(inventory.weapon == 0);
    CHECK_FALSE(inventory.has_slingshot);
    // Both slots are taken: not even the yo-yo goes out.
    throw_weapon(player, objects, inventory, {});
    CHECK(objects.yoyo.stage == Yoyo::Stage::Gone);
    run(objects, player, inventory, pack, 60);
    CHECK(objects.shots[0].type == 0);
    CHECK(objects.shots[1].type == 0);
}

TEST_CASE("the boomerang flies out and comes back to the player") {
    const assets::AssetPack pack = floor_pack();
    Objects objects;
    Player player = standing(100, 100);
    Inventory inventory;
    inventory.weapon = 2;
    throw_weapon(player, objects, inventory, {});
    CHECK(objects.shots[0].type == Arm::kBoomerang);
    run(objects, player, inventory, pack, 20);
    CHECK((objects.shots[0].x >> 8) > 120); // Ahead, to the right.
    run(objects, player, inventory, pack, 200);
    CHECK(objects.shots[0].type == 0);
}


TEST_CASE("in a wide view a shot flies as far as is in sight, and no further") {
    const assets::AssetPack pack = floor_pack();
    for (const View view : {View{}, View{0, 170}, View{170, 0}}) {
        Objects objects;
        const bool left = view.before > 0;
        Player player = standing(left ? 40 : 200, 100);
        player.facing_left = left;
        Inventory inventory;
        inventory.weapon = 1;
        inventory.slingshot_shots = 5;
        throw_weapon(player, objects, inventory, {});
        REQUIRE(objects.shots[0].type == Arm::kShot);
        int lowest = 128;
        int highest = 128;
        for (int i = 0; i < 200 && objects.shots[0].type != 0; ++i) {
            step_arms(player, objects, inventory, pack, pack.areas[0], 0, 1, view);
            if (objects.shots[0].type != 0) {
                lowest = std::min(lowest, objects.shots[0].x >> 8);
                highest = std::max(highest, objects.shots[0].x >> 8);
            }
        }
        CHECK(objects.shots[0].type == 0);
        CHECK(lowest >= 8 - view.before);
        CHECK(highest < 248 + view.after);
        if (view.wide()) {
            CHECK((left ? lowest < 0 : highest >= 256));
        }
    }
}
