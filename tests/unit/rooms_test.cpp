// Synthetic rooms only: no ROM content may appear in the tests.
#include "game/rooms.hpp"

#include <doctest/doctest.h>

using namespace gd;
using namespace gd::game;

namespace {

constexpr int kNothingHere = 0x11;

assets::AssetPack rooms_pack(assets::RoomView view) {
    assets::AssetPack pack;
    view.character = 3;
    pack.interiors.views = {view};
    pack.interiors.messages.assign(96, {1, 2});
    return pack;
}

// Presses a button and lets whatever is said be typed out.
void press(Visit &visit, const assets::AssetPack &pack, Inventory &inventory, Button button) {
    InputFrame input;
    input.press(button);
    step_room(visit, pack, inventory, input);
    for (int i = 0; i < 100 && visit.typing(pack); ++i) {
        step_room(visit, pack, inventory, {});
    }
}

void take(Visit &visit, const assets::AssetPack &pack, Inventory &inventory) {
    visit.command = static_cast<int>(Command::Take);
    press(visit, pack, inventory, Button::A);
}

} // namespace

TEST_CASE("the menu's cursor goes round, and GO can be given up with Start") {
    const assets::AssetPack pack = rooms_pack({});
    Inventory inventory;
    Visit visit;
    look_at(visit, pack, inventory, 3);
    press(visit, pack, inventory, Button::Up);
    CHECK(visit.command == static_cast<int>(Command::Tools));
    press(visit, pack, inventory, Button::Down);
    CHECK(visit.command == static_cast<int>(Command::Go));
    press(visit, pack, inventory, Button::A);
    CHECK(visit.choosing_way);
    press(visit, pack, inventory, Button::Start);
    CHECK_FALSE(visit.choosing_way);
}

TEST_CASE("a message is typed a character every six frames, and the menu waits for it") {
    const assets::AssetPack pack = rooms_pack({.greeting = 5});
    Inventory inventory;
    Visit visit;
    look_at(visit, pack, inventory, 3);
    InputFrame down;
    down.press(Button::Down);
    for (int i = 0; i < 5; ++i) {
        step_room(visit, pack, inventory, down);
    }
    CHECK(visit.text(pack).empty());
    step_room(visit, pack, inventory, down);
    CHECK(visit.text(pack).size() == 1);
    CHECK(visit.command == 0);
    // Two characters and the end of the message.
    for (int i = 0; i < 12; ++i) {
        step_room(visit, pack, inventory, {});
    }
    CHECK_FALSE(visit.typing(pack));
    CHECK(visit.text(pack).size() == 2);
}

TEST_CASE("a box of bombs is taken once, and chooses itself") {
    const assets::AssetPack pack = rooms_pack({.has_item = true, .item = 0xC5});
    Inventory inventory;
    Visit visit;
    look_at(visit, pack, inventory, 3);
    take(visit, pack, inventory);
    CHECK(inventory.bomb_boxes == 0x02);
    CHECK(inventory.ammo_1 == 5);
    CHECK(inventory.max_ammo_1 == 5);
    CHECK(inventory.sub_weapon == 1);
    CHECK_FALSE(can_take(pack.interiors.views[0], inventory));
    take(visit, pack, inventory);
    CHECK(visit.message == kNothingHere);
    CHECK(inventory.max_ammo_1 == 5);
}

TEST_CASE("a key holder holds two more keys, up to eight") {
    const assets::AssetPack pack = rooms_pack({.has_item = true, .item = 0xC0});
    Inventory inventory;
    inventory.max_keys = 8;
    inventory.keys = 3;
    Visit visit;
    look_at(visit, pack, inventory, 3);
    take(visit, pack, inventory);
    CHECK(inventory.max_keys == 8);
    CHECK(inventory.keys == 3);
    CHECK(inventory.key_holders == 0x01);
}

TEST_CASE("tools and equipment go to their own places") {
    Inventory inventory;
    Visit visit;
    const assets::AssetPack ladder = rooms_pack({.has_item = true, .item = 5});
    look_at(visit, ladder, inventory, 3);
    take(visit, ladder, inventory);
    CHECK(inventory.tools == 0x20);
    const assets::AssetPack glasses = rooms_pack({.has_item = true, .item = 9});
    look_at(visit, glasses, inventory, 3);
    take(visit, glasses, inventory);
    CHECK(inventory.equipment == 0x02);
}

TEST_CASE("whoever gave something has something else to say afterwards") {
    const assets::AssetPack pack =
        rooms_pack({.has_item = true, .item = 8, .greeting = 0x22, .farewell = 0x55});
    Inventory inventory;
    Visit visit;
    look_at(visit, pack, inventory, 3);
    CHECK(visit.message == 0x22);
    press(visit, pack, inventory, Button::Start);
    for (int i = 0; i < 100 && visit.typing(pack); ++i) {
        step_room(visit, pack, inventory, {});
    }
    take(visit, pack, inventory);
    look_at(visit, pack, inventory, 3);
    CHECK(visit.message == 0x55);
}
