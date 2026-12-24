#include "input/input_mapping.hpp"

#include <doctest/doctest.h>

#include <array>

TEST_CASE("keyboard maps to NES buttons") {
    std::array<bool, SDL_SCANCODE_COUNT> keys{};
    keys[SDL_SCANCODE_LEFT] = true;
    keys[SDL_SCANCODE_X] = true;
    const gd::InputFrame frame = gd::map_keyboard(keys);
    CHECK(frame.held(gd::Button::Left));
    CHECK(frame.held(gd::Button::A));
    CHECK_FALSE(frame.held(gd::Button::B));
}

TEST_CASE("gamepad stick respects the threshold") {
    gd::GamepadState state;
    state.stick_x = 8000;
    CHECK(gd::map_gamepad(state) == gd::InputFrame{});
    state.stick_x = -30000;
    state.buttons[SDL_GAMEPAD_BUTTON_WEST] = true;
    const gd::InputFrame frame = gd::map_gamepad(state);
    CHECK(frame.held(gd::Button::Left));
    CHECK(frame.held(gd::Button::B));
    CHECK_FALSE(frame.held(gd::Button::Right));
}
