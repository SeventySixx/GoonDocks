#pragma once

#include "core/colors.hpp"
#include "core/input_frame.hpp"
#include "core/viewport.hpp"
#include "retrofx/chain.hpp"

#include <array>
#include <string>
#include <string_view>

namespace gd {

inline constexpr int kSmallestScale = 2;
inline constexpr int kLargestScale = 6;
inline constexpr int kVolumeStep = 10;
inline constexpr int kSaveSlots = 4; // Of quick saves.
inline constexpr int kAutoSlot = 0;  // The one the game writes, on coming into an area.

// What has a key and a gamepad button besides the game's own buttons.
enum class Shortcut { Save, Load, Rewind };
inline constexpr int kShortcuts = 3;

// Gamepad codes past SDL's buttons, for the triggers, which it counts as axes; and how many codes
// there are.
inline constexpr int kPadLeftTrigger = 30;
inline constexpr int kPadRightTrigger = 31;
inline constexpr int kPadCodes = 32;
inline constexpr int kNoButton = -1;

// What the player may change in the menu and finds again next time.
struct Settings {
    int window_scale = 3;
    bool fullscreen = false;
    PixelAspect pixel_aspect = PixelAspect::Square;
    bool widescreen = false; // The playfield takes the width of the window.
    ColorSet colors = ColorSet::Standard;
    int volume = 100; // Percent.
    bool muted = false;
    retrofx::Chain filters;
    bool see_through = false; // The menu lets the game show, on the tab of the filters.
    // Indexed by Button, in SDL's numbers for keys (scancodes) and for gamepad buttons.
    std::array<int, kButtonCount> keys{82, 81, 80, 79, 27, 29, 229, 40};
    std::array<int, kButtonCount> pad{11, 12, 13, 14, 0, 2, 4, 6};
    // Indexed by Shortcut: F5, F9 and Backspace; on a gamepad the left trigger rewinds, and with
    // no button of their own saving and loading are the left stick held and a shoulder button.
    std::array<int, kShortcuts> shortcut_keys{62, 66, 42};
    std::array<int, kShortcuts> shortcut_pad{kNoButton, kNoButton, kPadLeftTrigger};
    int save_slot = 1; // The one in use, 1 to kSaveSlots, or kAutoSlot to load from.

    // The slot after the one in use, or before it: round the autosave and the others.
    void turn_slot(int by) { save_slot = (save_slot + by + kSaveSlots + 1) % (kSaveSlots + 1); }

    bool autosave = true; // The game saves by itself on coming into an area.
    bool rumble = true; // A gamepad vibrates when the player is hit.

    // The key or gamepad code of a binding: the game's buttons first, then the shortcuts.
    [[nodiscard]] int &binding(int which, bool gamepad) {
        const auto at = static_cast<std::size_t>(which);
        if (which < kButtonCount) {
            return gamepad ? pad[at] : keys[at];
        }
        return gamepad ? shortcut_pad[at - kButtonCount] : shortcut_keys[at - kButtonCount];
    }

    friend bool operator==(const Settings &, const Settings &) = default;
};

// One "name=value" a line. What is missing, unknown or out of range keeps its default.
[[nodiscard]] Settings parse_settings(std::string_view text);
[[nodiscard]] std::string write_settings(const Settings &settings);

} // namespace gd
