#include "game/pause.hpp"

#include <algorithm>
#include <array>
#include <utility>

namespace gd::game {
namespace {

constexpr int kRows = 3;
// Frames, measured on the original: what was there stays for two, then it is dark until the menu
// is whole; leaving, the menu stays a little and the game is back after a longer dark.
constexpr int kShown = 2;
constexpr int kDrawn = 16;
constexpr int kLeaving = 3;
constexpr int kLeft = 24;
constexpr std::array<int, kRows> kFirst{0, 3, 5};
constexpr std::array<int, kRows> kCount{3, 2, 3};

// Whatever the pointer is on is taken into use.
void select(Pause &pause, Inventory &inventory) {
    const int choice = pause.choice;
    if (pause.row == 0) {
        inventory.weapon = choice;
    } else if (pause.row == 1) {
        inventory.sub_weapon = choice - kFirst[1] + 1;
    } else {
        inventory.shoes = choice - kFirst[2];
    }
}

[[nodiscard]] bool has_any(const Inventory &inventory, int row) {
    for (int i = 0; i < kCount[static_cast<std::size_t>(row)]; ++i) {
        if (owns(inventory, kFirst[static_cast<std::size_t>(row)] + i)) {
            return true;
        }
    }
    return false;
}

// The next row in a direction that has something, starting from what is in use there.
void change_row(Pause &pause, Inventory &inventory, int direction) {
    do {
        pause.row = (pause.row + direction + kRows) % kRows;
    } while (!has_any(inventory, pause.row));
    if (pause.row == 0) {
        pause.choice = inventory.weapon;
    } else if (pause.row == 1) {
        pause.choice = std::max(kFirst[1], kFirst[1] + inventory.sub_weapon - 1);
    } else {
        pause.choice = kFirst[2] + inventory.shoes;
    }
    select(pause, inventory);
}

// The next thing owned along the row.
void move(Pause &pause, Inventory &inventory, int direction) {
    const int first = kFirst[static_cast<std::size_t>(pause.row)];
    const int count = kCount[static_cast<std::size_t>(pause.row)];
    for (int i = 0; i < count; ++i) {
        pause.choice = first + (pause.choice - first + direction + count) % count;
        if (owns(inventory, pause.choice)) {
            select(pause, inventory);
            return;
        }
    }
}

} // namespace

bool owns(const Inventory &inventory, int choice) {
    constexpr int kFastShoes = 2; // Bits of the equipment.
    constexpr int kJumpShoes = 3;
    switch (choice) {
    case 0:
    case 5:
        return true; // The yo-yo and the first shoes.
    case 1:
        return inventory.has_slingshot;
    case 2:
        return inventory.has_boomerang;
    case 3:
        return inventory.max_ammo_1 > 0;
    case 4:
        return inventory.max_ammo_2 > 0;
    case 6:
        return (inventory.equipment >> kFastShoes & 1) != 0;
    case 7:
        return (inventory.equipment >> kJumpShoes & 1) != 0;
    default:
        return false;
    }
}

Pause open_pause(const Inventory &inventory) {
    return {.row = 0, .choice = inventory.weapon, .other_map = false, .sounds = {}};
}

PauseView pause_view(const Pause &pause) {
    if (pause.closing >= 0) {
        return pause.closing < kLeaving ? PauseView::Menu : PauseView::Dark;
    }
    if (pause.frame >= kDrawn) {
        return PauseView::Menu;
    }
    return pause.frame < kShown && !pause.redrawn ? PauseView::World : PauseView::Dark;
}

bool step_pause(Pause &pause, Inventory &inventory, InputFrame pressed) {
    if (pause.closing >= 0) {
        return ++pause.closing < kLeft;
    }
    // Nothing is heard of the buttons until the menu is there.
    if (pause.frame < kDrawn) {
        ++pause.frame;
        return true;
    }
    // In the diving suit nothing can be chosen.
    const bool can_choose = inventory.weapon != kDivingWeapon;
    if (can_choose && pressed.held(Button::Up)) {
        change_row(pause, inventory, -1);
        pause.sounds.play(Sound::Cursor);
    }
    if (can_choose && pressed.held(Button::Down)) {
        change_row(pause, inventory, 1);
        pause.sounds.play(Sound::Cursor);
    }
    if (can_choose && pressed.held(Button::Right)) {
        move(pause, inventory, 1);
        pause.sounds.play(Sound::Cursor);
    } else if (can_choose && pressed.held(Button::Left)) {
        move(pause, inventory, -1);
        pause.sounds.play(Sound::Cursor);
    } else if (pressed.held(Button::B)) {
        // The whole screen is drawn again, the pointer on the weapon.
        const bool other = !pause.other_map;
        Sounds sounds = std::move(pause.sounds);
        pause = open_pause(inventory);
        pause.other_map = other;
        pause.sounds = std::move(sounds);
        pause.redrawn = true;
        pause.sounds.play(Sound::MenuMove);
    } else if (pressed.held(Button::Start)) {
        pause.closing = 0;
    }
    return true;
}

} // namespace gd::game
