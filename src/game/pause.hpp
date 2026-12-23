#pragma once

#include "core/input_frame.hpp"
#include "game/inventory.hpp"
#include "game/sounds.hpp"

#include <cstdint>

// The pause menu: the map, what has been taken, and the choice of weapon, sub-weapon and shoes.
namespace gd::game {

// What can be chosen: three weapons, two sub-weapons and three pairs of shoes.
inline constexpr int kChoices = 8;

struct Pause {
    int row = 0;            // 0 the weapons, 1 the sub-weapons, 2 the shoes.
    int choice = 0;         // Where the pointer is: 0-2, 3-4 or 5-7.
    bool other_map = false; // Showing the side of the world the player is not on.
    Sounds sounds{};
    int frame = 0;        // Since the screen began to be drawn, up to when it is whole.
    int closing = -1;     // Frames since Start closed the menu.
    bool redrawn = false; // Drawn again over itself, to show the other map.
};

// The original draws the menu, and the game again on leaving, with the screen dark.
enum class PauseView : std::uint8_t { World, Dark, Menu };
[[nodiscard]] PauseView pause_view(const Pause &pause);

[[nodiscard]] bool owns(const Inventory &inventory, int choice);

// Opens the menu, with the pointer on the weapon in use.
[[nodiscard]] Pause open_pause(const Inventory &inventory);

// Advances one frame with the buttons newly pressed; false once the menu is closed.
[[nodiscard]] bool step_pause(Pause &pause, Inventory &inventory, InputFrame pressed);

} // namespace gd::game
