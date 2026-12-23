// Synthetic marks only: no ROM content may appear in the tests.
#include "game/password.hpp"

#include <doctest/doctest.h>

using namespace gd;
using namespace gd::game;

namespace {

assets::PasswordMarks synthetic_marks() {
    assets::PasswordMarks marks{};
    for (std::size_t row = 0; row < marks.size(); ++row) {
        for (std::size_t i = 0; i < marks[row].size(); ++i) {
            marks[row][i] = static_cast<std::uint8_t>((row + i) % 3 == 0);
        }
    }
    return marks;
}

InputFrame holding(Button button) {
    InputFrame frame;
    frame.press(button);
    return frame;
}

} // namespace

TEST_CASE("a password brings back what was taken and done, whatever the seed") {
    const assets::PasswordMarks marks = synthetic_marks();
    Inventory had;
    had.equipment = 0x1B;
    had.tools = 0xA5;
    had.has_boomerang = true;
    had.rescued = 0x2D;
    had.locator = 0x13;
    had.max_keys = 6;
    had.max_ammo_1 = 15;
    had.max_ammo_2 = 5;
    had.fire_boxes = 0x0B;
    had.key_holders = 0x0E;
    had.bomb_boxes = 0x07;
    had.lives = 1;
    had.keys = 4;
    for (int seed = 0; seed < 32; ++seed) {
        const Password password =
            encode_password(had, marks, static_cast<std::uint8_t>(seed));
        for (const std::uint8_t symbol : password) {
            CHECK(symbol < kPasswordSymbols);
        }
        const auto got = decode_password(password, marks);
        REQUIRE(got);
        CHECK(got->equipment == had.equipment);
        CHECK(got->tools == had.tools);
        CHECK(got->has_boomerang);
        CHECK_FALSE(got->has_slingshot); // Going on takes it away.
        CHECK(got->rescued == had.rescued);
        CHECK(got->locator == had.locator);
        CHECK(got->max_keys == had.max_keys);
        CHECK(got->max_ammo_1 == had.max_ammo_1);
        CHECK(got->max_ammo_2 == had.max_ammo_2);
        CHECK(got->fire_boxes == had.fire_boxes);
        CHECK(got->key_holders == had.key_holders);
        CHECK(got->bomb_boxes == had.bomb_boxes);
        CHECK(got->sub_weapon == 1);
        CHECK(got->lives == kStartLives);
        CHECK(got->keys == 0);
        CHECK(got->energy_levels == kStartEnergyLevels + 4);
        CHECK(got->energy == 4 * kEnergyPerLevel);
    }
}

TEST_CASE("a mistyped password is refused") {
    const assets::PasswordMarks marks = synthetic_marks();
    Password password = encode_password({}, marks, 5);
    REQUIRE(decode_password(password, marks));
    password[2] = static_cast<std::uint8_t>((password[2] + 1) % kPasswordSymbols);
    CHECK_FALSE(decode_password(password, marks));
}

TEST_CASE("symbols are changed with left and right, and END asks for the password to be read") {
    PasswordEntry entry;
    // Held for sixteen frames: two steps down, from the first symbol to the last.
    for (int i = 0; i < 16; ++i) {
        CHECK_FALSE(step_password_entry(entry, holding(Button::Left), {}));
    }
    CHECK(entry.symbols[0] == kPasswordSymbols - 2);
    for (int i = 0; i < 20; ++i) {
        CHECK_FALSE(step_password_entry(entry, {}, holding(Button::A)));
    }
    CHECK(entry.cursor == static_cast<int>(kPasswordLength));
    CHECK(step_password_entry(entry, {}, holding(Button::Start)));
    CHECK_FALSE(step_password_entry(entry, {}, holding(Button::B)));
    CHECK(entry.cursor == static_cast<int>(kPasswordLength) - 1);
}
