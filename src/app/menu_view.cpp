#include "app/menu_view.hpp"

#include "app/save_slots.hpp"
#include "ui/art.hpp"

#include <array>
#include <cstdio>
#include <string>
#include <vector>

namespace gd {
namespace {

constexpr SDL_FRect kFrame{40, 84, 432, 300};
constexpr Uint8 kThinSheet = 72; // Of the see-through menu.
constexpr float kTabTop = 102;
constexpr float kTabWidth = 74;
constexpr float kRowTop = 148;
constexpr float kRowHeight = 20;
constexpr float kKeyColumn = 262; // Centres of the two columns of Controls.
constexpr float kPadColumn = 384;
constexpr std::array<std::string_view, Menu::kTabs> kTabNames{"General", "Controls", "Video",
                                                              "Sound", "Mods"};
constexpr std::array<std::string_view, Menu::kRumbleRow> kButtonNames{
    "Up",     "Down",  "Left",       "Right",      "A (jump)", "B (yo-yo)",
    "Select", "Start", "Quick save", "Quick load", "Rewind"};

SDL_FRect tab_area(int index) {
    return {63 + static_cast<float>(index) * (kTabWidth + 4), kTabTop, kTabWidth, 22};
}

SDL_FRect row_area(int row) {
    return {62, kRowTop + static_cast<float>(row) * kRowHeight, 388, kRowHeight - 2};
}

// The Controls tab has more rows than the others, closer together.
constexpr float kBindingHeight = 16;
// So does the list of filters.
constexpr float kModHeight = 18;

// The General tab's rows leave room on their right for the picture of the save slot.
SDL_FRect row_area(Menu::Tab tab, int row) {
    SDL_FRect area = row_area(row);
    if (tab == Menu::Tab::General) {
        area.x = 172;
        area.w = 168;
    } else if (tab == Menu::Tab::Controls) {
        area.y = kRowTop + static_cast<float>(row) * kBindingHeight;
        area.h = kBindingHeight;
    } else if (tab == Menu::Tab::Mods) {
        area.y = kRowTop + static_cast<float>(row) * kModHeight;
        area.h = kModHeight - 2;
    }
    return area;
}

// Where the columns of a filter's row are: its switch, the arrows and its options.
constexpr std::array<SDL_FRect, 4> kModColumns{{{70, 0, 236, 0}, {310, 0, 28, 0},
                                                {342, 0, 28, 0}, {378, 0, 68, 0}}};

SDL_FRect mod_area(int row, int column) {
    const SDL_FRect &across = kModColumns[static_cast<std::size_t>(column)];
    return {across.x, row_area(Menu::Tab::Mods, row).y, across.w,
            row_area(Menu::Tab::Mods, row).h};
}

// On a see-through sheet the inks turn light, with a dark edge, to be read over any picture.
constexpr SDL_Color kEdge{20, 10, 6, 255};

SDL_Color over_picture(SDL_Color ink) {
    if (ink.r == ui::kBlood.r && ink.g == ui::kBlood.g) {
        return ui::kGold;
    }
    if (ink.r == ui::kFadedInk.r && ink.g == ui::kFadedInk.g) {
        return {176, 160, 136, 255};
    }
    return {255, 244, 214, 255};
}

// An arrowhead 14 wide and 8 high, pointing up or down; SDL's debug font has no arrows.
void arrow(SDL_Renderer *renderer, float centre, float top, bool up, SDL_Color color,
           bool edged) {
    if (edged) {
        arrow(renderer, centre + 1, top + 1, up, kEdge, false);
        arrow(renderer, centre - 1, top - 1, up, kEdge, false);
        color = over_picture(color);
    }
    for (int i = 0; i < 4; ++i) {
        const float width = static_cast<float>(2 + i * 4);
        ui::fill(renderer, centre - width / 2, top + static_cast<float>(up ? i : 3 - i) * 2, width,
                 2, color);
    }
}

void label(SDL_Renderer *renderer, float x, float y, SDL_Color color, std::string_view what,
           bool edged) {
    if (edged) {
        for (int dx = -1; dx <= 1; ++dx) {
            for (int dy = -1; dy <= 1; ++dy) {
                ui::text(renderer, x + static_cast<float>(dx), y + static_cast<float>(dy), 1, kEdge,
                         what);
            }
        }
        color = over_picture(color);
    }
    ui::text(renderer, x, y, 1, color, what);
}

// An open square bracket left of the switches, joining those of filters that are alternatives of
// one another, wherever they are in the list.
void brackets(SDL_Renderer *renderer, const std::vector<retrofx::Item> &items, bool edged) {
    constexpr float kSpine = 64;
    const auto group = [&items](std::size_t row) {
        const char *name = retrofx::effects()[static_cast<std::size_t>(items[row].effect)].group;
        return std::string_view(name != nullptr ? name : "");
    };
    const auto middle = [](std::size_t row) {
        return row_area(Menu::Tab::Mods, static_cast<int>(row)).y + 8;
    };
    for (std::size_t first = 0; first < items.size(); ++first) {
        std::size_t last = first;
        bool seen = false; // Drawn already, from an earlier row.
        for (std::size_t other = 0; other < items.size(); ++other) {
            if (!group(first).empty() && group(other) == group(first)) {
                seen = seen || other < first;
                last = other > last ? other : last;
            }
        }
        if (seen || last == first) {
            continue;
        }
        // Twice where the sheet is see-through: the dark edge first, then the light ink over it.
        for (const float grow : {1.0F, 0.0F}) {
            if (grow > 0 && !edged) {
                continue;
            }
            const SDL_Color ink =
                grow > 0 ? kEdge : (edged ? over_picture(ui::kInk) : ui::kInk);
            const auto bar = [&](float x, float y, float w, float h) {
                ui::fill(renderer, x - grow, y - grow, w + 2 * grow, h + 2 * grow, ink);
            };
            bar(kSpine, middle(first) - 1, 2, middle(last) - middle(first) + 2);
            for (std::size_t row = first; row <= last; ++row) {
                if (group(row) == group(first)) {
                    bar(kSpine + 2, middle(row) - 1, 8, 2);
                }
            }
        }
    }
}

// The last row of Mods, on both its pages.
void see_through_row(SDL_Renderer *renderer, const Menu &menu, const Settings &settings) {
    using namespace ui;
    const SDL_FRect area = row_area(Menu::Tab::Mods, menu.rows() - 1);
    if (menu.row() == menu.rows() - 1) {
        fill(renderer, area.x, area.y, area.w, area.h, {168, 40, 24, 56});
    }
    fill(renderer, 184, area.y + 3, 12, 12, kInk);
    fill(renderer, 186, area.y + 5, 8, 8, settings.see_through ? kBlood : kBone);
    label(renderer, 268, area.y + 5, kInk, "See-through menu", settings.see_through);
}

void draw_mods(SDL_Renderer *renderer, const Menu &menu, const Settings &settings,
               bool available) {
    using namespace ui;
    constexpr SDL_Color kMark{168, 40, 24, 56};
    const bool edged = settings.see_through;
    if (!available) { // In the place of the heading.
        label(renderer, 256, kRowTop - 16, kBlood,
             "Filters need Vulkan or Direct3D 12.", edged);
    }
    const auto &items = settings.filters.items();
    if (menu.editing() >= 0) {
        const auto &item = items[static_cast<std::size_t>(menu.editing())];
        const auto &effect = retrofx::effects()[static_cast<std::size_t>(item.effect)];
        label(renderer, 256, kRowTop - 16, kBlood, effect.name, edged);
        const int count = static_cast<int>(effect.parameters.size());
        for (int row = 0; row + 1 < menu.rows(); ++row) {
            const SDL_FRect area = row_area(Menu::Tab::Mods, row);
            if (menu.row() == row) {
                fill(renderer, area.x, area.y, area.w, area.h, kMark);
            }
            const float y = area.y + 5;
            if (row < count) {
                const auto &parameter = effect.parameters[static_cast<std::size_t>(row)];
                const float number = item.values[static_cast<std::size_t>(row)];
                const auto at = static_cast<std::size_t>(number - parameter.lowest);
                char value[32];
                if (at < parameter.names.size()) {
                    std::snprintf(value, sizeof value, "< %s >", parameter.names[at]);
                } else {
                    std::snprintf(value, sizeof value, "< %g >", static_cast<double>(number));
                }
                label(renderer, 170, y, kInk, parameter.name, edged);
                label(renderer, 350, y, kInk, value, edged);
            } else {
                label(renderer, 256, y, kInk, row == count ? "Reset to defaults" : "Back", edged);
            }
        }
        see_through_row(renderer, menu, settings);
        return;
    }
    if (available) {
        label(renderer, 256, kRowTop - 16, kFadedInk, "Screen filters, applied from the top down",
              edged);
    }
    for (int row = 0; row < static_cast<int>(items.size()); ++row) {
        const auto &item = items[static_cast<std::size_t>(row)];
        const auto &effect = retrofx::effects()[static_cast<std::size_t>(item.effect)];
        if (menu.row() == row && Menu::column_shown(settings.filters, row, menu.column())) {
            const SDL_FRect area = mod_area(row, menu.column());
            fill(renderer, area.x, area.y, area.w, area.h, kMark);
        }
        const float y = row_area(Menu::Tab::Mods, row).y + 5;
        const float box = row_area(Menu::Tab::Mods, row).y + 3;
        fill(renderer, 76, box, 12, 12, kInk);
        fill(renderer, 78, box + 2, 8, 8, item.enabled ? kBlood : kBone);
        const std::string name = effect.name;
        label(renderer, 96 + static_cast<float>(name.size()) * 4, y,
              item.enabled ? kInk : kFadedInk, name, edged);
        if (Menu::column_shown(settings.filters, row, Menu::kEarlier)) {
            arrow(renderer, 324, box + 2, true, kInk, edged);
        }
        if (Menu::column_shown(settings.filters, row, Menu::kLater)) {
            arrow(renderer, 356, box + 2, false, kInk, edged);
        }
        if (!effect.parameters.empty()) {
            label(renderer, 412, y, kInk, "options", edged);
        }
    }
    brackets(renderer, items, edged);
    see_through_row(renderer, menu, settings);
}

std::string key_name(int scancode) {
    const std::string name = SDL_GetScancodeName(static_cast<SDL_Scancode>(scancode));
    return name.empty() ? "key " + std::to_string(scancode) : name;
}

std::string pad_name(int button) {
    if (button == kPadLeftTrigger) {
        return "L trigger";
    }
    if (button == kPadRightTrigger) {
        return "R trigger";
    }
    // The four face buttons by the letters of an Xbox pad, whatever pad it is.
    switch (button) {
    case SDL_GAMEPAD_BUTTON_SOUTH:
        return "A";
    case SDL_GAMEPAD_BUTTON_EAST:
        return "B";
    case SDL_GAMEPAD_BUTTON_WEST:
        return "X";
    case SDL_GAMEPAD_BUTTON_NORTH:
        return "Y";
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
        return "Select";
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

constexpr float kPictureWidth = 85; // A third of the screen.
constexpr float kPictureHeight = 80;

// The picture of a save from x, y; dark where there is none.
void slot_picture(SDL_Renderer *renderer, float x, float y, const SlotCard &card) {
    ui::fill(renderer, x - 2, y - 2, kPictureWidth + 4, kPictureHeight + 4, ui::kInk);
    if (card.picture != nullptr) {
        const SDL_FRect area{x, y, kPictureWidth, kPictureHeight};
        SDL_RenderTexture(renderer, card.picture, nullptr, &area);
    }
}

// Where a save is, and the day and hour it was made: three lines from y, centred on x.
void slot_words(SDL_Renderer *renderer, float x, float y, const SlotCard &card) {
    const std::string_view when = card.when;
    const auto space = when.find(' ');
    ui::text(renderer, x, y, 1, ui::kInk, card.place);
    if (space != when.npos) {
        ui::text(renderer, x, y + 14, 1, ui::kFadedInk, when.substr(0, space));
        ui::text(renderer, x, y + 28, 1, ui::kFadedInk, when.substr(space + 1));
    }
}

// In the General tab: beside the rows, level with the slot's, with its words under it.
void menu_slot_card(SDL_Renderer *renderer, const SlotCard &card) {
    using namespace ui;
    constexpr float kCentre = 390;
    const SDL_FRect row = row_area(Menu::kSlot);
    const float top = row.y + row.h / 2 - kPictureHeight / 2;
    slot_picture(renderer, kCentre - kPictureWidth / 2, top, card);
    // A line from the slot's words, "< name >", to the picture: the two belong together.
    const float from = 256 + static_cast<float>(card.name.size() + 4) * 4 + 8;
    const float to = kCentre - kPictureWidth / 2 - 2;
    fill(renderer, from, row.y + row.h / 2 - 1, to - from, 2, kInk);
    fill(renderer, from, row.y + row.h / 2 - 3, 2, 6, kInk);
    slot_words(renderer, kCentre, top + kPictureHeight + 10, card);
}

// The gamepad's button of a row of Controls; with none, what does its work.
std::string bound_pad(int row, int button) {
    if (button != kNoButton) {
        return pad_name(button);
    }
    if (row == kButtonCount) {
        return "L3+R1";
    }
    return row == kButtonCount + 1 ? "L3+L1" : "None";
}

// A shortcut's words in the General tab, with its key if the name is short enough to fit.
std::string with_key(std::string words, int scancode) {
    const std::string key = key_name(scancode);
    return key.size() <= 6 ? words + " (" + key + ")" : words;
}

// The rows of the tabs that are a label and perhaps a value.
std::array<std::string, 2> line(Menu::Tab tab, int row, const Settings &settings) {
    const auto at = static_cast<std::size_t>(row);
    switch (tab) {
    case Menu::Tab::General:
        if (row == Menu::kSlot) {
            return {"< " + slot_name(settings.save_slot) + " >", ""};
        }
        if (row == Menu::kAutosave) {
            return {settings.autosave ? "Autosave < On >" : "Autosave < Off >", ""};
        }
        if (row == Menu::kSave) {
            return {with_key("Save game", settings.shortcut_keys[0]), ""};
        }
        if (row == Menu::kLoad) {
            return {with_key("Load game", settings.shortcut_keys[1]), ""};
        }
        return {std::array<std::string, Menu::kQuit + 1>{"Resume game", "", "", "", "",
                                                         "Return to title", "Quit GoonDocks"}[at],
                ""};
    case Menu::Tab::Video:
        if (row == 0) {
            return {"Window size", std::to_string(settings.window_scale) + "x"};
        }
        if (row == 1) {
            return {"Fullscreen (Alt+Enter)", settings.fullscreen ? "On" : "Off"};
        }
        if (row == 3) {
            return {"Widescreen", settings.widescreen ? "On" : "Off"};
        }
        if (row == 4) {
            return {"Palette", std::array<const char *, kColorSets>{
                                   "Standard", "Composite", "Vivid", "Soft", "Pirate",
                                   "Pocket", "Noir", "Neon"}[static_cast<std::size_t>(settings.colors)]};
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

bool see_through(const Menu &menu, const Settings &settings) {
    return menu.tab() == Menu::Tab::Mods && settings.see_through;
}

void draw_menu(SDL_Renderer *renderer, SDL_Texture *logo, const Menu &menu,
               const Settings &settings, bool filters_available, const SlotCard *card) {
    using namespace ui;
    const bool thin = see_through(menu, settings);
    if (!thin) { // The logo would be in the way of the picture.
        ui::logo(renderer, logo, 96, 8, 320);
    }
    frame(renderer, kFrame, false, thin ? kThinSheet : 255);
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
    const bool mods = menu.tab() == Menu::Tab::Mods;
    if (mods) {
        draw_mods(renderer, menu, settings, filters_available);
    }
    for (int row = 0; !mods && row < menu.rows(); ++row) {
        const SDL_FRect area = row_area(menu.tab(), row);
        const bool current = menu.row() == row;
        const bool binding = controls && row < Menu::kRumbleRow;
        if (current && !binding) {
            fill(renderer, area.x, area.y, area.w, area.h, {168, 40, 24, 56});
        }
        const float y = area.y + (controls ? 4 : 5);
        if (binding) {
            const auto at = static_cast<std::size_t>(row);
            if (current) {
                const float centre = menu.column() == 0 ? kKeyColumn : kPadColumn;
                fill(renderer, centre - 58, area.y, 116, area.h, {168, 40, 24, 56});
            }
            text(renderer, 116, y, 1, kInk, kButtonNames[at]);
            const bool waiting = current && menu.waiting();
            text(renderer, kKeyColumn, y, 1, kInk,
                 waiting && menu.column() == 0 ? "press a key" : key_name(row < kButtonCount
                                                                      ? settings.keys[at]
                                                                      : settings.shortcut_keys
                                                                            [at - kButtonCount]));
            text(renderer, kPadColumn, y, 1, kInk,
                 waiting && menu.column() == 1 ? "press one" : bound_pad(row, row < kButtonCount
                                                            ? settings.pad[at]
                                                            : settings.shortcut_pad
                                                                  [at - kButtonCount]));
        } else if (controls && row == Menu::kRumbleRow) {
            text(renderer, 116, y, 1, kInk, "Vibration");
            text(renderer, kPadColumn, y, 1, kInk, settings.rumble ? "< On >" : "< Off >");
        } else if (controls) {
            text(renderer, 256, y, 1, kInk, "Reset to defaults");
        } else if (const auto [label, value] = line(menu.tab(), row, settings); value.empty()) {
            text(renderer, 256, y, 1, kInk, label);
        } else {
            text(renderer, 160, y, 1, kInk, label);
            text(renderer, 350, y, 1, kInk, "< " + value + " >");
        }
    }
    if (menu.tab() == Menu::Tab::General && card != nullptr) {
        menu_slot_card(renderer, *card);
    }
    text(renderer, 256, kFrame.y + kFrame.h + 6, 1, kBone,
         menu.waiting() ? "Esc: cancel" : "Arrows and Enter, or the mouse.  F1, Esc or L3+R3: close");
}

void draw_notice(SDL_Renderer *renderer, std::string_view words) {
    using namespace ui;
    // On a piece of treasure map, with the letters of the menu's options.
    const float width = static_cast<float>(words.size()) * 8 + 72;
    const SDL_FRect area{256 - width / 2, 338, width, 48};
    scrap(renderer, area);
    text(renderer, 256, area.y + 20, 1, kInk, words);
}

void draw_slot_notice(SDL_Renderer *renderer, const SlotCard &card) {
    const SDL_FRect area{72, 260, 368, 128};
    ui::scrap(renderer, area);
    slot_picture(renderer, area.x + 34, area.y + (area.h - kPictureHeight) / 2, card);
    const float centre = area.x + 244;
    ui::text(renderer, centre, area.y + 33, 1, ui::kBlood, card.name);
    slot_words(renderer, centre, area.y + 55, card);
}

MenuHit menu_hit(const Menu &menu, SDL_FPoint at) {
    MenuHit hit;
    for (int i = 0; i < Menu::kTabs; ++i) {
        const SDL_FRect area = tab_area(i);
        if (SDL_PointInRectFloat(&at, &area)) {
            hit.tab = static_cast<Menu::Tab>(i);
        }
    }
    for (int row = 0; row < menu.rows(); ++row) {
        const SDL_FRect area = row_area(menu.tab(), row);
        if (!SDL_PointInRectFloat(&at, &area)) {
            continue;
        }
        const bool list = menu.tab() == Menu::Tab::Mods && menu.editing() < 0;
        if (list && row + 1 < menu.rows()) {
            for (int column = 0; column < static_cast<int>(kModColumns.size()); ++column) {
                const SDL_FRect part = mod_area(row, column);
                if (SDL_PointInRectFloat(&at, &part)) {
                    hit.row = row;
                    hit.column = column;
                }
            }
        } else if (menu.tab() == Menu::Tab::Mods && !list) {
            // A parameter is changed by clicking a side of its value.
            if (row >= menu.rows() - 3 || (at.x >= 300 && at.x < 400)) {
                hit.row = row;
                hit.column = at.x >= 350 ? 1 : 0;
            }
        } else {
            hit.row = row;
            hit.column = at.x >= (kKeyColumn + kPadColumn) / 2 ? 1 : 0;
        }
    }
    return hit;
}

} // namespace gd
