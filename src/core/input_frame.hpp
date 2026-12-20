#pragma once

#include <cstdint>

namespace gd {

enum class Button : std::uint8_t { Up, Down, Left, Right, A, B, Select, Start };

inline constexpr int kButtonCount = 8;

// Buttons held during one simulation step. This is all the game logic sees of the input devices,
// which keeps it deterministic and replayable.
class InputFrame {
public:
    constexpr void press(Button button) { bits_ = static_cast<std::uint8_t>(bits_ | mask(button)); }
    [[nodiscard]] constexpr bool held(Button button) const { return (bits_ & mask(button)) != 0; }

    constexpr InputFrame &operator|=(InputFrame other) {
        bits_ = static_cast<std::uint8_t>(bits_ | other.bits_);
        return *this;
    }

    friend constexpr bool operator==(InputFrame, InputFrame) = default;

private:
    static constexpr std::uint8_t mask(Button button) {
        return static_cast<std::uint8_t>(1U << static_cast<unsigned>(button));
    }

    std::uint8_t bits_ = 0;
};

} // namespace gd
