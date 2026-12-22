#include "game/pause.hpp"

#include <doctest/doctest.h>

using namespace gd;
using namespace gd::game;

namespace {

bool press(Pause &pause, Inventory &inventory, Button button) {
    InputFrame input;
    input.press(button);
    return step_pause(pause, inventory, input);
}

} // namespace

TEST_CASE("the pause menu goes over what is owned and takes it into use") {
    Inventory inventory;
    inventory.has_boomerang = true;
    Pause pause = open_pause(inventory);
    CHECK(pause.choice == 0);
    press(pause, inventory, Button::Right);
    CHECK(pause.choice == 2);
    CHECK(inventory.weapon == 2);
    press(pause, inventory, Button::Right);
    CHECK(inventory.weapon == 0);
    // With no sub-weapon the row of shoes comes next, past theirs.
    press(pause, inventory, Button::Down);
    CHECK(pause.row == 2);
    CHECK(pause.choice == 5);
    CHECK(press(pause, inventory, Button::B));
    CHECK(pause.other_map);
    CHECK(pause.row == 0);
    CHECK_FALSE(press(pause, inventory, Button::Start));
}

TEST_CASE("coming to the sub-weapons chooses one") {
    Inventory inventory;
    inventory.max_ammo_2 = 5;
    inventory.sub_weapon = 2;
    Pause pause = open_pause(inventory);
    press(pause, inventory, Button::Down);
    CHECK(pause.choice == 4);
    CHECK(inventory.sub_weapon == 2);
}
