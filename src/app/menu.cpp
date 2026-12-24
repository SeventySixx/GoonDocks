#include "app/menu.hpp"

#include <algorithm>

namespace gd {

void Menu::open() {
    open_ = true;
    waiting_ = false;
    tab_ = Tab::General;
    row_ = 0;
}

int Menu::rows(Tab tab) {
    switch (tab) {
    case Tab::General:
        return 3; // Resume, title screen, quit.
    case Tab::Controls:
        return kResetRow + 1;
    case Tab::Video:
        return 3; // Window size, fullscreen, picture shape.
    case Tab::Sound:
        return 2; // Volume, mute.
    case Tab::Mods:
        return 0; // Nothing yet.
    }
    return 0;
}

void Menu::show(Tab tab) {
    tab_ = tab;
    row_ = -1;
    waiting_ = false;
}

void Menu::point(int row, int column) {
    row_ = std::clamp(row, -1, rows(tab_) - 1);
    column_ = std::clamp(column, 0, 1);
}

Menu::Action Menu::change(int by, Settings &settings) const {
    const Settings before = settings;
    if (tab_ == Tab::Video && row_ == 0) {
        settings.window_scale =
            std::clamp(settings.window_scale + by, kSmallestScale, kLargestScale);
    } else if (tab_ == Tab::Video && row_ == 1) {
        settings.fullscreen = !settings.fullscreen;
    } else if (tab_ == Tab::Video && row_ == 2) {
        settings.pixel_aspect = settings.pixel_aspect == PixelAspect::Square ? PixelAspect::Ntsc
                                                                             : PixelAspect::Square;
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
    switch (command) {
    case Command::Back:
        return Action::Close;
    case Command::NextTab:
    case Command::PreviousTab: {
        const int step = command == Command::NextTab ? 1 : kTabs - 1;
        show(static_cast<Tab>((tab + step) % kTabs));
        row_ = rows(tab_) > 0 ? 0 : -1;
        break;
    }
    case Command::Up:
        row_ = row_ < 0 ? rows(tab_) - 1 : row_ - 1;
        break;
    case Command::Down:
        row_ = row_ + 1 >= rows(tab_) ? -1 : row_ + 1;
        break;
    case Command::Left:
    case Command::Right: {
        const int by = command == Command::Right ? 1 : -1;
        if (row_ < 0) {
            show(static_cast<Tab>((tab + by + kTabs) % kTabs));
        } else if (tab_ == Tab::Controls) {
            column_ = command == Command::Right ? 1 : 0;
        } else {
            return change(by, settings);
        }
        break;
    }
    case Command::Accept:
        if (row_ < 0) {
            row_ = rows(tab_) > 0 ? 0 : -1;
        } else if (tab_ == Tab::General) {
            constexpr Action kActions[]{Action::Close, Action::Title, Action::Quit};
            return kActions[row_];
        } else if (tab_ == Tab::Controls && row_ == kResetRow) {
            const Settings defaults;
            settings.keys = defaults.keys;
            settings.pad = defaults.pad;
            return Action::Changed;
        } else if (tab_ == Tab::Controls) {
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

Menu::Action Menu::assign(int code, Settings &settings) {
    if (!waiting_ || row_ < 0 || row_ >= kButtonCount) {
        return Action::None;
    }
    waiting_ = false;
    auto &codes = column_ == 1 ? settings.pad : settings.keys;
    const int old = codes[static_cast<std::size_t>(row_)];
    std::replace(codes.begin(), codes.end(), code, old);
    codes[static_cast<std::size_t>(row_)] = code;
    return old == code ? Action::None : Action::Changed;
}

} // namespace gd
