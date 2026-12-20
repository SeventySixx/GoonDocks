#include "config/command_line.hpp"

#include <charconv>

namespace gd {
namespace {

constexpr int kMaxWindowScale = 16;

std::optional<int> parse_number(std::string_view text) {
    int value = 0;
    const char *end = text.data() + text.size();
    const auto [parsed_end, error] = std::from_chars(text.data(), end, value);
    if (error != std::errc{} || parsed_end != end || value < 0) {
        return std::nullopt;
    }
    return value;
}

ParseResult fail(std::string message) {
    return {std::nullopt, std::move(message)};
}

// "LAYER:AREA"
bool parse_area(std::string_view text, LaunchOptions &options) {
    const std::size_t colon = text.find(':');
    if (colon == std::string_view::npos) {
        return false;
    }
    const auto layer = parse_number(text.substr(0, colon));
    const auto area = parse_number(text.substr(colon + 1));
    if (!layer || !area) {
        return false;
    }
    options.layer = *layer;
    options.area = *area;
    return true;
}

} // namespace

ParseResult parse_command_line(std::span<const std::string_view> arguments) {
    LaunchOptions options;
    for (std::size_t i = 0; i < arguments.size(); ++i) {
        const std::string_view name = arguments[i];
        if (name == "--ntsc-aspect") {
            options.pixel_aspect = PixelAspect::Ntsc;
            continue;
        }
        if (name == "--view") {
            options.view_only = true;
            continue;
        }
        if (name != "--scale" && name != "--frames" && name != "--screenshot" &&
            name != "--assets" && name != "--area" && name != "--screen") {
            return fail("unknown option: " + std::string(name));
        }
        if (++i == arguments.size()) {
            return fail("missing value for " + std::string(name));
        }
        const std::string_view value = arguments[i];
        if (name == "--screenshot") {
            options.screenshot_path = value;
            continue;
        }
        const auto invalid = [&] {
            return fail("invalid value for " + std::string(name) + ": " + std::string(value));
        };
        if (name == "--assets") {
            options.assets_directory = value;
            continue;
        }
        if (name == "--area") {
            if (!parse_area(value, options)) {
                return invalid();
            }
            continue;
        }
        const std::optional<int> number = parse_number(value);
        if (!number || (name != "--screen" && *number == 0) ||
            (name == "--scale" && *number > kMaxWindowScale)) {
            return invalid();
        }
        if (name == "--screen") {
            options.screen = *number;
        } else if (name == "--scale") {
            options.window_scale = *number;
        } else {
            options.frame_limit = *number;
        }
    }
    if (!options.screenshot_path.empty() && !options.frame_limit) {
        return fail("--screenshot requires --frames");
    }
    return {options, {}};
}

} // namespace gd
