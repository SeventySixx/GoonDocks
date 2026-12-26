#pragma once

#include "config/settings.hpp"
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
    std::array<bool, kPadCodes> buttons{}; // SDL's, then the triggers.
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

// The code of a trigger's axis, and nothing for another axis.
[[nodiscard]] int trigger_code(int axis);
// Whether a trigger pulled this far counts as a button held.
[[nodiscard]] bool trigger_held(Sint16 value);

// One pad can reach the program twice, as itself and as the virtual one a remapper makes of it:
// each press then comes from two gamepads at almost the same time. Holding is not affected (the
// pads are added up), but a press counted as an event would act twice.
class PressEcho {
public:
    // True if this press of a button repeats the one just taken from another gamepad.
    [[nodiscard]] bool repeats(SDL_JoystickID which, int button, Uint64 nanoseconds);

private:
    static constexpr Uint64 kWindow = 60'000'000;
    struct Press {
        SDL_JoystickID which = 0;
        Uint64 at = 0;
    };
    std::array<Press, kPadCodes> taken_{};
};

} // namespace gd
