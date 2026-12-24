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


TEST_CASE("a press that comes from a second pad at once is taken once") {
    gd::PressEcho echo;
    CHECK_FALSE(echo.repeats(3, SDL_GAMEPAD_BUTTON_DPAD_DOWN, 1'000'000'000));
    CHECK(echo.repeats(7, SDL_GAMEPAD_BUTTON_DPAD_DOWN, 1'010'000'000));
    CHECK_FALSE(echo.repeats(7, SDL_GAMEPAD_BUTTON_DPAD_UP, 1'010'000'000)); // Another button.
    CHECK_FALSE(echo.repeats(3, SDL_GAMEPAD_BUTTON_DPAD_DOWN, 1'020'000'000)); // Same pad.
    CHECK_FALSE(echo.repeats(7, SDL_GAMEPAD_BUTTON_DPAD_DOWN, 1'200'000'000)); // Later.
}
