#include "input/input_mapping.hpp"

#include <array>
#include <utility>

namespace gd {
namespace {

// Half of the axis range: avoids drift and accidental diagonals on worn sticks.
constexpr int kStickThreshold = 16384;

constexpr std::array<std::pair<SDL_Scancode, Button>, kButtonCount> kKeyBindings{{
    {SDL_SCANCODE_UP, Button::Up},
    {SDL_SCANCODE_DOWN, Button::Down},
    {SDL_SCANCODE_LEFT, Button::Left},
    {SDL_SCANCODE_RIGHT, Button::Right},
    {SDL_SCANCODE_X, Button::A},
    {SDL_SCANCODE_Z, Button::B},
    {SDL_SCANCODE_RSHIFT, Button::Select},
    {SDL_SCANCODE_RETURN, Button::Start},
}};

} // namespace

InputFrame map_keyboard(std::span<const bool> keys) {
    InputFrame frame;
    for (const auto &[scancode, button] : kKeyBindings) {
        const auto index = static_cast<std::size_t>(scancode);
        if (index < keys.size() && keys[index]) {
            frame.press(button);
        }
    }
    return frame;
}

InputFrame map_gamepad(const GamepadState &state) {
    InputFrame frame;
    const auto press_if = [&frame](bool active, Button button) {
        if (active) {
            frame.press(button);
        }
    };
    press_if(state.up || state.stick_y < -kStickThreshold, Button::Up);
    press_if(state.down || state.stick_y > kStickThreshold, Button::Down);
    press_if(state.left || state.stick_x < -kStickThreshold, Button::Left);
    press_if(state.right || state.stick_x > kStickThreshold, Button::Right);
    press_if(state.south, Button::A);
    press_if(state.west, Button::B);
    press_if(state.back, Button::Select);
    press_if(state.start, Button::Start);
    return frame;
}

GamepadState read_gamepad(SDL_Gamepad *gamepad) {
    const auto button = [gamepad](SDL_GamepadButton id) {
        return SDL_GetGamepadButton(gamepad, id);
    };
    GamepadState state;
    state.up = button(SDL_GAMEPAD_BUTTON_DPAD_UP);
    state.down = button(SDL_GAMEPAD_BUTTON_DPAD_DOWN);
    state.left = button(SDL_GAMEPAD_BUTTON_DPAD_LEFT);
    state.right = button(SDL_GAMEPAD_BUTTON_DPAD_RIGHT);
    state.south = button(SDL_GAMEPAD_BUTTON_SOUTH);
    state.west = button(SDL_GAMEPAD_BUTTON_WEST);
    state.back = button(SDL_GAMEPAD_BUTTON_BACK);
    state.start = button(SDL_GAMEPAD_BUTTON_START);
    state.stick_x = SDL_GetGamepadAxis(gamepad, SDL_GAMEPAD_AXIS_LEFTX);
    state.stick_y = SDL_GetGamepadAxis(gamepad, SDL_GAMEPAD_AXIS_LEFTY);
    return state;
}

} // namespace gd
