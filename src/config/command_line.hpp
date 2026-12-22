#pragma once

#include "core/viewport.hpp"

#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace gd {

struct LaunchOptions {
    int window_scale = 3;
    PixelAspect pixel_aspect = PixelAspect::Square;
    std::optional<int> frame_limit; // Run exactly this many simulation steps, then exit.
    std::string screenshot_path;    // BMP of the last logical frame; needs frame_limit.
    std::string assets_directory;   // Empty: look in the standard places.
    int layer = 0;                  // Room shown first: where the original's new game starts.
    int area = 2;
    int screen = 0;
    bool view_only = false; // Browse the rooms instead of playing.
};

struct ParseResult {
    std::optional<LaunchOptions> options; // Empty when parsing failed.
    std::string error;
};

// Arguments exclude the program name.
[[nodiscard]] ParseResult parse_command_line(std::span<const std::string_view> arguments);

} // namespace gd
