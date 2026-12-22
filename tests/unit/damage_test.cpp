#include "game/damage.hpp"

#include <doctest/doctest.h>

using namespace gd;
using namespace gd::game;

namespace {

constexpr std::size_t kSlot = kFirstDwellerSlot; // Checked when the frame divides by four.

struct Contact {
    assets::AssetPack pack;
    Objects objects;
    Inventory inventory;
    Player player{.x = 0x80 * kSubpixels, .y = 100 * kSubpixels};

    Contact() {
        pack.enemies = {{},
                        {.animations = {1}, .flags = assets::kHarmful, .damage = 4, .box = {8, 8}}};
        pack.player_box = {5, 9};
        pack.crouch_box = {5, 6};
        objects.slots[kSlot] = Object{.type = static_cast<ObjectType>(1),
                                      .x = 0x88 * kSubpixels,
                                      .y = 104,
                                      .flags = assets::kHarmful};
    }

    void touch(std::uint8_t frame = 0) {
        resolve_contacts(player, inventory, objects, pack, {.frame = frame});
    }
};

} // namespace

TEST_CASE("an enemy takes energy and knocks a walking player back") {
    Contact contact;
    contact.touch(1);
    CHECK(contact.inventory.energy == kStartEnergy);
    contact.touch();
    CHECK(contact.inventory.energy == kStartEnergy - 4);
    CHECK(contact.player.state == PlayerState::Hurt);
    CHECK(contact.player.speed_x == -0x180);
    contact.touch();
    CHECK(contact.inventory.energy == kStartEnergy - 4); // Safe for a while.
}

TEST_CASE("a player in the air is hurt but not knocked back") {
    Contact contact;
    contact.player.state = PlayerState::Jumping;
    contact.touch();
    CHECK(contact.inventory.energy == kStartEnergy - 4);
    CHECK(contact.player.state == PlayerState::Jumping);
}

TEST_CASE("an enemy out of reach or harmless does nothing") {
    Contact contact;
    contact.objects.slots[kSlot].x = (0x80 + 13) * kSubpixels;
    contact.touch();
    contact.objects.slots[kSlot].x = 0x80 * kSubpixels;
    contact.objects.slots[kSlot].flags = 0;
    contact.touch();
    CHECK(contact.inventory.energy == kStartEnergy);
}

TEST_CASE("the yo-yo takes a hit point each time it comes back onto an enemy") {
    Contact contact;
    contact.player.x = 0x10 * kSubpixels; // Out of the enemy's reach.
    contact.pack.yoyo_box = {8, 2};
    Object &enemy = contact.objects.slots[kSlot];
    enemy.flags = 0x80 | assets::kHarmful;
    enemy.hit_points = 2;
    contact.objects.yoyo = {.stage = Yoyo::Stage::Out, .x = 0x88, .y = 104};
    contact.touch();
    contact.touch();
    CHECK(enemy.hit_points == 1);
    CHECK(enemy.stun > 0);
    contact.objects.yoyo.stage = Yoyo::Stage::Gone;
    contact.touch();
    contact.objects.yoyo.stage = Yoyo::Stage::Back;
    contact.touch();
    CHECK(enemy.type == ObjectType::Dying);
}

TEST_CASE("a pick-up is taken even by a safe player, up to what there is room for") {
    Contact contact;
    contact.pack.enemies.resize(static_cast<std::size_t>(ObjectType::Pickup) + 1);
    contact.pack.enemies.back() = {.animations = {}, .flags = assets::kHarmful, .box = {8, 8}};
    Object &pickup = contact.objects.slots[kSlot];
    pickup.type = ObjectType::Pickup;
    pickup.shot = 3; // Keys.
    contact.player.safety = 10;
    contact.inventory.max_keys = 2;
    contact.touch();
    CHECK(contact.inventory.keys == 2);
    CHECK(pickup.type == ObjectType::Removed);
}

TEST_CASE("a thief takes what it is after, and gives up on a player without it") {
    for (const bool guarded : {true, false}) {
        Contact contact;
        contact.pack.enemies.resize(static_cast<std::size_t>(ObjectType::Thief) + 1);
        contact.pack.enemies.back() = {.animations = {}, .flags = assets::kHarmful, .box = {8, 8}};
        Object &thief = contact.objects.slots[kSlot];
        thief.type = ObjectType::Thief;
        thief.state = 1;
        contact.inventory.has_boomerang = guarded;
        contact.touch();
        CHECK(thief.state == (guarded ? 4 : 5));
        CHECK_FALSE(contact.inventory.has_boomerang);
        CHECK(contact.inventory.energy == kStartEnergy);
    }
}
