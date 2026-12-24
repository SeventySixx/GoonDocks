#include "app/menu_view.hpp"

#include "ui/art.hpp"

#include <array>
#include <string>

namespace gd {
namespace {

constexpr SDL_FRect kFrame{40, 84, 432, 290};
constexpr float kTabTop = 102;
constexpr float kTabWidth = 74;
constexpr float kRowTop = 148;
constexpr float kRowHeight = 20;
constexpr float kKeyColumn = 262; // Centres of the two columns of Controls.
constexpr float kPadColumn = 384;
constexpr std::array<std::string_view, Menu::kTabs> kTabNames{"General", "Controls", "Video",
                                                              "Sound", "Mods"};
constexpr std::array<std::string_view, kButtonCount> kButtonNames{
    "Up", "Down", "Left", "Right", "A (jump)", "B (yo-yo)", "Select", "Start"};

SDL_FRect tab_area(int index) {
    return {63 + static_cast<float>(index) * (kTabWidth + 4), kTabTop, kTabWidth, 22};
}

SDL_FRect row_area(int row) {
    return {62, kRowTop + static_cast<float>(row) * kRowHeight, 388, kRowHeight - 2};
}

std::string key_name(int scancode) {
    const std::string name = SDL_GetScancodeName(static_cast<SDL_Scancode>(scancode));
    return name.empty() ? "key " + std::to_string(scancode) : name;
}

std::string pad_name(int button) {
    // The four face buttons by where they are: their letters differ from pad to pad.
    switch (button) {
    case SDL_GAMEPAD_BUTTON_SOUTH:
        return "South";
    case SDL_GAMEPAD_BUTTON_EAST:
        return "East";
    case SDL_GAMEPAD_BUTTON_WEST:
        return "West";
    case SDL_GAMEPAD_BUTTON_NORTH:
        return "North";
    case SDL_GAMEPAD_BUTTON_DPAD_UP:
        return "D-pad up";
    case SDL_GAMEPAD_BUTTON_DPAD_DOWN:
        return "D-pad down";
    case SDL_GAMEPAD_BUTTON_DPAD_LEFT:
        return "D-pad left";
    case SDL_GAMEPAD_BUTTON_DPAD_RIGHT:
        return "D-pad right";
    default:
        break;
    }
    switch (button) {
    case SDL_GAMEPAD_BUTTON_BACK:
        return "Back";
    case SDL_GAMEPAD_BUTTON_START:
        return "Start";
    case SDL_GAMEPAD_BUTTON_LEFT_SHOULDER:
        return "L shoulder";
    case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER:
        return "R shoulder";
    default:
        break;
    }
    const char *name = SDL_GetGamepadStringForButton(static_cast<SDL_GamepadButton>(button));
    return name != nullptr ? name : "button " + std::to_string(button);
}

// The rows of the tabs that are a label and perhaps a value.
std::array<std::string, 2> line(Menu::Tab tab, int row, const Settings &settings) {
    const auto at = static_cast<std::size_t>(row);
    switch (tab) {
    case Menu::Tab::General:
        return {std::array<std::string, 3>{"Resume game", "Return to title", "Quit GoonDocks"}[at],
                ""};
    case Menu::Tab::Video:
        if (row == 0) {
            return {"Window size", std::to_string(settings.window_scale) + "x"};
        }
        if (row == 1) {
            return {"Fullscreen", settings.fullscreen ? "On" : "Off"};
        }
        return {"Pixel shape", settings.pixel_aspect == PixelAspect::Ntsc ? "NTSC TV" : "Square"};
    case Menu::Tab::Sound:
        if (row == 0) {
            return {"Volume", std::to_string(settings.volume) + "%"};
        }
        return {"Mute", settings.muted ? "On" : "Off"};
    case Menu::Tab::Controls:
    case Menu::Tab::Mods:
        break;
    }
    return {};
}

} // namespace

void draw_menu(SDL_Renderer *renderer, SDL_Texture *logo, const Menu &menu,
               const Settings &settings) {
    using namespace ui;
    ui::logo(renderer, logo, 96, 8, 320);
    frame(renderer, kFrame, false);
    for (int i = 0; i < Menu::kTabs; ++i) {
        const SDL_FRect area = tab_area(i);
        const bool current = static_cast<int>(menu.tab()) == i;
        tab(renderer, area, current, current && menu.row() < 0,
            kTabNames[static_cast<std::size_t>(i)]);
    }
    const bool controls = menu.tab() == Menu::Tab::Controls;
    if (controls) {
        text(renderer, kKeyColumn, kRowTop - 14, 1, kFadedInk, "Keyboard");
        text(renderer, kPadColumn, kRowTop - 14, 1, kFadedInk, "Gamepad");
    }
    for (int row = 0; row < Menu::rows(menu.tab()); ++row) {
        const SDL_FRect area = row_area(row);
        const bool current = menu.row() == row;
        const bool binding = controls && row < kButtonCount;
        if (current && !binding) {
            fill(renderer, area.x, area.y, area.w, area.h, {168, 40, 24, 56});
        }
        const float y = area.y + 5;
        if (binding) {
            const auto at = static_cast<std::size_t>(row);
            if (current) {
                const float centre = menu.column() == 0 ? kKeyColumn : kPadColumn;
                fill(renderer, centre - 58, area.y, 116, area.h, {168, 40, 24, 56});
            }
            text(renderer, 116, y, 1, kInk, kButtonNames[at]);
            const bool waiting = current && menu.waiting();
            text(renderer, kKeyColumn, y, 1, kInk,
                 waiting && menu.column() == 0 ? "press a key" : key_name(settings.keys[at]));
            text(renderer, kPadColumn, y, 1, kInk,
                 waiting && menu.column() == 1 ? "press one" : pad_name(settings.pad[at]));
        } else if (controls) {
            text(renderer, 256, y, 1, kInk, "Reset to defaults");
        } else if (const auto [label, value] = line(menu.tab(), row, settings); value.empty()) {
            text(renderer, 256, y, 1, kInk, label);
        } else {
            text(renderer, 160, y, 1, kInk, label);
            text(renderer, 350, y, 1, kInk, "< " + value + " >");
        }
    }
    text(renderer, 256, kFrame.y + kFrame.h + 8, 1, kBone,
         menu.waiting() ? "Esc: cancel" : "Arrows and Enter, or the mouse.  F1 or Esc: close");
}

MenuHit menu_hit(const Menu &menu, SDL_FPoint at) {
    MenuHit hit;
    for (int i = 0; i < Menu::kTabs; ++i) {
        const SDL_FRect area = tab_area(i);
        if (SDL_PointInRectFloat(&at, &area)) {
            hit.tab = static_cast<Menu::Tab>(i);
        }
    }
    for (int row = 0; row < Menu::rows(menu.tab()); ++row) {
        const SDL_FRect area = row_area(row);
        if (SDL_PointInRectFloat(&at, &area)) {
            hit.row = row;
            hit.column = at.x >= (kKeyColumn + kPadColumn) / 2 ? 1 : 0;
        }
    }
    return hit;
}

} // namespace gd
