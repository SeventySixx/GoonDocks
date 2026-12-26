#pragma once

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

// What the player may change in the menu and finds again next time.
struct Settings {
    int window_scale = 3;
    bool fullscreen = false;
    PixelAspect pixel_aspect = PixelAspect::Square;
    int volume = 100; // Percent.
    bool muted = false;
    retrofx::Chain filters;
    bool see_through = false; // The menu lets the game show, on the tab of the filters.
    // Indexed by Button, in SDL's numbers for keys (scancodes) and for gamepad buttons.
    std::array<int, kButtonCount> keys{82, 81, 80, 79, 27, 29, 229, 40};
    std::array<int, kButtonCount> pad{11, 12, 13, 14, 0, 2, 4, 6};
    int save_slot = 1; // The one in use, 1 to kSaveSlots, or kAutoSlot to load from.

    // The slot after the one in use, or before it: round the autosave and the others.
    void turn_slot(int by) { save_slot = (save_slot + by + kSaveSlots + 1) % (kSaveSlots + 1); }

    bool autosave = true; // The game saves by itself on coming into an area.
    bool rumble = true; // A gamepad vibrates when the player is hit.

    friend bool operator==(const Settings &, const Settings &) = default;
};

// One "name=value" a line. What is missing, unknown or out of range keeps its default.
[[nodiscard]] Settings parse_settings(std::string_view text);
[[nodiscard]] std::string write_settings(const Settings &settings);

} // namespace gd
