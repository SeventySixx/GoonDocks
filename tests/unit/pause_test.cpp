#include "game/pause.hpp"

#include <doctest/doctest.h>

using namespace gd;
using namespace gd::game;

namespace {

// Lets the menu be drawn, then presses.
bool press(Pause &pause, Inventory &inventory, Button button) {
    while (pause_view(pause) != PauseView::Menu) {
        (void)step_pause(pause, inventory, {});
    }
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
    CHECK(press(pause, inventory, Button::Start));
    CHECK(pause_view(pause) == PauseView::Menu);
    int frames = 1;
    while (step_pause(pause, inventory, {})) {
        ++frames;
    }
    CHECK(frames == 24);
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
