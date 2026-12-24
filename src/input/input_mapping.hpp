#pragma once

#include "core/input_frame.hpp"

#include <SDL3/SDL.h>

#include <array>
#include <span>

namespace gd {

// Which key (scancode) and which gamepad button each NES button is, indexed by Button.
struct Bindings {
    std::array<int, kButtonCount> keys{SDL_SCANCODE_UP,   SDL_SCANCODE_DOWN,
                                       SDL_SCANCODE_LEFT, SDL_SCANCODE_RIGHT,
                                       SDL_SCANCODE_X,    SDL_SCANCODE_Z,
                                       SDL_SCANCODE_RSHIFT, SDL_SCANCODE_RETURN};
    std::array<int, kButtonCount> pad{SDL_GAMEPAD_BUTTON_DPAD_UP,   SDL_GAMEPAD_BUTTON_DPAD_DOWN,
                                      SDL_GAMEPAD_BUTTON_DPAD_LEFT, SDL_GAMEPAD_BUTTON_DPAD_RIGHT,
                                      SDL_GAMEPAD_BUTTON_SOUTH,     SDL_GAMEPAD_BUTTON_WEST,
                                      SDL_GAMEPAD_BUTTON_BACK,      SDL_GAMEPAD_BUTTON_START};
};

struct GamepadState {
    std::array<bool, SDL_GAMEPAD_BUTTON_COUNT> buttons{};
    Sint16 stick_x = 0;
    Sint16 stick_y = 0;
};

// By default: arrows, X = A, Z = B, Enter = Start, Right Shift = Select.
// The span is indexed by SDL_Scancode, as returned by SDL_GetKeyboardState.
[[nodiscard]] InputFrame map_keyboard(std::span<const bool> keys,
                                      const Bindings &bindings = {});

// By default: d-pad, South = A, West = B, Back = Select, Start = Start. The left stick always
// moves.
[[nodiscard]] InputFrame map_gamepad(const GamepadState &state, const Bindings &bindings = {});

[[nodiscard]] GamepadState read_gamepad(SDL_Gamepad *gamepad);

} // namespace gd
