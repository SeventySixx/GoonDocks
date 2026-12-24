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

    // The buttons held here but not in `other`: with the previous frame, the newly pressed ones.
    [[nodiscard]] constexpr InputFrame without(InputFrame other) const {
        InputFrame result;
        result.bits_ = static_cast<std::uint8_t>(bits_ & ~other.bits_);
        return result;
    }

    constexpr InputFrame &operator|=(InputFrame other) {
        bits_ = static_cast<std::uint8_t>(bits_ | other.bits_);
        return *this;
    }

    // As a number, for what keeps a game.
    [[nodiscard]] constexpr std::uint8_t bits() const { return bits_; }
    [[nodiscard]] static constexpr InputFrame from_bits(std::uint8_t bits) {
        InputFrame result;
        result.bits_ = bits;
        return result;
    }

    friend constexpr bool operator==(InputFrame, InputFrame) = default;

private:
    static constexpr std::uint8_t mask(Button button) {
        return static_cast<std::uint8_t>(1U << static_cast<unsigned>(button));
    }

    std::uint8_t bits_ = 0;
};

} // namespace gd
