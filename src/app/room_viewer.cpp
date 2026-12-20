#include "app/room_viewer.hpp"

#include <cstdio>

namespace gd {

RoomViewer::RoomViewer(const assets::AssetPack &pack) : pack_(pack) {
    if (!pack_.areas.empty()) {
        redraw();
    }
}

bool RoomViewer::select(int layer, int area, int screen) {
    for (std::size_t i = 0; i < pack_.areas.size(); ++i) {
        const assets::Area &candidate = pack_.areas[i];
        if (candidate.layer == layer && candidate.index == area && screen >= 0 &&
            static_cast<std::size_t>(screen) < candidate.screens.size()) {
            area_ = i;
            screen_ = static_cast<std::size_t>(screen);
            redraw();
            return true;
        }
    }
    return false;
}

void RoomViewer::step(InputFrame input) {
    const auto pressed = [this, input](Button button) {
        return input.held(button) && !previous_.held(button);
    };
    const std::size_t areas = pack_.areas.size();
    const std::size_t screens = pack_.areas[area_].screens.size();
    const std::size_t old_area = area_;
    const std::size_t old_screen = screen_;
    if (pressed(Button::Right)) {
        screen_ = (screen_ + 1) % screens;
    } else if (pressed(Button::Left)) {
        screen_ = (screen_ + screens - 1) % screens;
    } else if (pressed(Button::Down)) {
        area_ = (area_ + 1) % areas;
        screen_ = 0;
    } else if (pressed(Button::Up)) {
        area_ = (area_ + areas - 1) % areas;
        screen_ = 0;
    }
    previous_ = input;
    if (area_ != old_area || screen_ != old_screen) {
        redraw();
        const assets::Area &area = pack_.areas[area_];
        std::printf("area %d:%d screen %zu\n", area.layer, area.index, screen_);
        std::fflush(stdout);
    }
}

void RoomViewer::redraw() {
    image_ = draw_room(pack_, pack_.areas[area_], screen_);
}

} // namespace gd
