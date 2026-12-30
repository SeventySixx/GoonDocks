#include "config/settings.hpp"

#include <charconv>
#include <optional>

namespace gd {
namespace {

constexpr std::array<std::string_view, kButtonCount> kNames{"up", "down", "left",   "right",
                                                            "a",  "b",    "select", "start"};
constexpr std::array<std::string_view, kShortcuts> kShortcutNames{"save", "load", "rewind"};
constexpr int kKeyLimit = 512;

std::optional<int> number(std::string_view text, int lowest, int highest) {
    int value = 0;
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
    if (error != std::errc{} || end != text.data() + text.size() || value < lowest ||
        value > highest) {
        return std::nullopt;
    }
    return value;
}

void set(Settings &settings, std::string_view name, std::string_view value) {
    if (name == "scale") {
        settings.window_scale =
            number(value, kSmallestScale, kLargestScale).value_or(settings.window_scale);
    } else if (name == "fullscreen") {
        settings.fullscreen = number(value, 0, 1).value_or(settings.fullscreen) != 0;
    } else if (name == "ntsc_aspect") {
        if (const auto on = number(value, 0, 1)) {
            settings.pixel_aspect = *on != 0 ? PixelAspect::Ntsc : PixelAspect::Square;
        }
    } else if (name == "widescreen") {
        settings.widescreen = number(value, 0, 1).value_or(settings.widescreen) != 0;
    } else if (name == "palette") {
        settings.colors = color_set(value);
    } else if (name == "volume") {
        settings.volume = number(value, 0, 100).value_or(settings.volume);
    } else if (name == "save_slot") {
        settings.save_slot = number(value, kAutoSlot, kSaveSlots).value_or(settings.save_slot);
    } else if (name == "see_through") {
        settings.see_through = value == "1";
    } else if (name == "filters") {
        settings.filters = retrofx::Chain::parse(value);
    } else if (name == "autosave") {
        settings.autosave = number(value, 0, 1).value_or(settings.autosave) != 0;
    } else if (name == "rumble") {
        settings.rumble = number(value, 0, 1).value_or(settings.rumble) != 0;
    } else if (name == "muted") {
        settings.muted = number(value, 0, 1).value_or(settings.muted) != 0;
    } else {
        for (std::size_t i = 0; i < kNames.size(); ++i) {
            if (name == "key_" + std::string(kNames[i])) {
                settings.keys[i] = number(value, 1, kKeyLimit - 1).value_or(settings.keys[i]);
            } else if (name == "pad_" + std::string(kNames[i])) {
                settings.pad[i] = number(value, 0, kPadCodes - 1).value_or(settings.pad[i]);
            }
        }
        for (std::size_t i = 0; i < kShortcutNames.size(); ++i) {
            if (name == "key_" + std::string(kShortcutNames[i])) {
                settings.shortcut_keys[i] =
                    number(value, 1, kKeyLimit - 1).value_or(settings.shortcut_keys[i]);
            } else if (name == "pad_" + std::string(kShortcutNames[i])) {
                settings.shortcut_pad[i] =
                    number(value, kNoButton, kPadCodes - 1).value_or(settings.shortcut_pad[i]);
            }
        }
    }
}

} // namespace

Settings parse_settings(std::string_view text) {
    Settings settings;
    while (!text.empty()) {
        const std::size_t end = text.find('\n');
        std::string_view line = text.substr(0, end);
        text.remove_prefix(end == std::string_view::npos ? text.size() : end + 1);
        if (line.ends_with('\r')) {
            line.remove_suffix(1);
        }
        const std::size_t equals = line.find('=');
        if (equals != std::string_view::npos) {
            set(settings, line.substr(0, equals), line.substr(equals + 1));
        }
    }
    return settings;
}

std::string write_settings(const Settings &settings) {
    std::string text;
    const auto line = [&text](std::string_view name, int value) {
        text += std::string(name) + '=' + std::to_string(value) + '\n';
    };
    line("scale", settings.window_scale);
    line("fullscreen", settings.fullscreen ? 1 : 0);
    line("ntsc_aspect", settings.pixel_aspect == PixelAspect::Ntsc ? 1 : 0);
    line("widescreen", settings.widescreen ? 1 : 0);
    text += "palette=" + std::string(name_of(settings.colors)) + '\n';
    line("volume", settings.volume);
    line("muted", settings.muted ? 1 : 0);
    line("autosave", settings.autosave ? 1 : 0);
    line("rumble", settings.rumble ? 1 : 0);
    line("see_through", settings.see_through ? 1 : 0);
    line("save_slot", settings.save_slot);
    text += "filters=" + settings.filters.write() + '\n';
    for (std::size_t i = 0; i < kNames.size(); ++i) {
        line("key_" + std::string(kNames[i]), settings.keys[i]);
        line("pad_" + std::string(kNames[i]), settings.pad[i]);
    }
    for (std::size_t i = 0; i < kShortcutNames.size(); ++i) {
        line("key_" + std::string(kShortcutNames[i]), settings.shortcut_keys[i]);
        line("pad_" + std::string(kShortcutNames[i]), settings.shortcut_pad[i]);
    }
    return text;
}

} // namespace gd
