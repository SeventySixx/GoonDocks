#pragma once

#include "core/input_frame.hpp"
#include "core/viewport.hpp"

#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace gd {

// A button held for one simulation step of a frame-limited run (--press NAME@STEP), which reads
// no input devices.
struct ScriptedPress {
    Button button = Button::Start;
    int step = 0; // Counted from 0.

    friend bool operator==(const ScriptedPress &, const ScriptedPress &) = default;
};

struct LaunchOptions {
    int window_scale = 3;
    PixelAspect pixel_aspect = PixelAspect::Square;
    bool scale_given = false;  // --scale or --ntsc-aspect given: they beat the saved settings.
    bool aspect_given = false;
    bool widescreen = false; // --widescreen: on, whatever was saved.
    std::string filters;          // A chain of screen filters, over the saved one.
    std::string palette;          // The name of a palette, over the saved one.
    std::optional<int> menu_tab; // Open the menu on this tab at the start, for tests.
    std::optional<int> frame_limit; // Run exactly this many simulation steps, then exit.
    std::string screenshot_path;    // BMP of the last logical frame; needs frame_limit.
    std::string assets_directory;   // Empty: look in the standard places.
    int layer = 0;                  // Room shown first: where the original's new game starts.
    int area = 2;
    int screen = 0;
    std::vector<ScriptedPress> presses;
    bool direct = false;    // --area or --screen given: play at once, without the title.
    bool view_only = false; // Browse the rooms instead of playing.
};

struct ParseResult {
    std::optional<LaunchOptions> options; // Empty when parsing failed.
    std::string error;
};

// Arguments exclude the program name.
[[nodiscard]] ParseResult parse_command_line(std::span<const std::string_view> arguments);

} // namespace gd
