#include "input/input_mapping.hpp"

namespace gd {
namespace {

// Half of the axis range: avoids drift and accidental diagonals on worn sticks.
constexpr int kStickThreshold = 16384;

} // namespace

static_assert(SDL_GAMEPAD_BUTTON_COUNT <= kPadLeftTrigger);

int trigger_code(int axis) {
    return axis == SDL_GAMEPAD_AXIS_LEFT_TRIGGER    ? kPadLeftTrigger
           : axis == SDL_GAMEPAD_AXIS_RIGHT_TRIGGER ? kPadRightTrigger
                                                    : kNoButton;
}

bool trigger_held(Sint16 value) {
    return value > kStickThreshold;
}

InputFrame map_keyboard(std::span<const bool> keys, const Bindings &bindings) {
    InputFrame frame;
    for (int i = 0; i < kButtonCount; ++i) {
        const auto index = static_cast<std::size_t>(bindings.keys[static_cast<std::size_t>(i)]);
        if (index < keys.size() && keys[index]) {
            frame.press(static_cast<Button>(i));
        }
    }
    return frame;
}

InputFrame map_gamepad(const GamepadState &state, const Bindings &bindings) {
    InputFrame frame;
    const auto press_if = [&frame](bool active, Button button) {
        if (active) {
            frame.press(button);
        }
    };
    press_if(state.stick_y < -kStickThreshold, Button::Up);
    press_if(state.stick_y > kStickThreshold, Button::Down);
    press_if(state.stick_x < -kStickThreshold, Button::Left);
    press_if(state.stick_x > kStickThreshold, Button::Right);
    for (int i = 0; i < kButtonCount; ++i) {
        const auto index = static_cast<std::size_t>(bindings.pad[static_cast<std::size_t>(i)]);
        press_if(index < state.buttons.size() && state.buttons[index], static_cast<Button>(i));
    }
    return frame;
}

GamepadState read_gamepad(SDL_Gamepad *gamepad) {
    GamepadState state;
    for (std::size_t i = 0; i < SDL_GAMEPAD_BUTTON_COUNT; ++i) {
        state.buttons[i] = SDL_GetGamepadButton(gamepad, static_cast<SDL_GamepadButton>(i));
    }
    for (const auto axis : {SDL_GAMEPAD_AXIS_LEFT_TRIGGER, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER}) {
        state.buttons[static_cast<std::size_t>(trigger_code(axis))] =
            trigger_held(SDL_GetGamepadAxis(gamepad, axis));
    }
    state.stick_x = SDL_GetGamepadAxis(gamepad, SDL_GAMEPAD_AXIS_LEFTX);
    state.stick_y = SDL_GetGamepadAxis(gamepad, SDL_GAMEPAD_AXIS_LEFTY);
    return state;
}

bool PressEcho::repeats(SDL_JoystickID which, int button, Uint64 nanoseconds) {
    if (button < 0 || button >= kPadCodes) {
        return false;
    }
    Press &last = taken_[static_cast<std::size_t>(button)];
    if (last.which != 0 && last.which != which && nanoseconds - last.at < kWindow) {
        return true;
    }
    last = {which, nanoseconds};
    return false;
}

} // namespace gd
