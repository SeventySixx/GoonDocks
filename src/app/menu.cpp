#include "app/menu.hpp"

#include <algorithm>

namespace gd {

void Menu::open() {
    open_ = true;
    waiting_ = false;
    tab_ = Tab::General;
    row_ = 0;
    column_ = 0;
    editing_ = -1;
}

int Menu::rows() const {
    switch (tab_) {
    case Tab::General:
        return kQuit + 1;
    case Tab::Controls:
        return kResetRow + 1;
    case Tab::Video:
        return 5; // Window size, fullscreen, picture shape, widescreen, palette.
    case Tab::Sound:
        return 2; // Volume, mute.
    case Tab::Mods:
        // Each list ends with the switch of the see-through menu.
        return editing_ >= 0 ? parameters_ + 3 : static_cast<int>(retrofx::effects().size()) + 1;
    }
    return 0;
}

void Menu::show(Tab tab) {
    tab_ = tab;
    row_ = -1;
    column_ = 0;
    editing_ = -1;
    waiting_ = false;
}

void Menu::point(int row, int column) {
    row_ = std::clamp(row, -1, rows() - 1);
    column_ = std::clamp(column, 0, tab_ == Tab::Mods ? static_cast<int>(kOptions) : 1);
}

Menu::Action Menu::change(int by, Settings &settings) const {
    const Settings before = settings;
    if (tab_ == Tab::General && row_ == kSlot) { // Round and round.
        settings.turn_slot(by);
    } else if (tab_ == Tab::General && row_ == kAutosave) {
        settings.autosave = !settings.autosave;
    } else if (tab_ == Tab::Controls && row_ == kRumbleRow) {
        settings.rumble = !settings.rumble;
    } else if (tab_ == Tab::Video && row_ == 0) {
        settings.window_scale =
            std::clamp(settings.window_scale + by, kSmallestScale, kLargestScale);
    } else if (tab_ == Tab::Video && row_ == 1) {
        settings.fullscreen = !settings.fullscreen;
    } else if (tab_ == Tab::Video && row_ == 2) {
        settings.pixel_aspect = settings.pixel_aspect == PixelAspect::Square ? PixelAspect::Ntsc
                                                                             : PixelAspect::Square;
    } else if (tab_ == Tab::Video && row_ == 3) {
        settings.widescreen = !settings.widescreen;
    } else if (tab_ == Tab::Video && row_ == 4) { // Round and round.
        settings.colors = static_cast<ColorSet>(
            (static_cast<int>(settings.colors) + by + kColorSets) % kColorSets);
    } else if (tab_ == Tab::Sound && row_ == 0) {
        settings.volume = std::clamp(settings.volume + by * kVolumeStep, 0, 100);
    } else if (tab_ == Tab::Sound && row_ == 1) {
        settings.muted = !settings.muted;
    }
    return settings == before ? Action::None : Action::Changed;
}

Menu::Action Menu::handle(Command command, Settings &settings) {
    if (waiting_) {
        if (command == Command::Back) {
            waiting_ = false;
        }
        return Action::None;
    }
    const int tab = static_cast<int>(tab_);
    // On the rows of Mods; its tab bar works like the others'.
    if (tab_ == Tab::Mods && row_ >= 0 && command != Command::NextTab &&
        command != Command::PreviousTab) {
        return mods(command, settings);
    }
    switch (command) {
    case Command::Back:
        return Action::Close;
    case Command::NextTab:
    case Command::PreviousTab: {
        const int step = command == Command::NextTab ? 1 : kTabs - 1;
        show(static_cast<Tab>((tab + step) % kTabs));
        row_ = 0;
        break;
    }
    case Command::Up:
        row_ = row_ < 0 ? rows() - 1 : row_ - 1;
        break;
    case Command::Down:
        row_ = row_ + 1 >= rows() ? -1 : row_ + 1;
        break;
    case Command::Left:
    case Command::Right: {
        const int by = command == Command::Right ? 1 : -1;
        if (row_ < 0) {
            show(static_cast<Tab>((tab + by + kTabs) % kTabs));
        } else if (tab_ == Tab::Controls && row_ != kRumbleRow) {
            column_ = command == Command::Right ? 1 : 0;
        } else {
            return change(by, settings);
        }
        break;
    }
    case Command::Accept:
        if (row_ < 0) {
            row_ = 0;
        } else if (tab_ == Tab::General && row_ != kSlot && row_ != kAutosave) {
            constexpr Action kActions[]{Action::Close, Action::Save,  Action::Load,
                                        Action::None,  Action::None,  Action::Title,
                                        Action::Quit};
            return kActions[row_];
        } else if (tab_ == Tab::Controls && row_ == kResetRow) {
            const Settings defaults;
            settings.keys = defaults.keys;
            settings.pad = defaults.pad;
            settings.shortcut_keys = defaults.shortcut_keys;
            settings.shortcut_pad = defaults.shortcut_pad;
            settings.rumble = defaults.rumble;
            return Action::Changed;
        } else if (tab_ == Tab::Controls && row_ != kRumbleRow) {
            waiting_ = true;
        } else if (tab_ == Tab::Video && row_ == 0) {
            // Round to the smallest after the largest.
            settings.window_scale = settings.window_scale >= kLargestScale
                                        ? kSmallestScale
                                        : settings.window_scale + 1;
            return Action::Changed;
        } else {
            return change(1, settings);
        }
        break;
    }
    return Action::None;
}

void Menu::leave_options() {
    row_ = editing_;
    column_ = kOptions;
    editing_ = -1;
}

bool Menu::column_shown(const retrofx::Chain &chain, int row, int column) {
    if (column != kEarlier && column != kLater) {
        return true;
    }
    return chain.can_move(row, column == kEarlier ? -1 : 1);
}

Menu::Action Menu::mods(Command command, Settings &settings) {
    retrofx::Chain &chain = settings.filters;
    const int by = command == Command::Right ? 1 : -1;
    if (command == Command::Back) {
        if (editing_ < 0) {
            return Action::Close;
        }
        leave_options();
        return Action::None;
    }
    if (command == Command::Up || command == Command::Down) {
        if (command == Command::Up) {
            --row_; // From the first row to the tabs.
        } else {
            row_ = row_ + 1 >= rows() ? -1 : row_ + 1;
        }
        const bool filter = editing_ < 0 && row_ >= 0 && row_ + 1 < rows();
        if (filter && !column_shown(chain, row_, column_)) {
            column_ = kSwitch; // Not left on an arrow that is not there.
        }
    } else if (row_ == rows() - 1) {
        settings.see_through = !settings.see_through;
        return Action::Changed;
    } else if (editing_ >= 0) {
        if (command == Command::Left || command == Command::Right) {
            return chain.adjust(editing_, row_, by) ? Action::Changed : Action::None;
        }
        if (row_ < parameters_) { // Accept, as a click: the side of the value it was on.
            return chain.adjust(editing_, row_, column_ == 0 ? -1 : 1) ? Action::Changed
                                                                       : Action::None;
        }
        if (row_ == parameters_) { // Accept on the way to the defaults.
            const retrofx::Chain before = chain;
            chain.reset(editing_);
            return chain == before ? Action::None : Action::Changed;
        }
        if (row_ == parameters_ + 1) {
            leave_options();
        }
    } else if (command == Command::Left || command == Command::Right) {
        // Over the arrows that are not there.
        int next = column_ + by;
        while (next > kSwitch && next < kOptions && !column_shown(chain, row_, next)) {
            next += by;
        }
        column_ = std::clamp(next, 0, static_cast<int>(kOptions));
    } else if (column_ == kSwitch) {
        chain.toggle(row_);
        return Action::Changed;
    } else if (column_ == kEarlier || column_ == kLater) {
        const int step = column_ == kEarlier ? -1 : 1;
        if (column_shown(chain, row_, column_) && chain.move(row_, step)) {
            row_ += step; // The cursor goes with the filter.
            return Action::Changed;
        }
    } else {
        const auto &item = chain.items()[static_cast<std::size_t>(row_)];
        const auto count =
            retrofx::effects()[static_cast<std::size_t>(item.effect)].parameters.size();
        if (count > 0) {
            editing_ = row_;
            parameters_ = static_cast<int>(count);
            row_ = 0;
            column_ = 1; // Enter raises a value.
        }
    }
    return Action::None;
}

Menu::Action Menu::assign(int code, Settings &settings) {
    if (!waiting_ || row_ < 0 || row_ >= kRumbleRow) {
        return Action::None;
    }
    waiting_ = false;
    const bool pad = column_ == 1;
    const int old = settings.binding(row_, pad);
    if (old == code) {
        return Action::None;
    }
    // Whoever had it takes the old one. A button of the game is never left without: it keeps its
    // own against a shortcut that has none to give in exchange.
    for (int other = 0; other < kRumbleRow; ++other) {
        if (settings.binding(other, pad) == code) {
            if (old == kNoButton && other < kButtonCount) {
                return Action::None;
            }
            settings.binding(other, pad) = old;
        }
    }
    settings.binding(row_, pad) = code;
    return Action::Changed;
}

} // namespace gd
