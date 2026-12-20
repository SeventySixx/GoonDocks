#pragma once

#include "core/input_frame.hpp"

#include <SDL3/SDL.h>

#include <span>

namespace gd {

struct GamepadState {
    bool up = false, down = false, left = false, right = false;
    bool south = false, west = false, back = false, start = false;
    Sint16 stick_x = 0;
    Sint16 stick_y = 0;
};

// Keyboard: arrows, X = A, Z = B, Enter = Start, Right Shift = Select.
// The span is indexed by SDL_Scancode, as returned by SDL_GetKeyboardState.
[[nodiscard]] InputFrame map_keyboard(std::span<const bool> keys);

// Gamepad: d-pad or left stick, South = A, West = B, Back = Select, Start = Start.
[[nodiscard]] InputFrame map_gamepad(const GamepadState &state);

[[nodiscard]] GamepadState read_gamepad(SDL_Gamepad *gamepad);

} // namespace gd
