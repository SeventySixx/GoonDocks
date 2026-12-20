#include "game/world.hpp"

#include "core/screen.hpp"

#include <algorithm>

namespace gd::game {
namespace {

// Rows where the player appears after climbing out of an area.
constexpr int kEntryFromAbove = 0x28;
constexpr int kEntryFromBelow = 0xD4;

// Area 4 of layer 2 lies above area 5 of layer 0, in the part of the world right of this screen.
constexpr int kDetourLayer = 2;
constexpr int kDetourArea = 4;
constexpr int kDetourFirstScreen = 6;
constexpr int kDetourShift = 0x6A0; // Columns between the same place in the two layers.

// A door is entered when its top left corner is this close to (x - 16, y - 16) of the player.
constexpr int kDoorOffset = 16;
constexpr int kDoorBefore = -4;
constexpr int kDoorAfter = 3;

constexpr int kExitColumnWidth = 16;

bool near_door(int door, int player) {
    const int distance = door - (player - kDoorOffset);
    return distance >= kDoorBefore && distance <= kDoorAfter;
}

} // namespace

std::optional<std::size_t> cross_area(const assets::AssetPack &pack, std::size_t area,
                                      AreaExit exit, Player &player) {
    if (exit == AreaExit::None) {
        return std::nullopt;
    }
    const bool down = exit == AreaExit::Below;
    int layer = pack.areas[area].layer;
    const int index = pack.areas[area].index + (down ? 1 : -1);
    int column = player.camera / kSubpixels;

    if (down && layer == kDetourLayer && column / kScreenWidth == 0) {
        layer = 0;
        column += kDetourShift;
    } else if (!down && layer == 0 && index == kDetourArea &&
               column / kScreenWidth >= kDetourFirstScreen) {
        layer = kDetourLayer;
        column -= kDetourShift;
    }

    for (std::size_t i = 0; i < pack.areas.size(); ++i) {
        if (pack.areas[i].layer == layer && pack.areas[i].index == index) {
            // The fraction of the camera is lost when the new area is drawn.
            player.camera = column * kSubpixels;
            player.y =
                (down ? kEntryFromAbove : kEntryFromBelow) * kSubpixels + player.y % kSubpixels;
            player.animation = {.id = PlayerAnimation::Climb, .sprite = player.animation.sprite};
            return i;
        }
    }
    return std::nullopt;
}

std::optional<std::uint8_t> find_door(const assets::AssetPack &pack, std::size_t area,
                                      const Player &player) {
    const assets::Area &here = pack.areas[area];
    const int x = player.camera / kSubpixels + player.x / kSubpixels;
    const int y = player.y / kSubpixels;
    for (const assets::Door &door : pack.interiors.doors) {
        if (door.layer == here.layer && door.area == here.index && near_door(door.x, x) &&
            near_door(door.y, y)) {
            return door.room;
        }
    }
    return std::nullopt;
}

const assets::RoomView *find_view(const assets::AssetPack &pack, std::uint8_t character) {
    for (const assets::RoomView &view : pack.interiors.views) {
        if (view.character == character) {
            return &view;
        }
    }
    return nullptr;
}

std::optional<Arrival> leave_room(const assets::AssetPack &pack, const assets::Exit &exit) {
    if (exit.inner) {
        return std::nullopt;
    }
    for (std::size_t i = 0; i < pack.areas.size(); ++i) {
        const assets::Area &area = pack.areas[i];
        if (area.layer != exit.target || area.index != exit.area) {
            continue;
        }
        // The camera centres the player as far as the area allows.
        const int first = area.first_screen * kScreenWidth;
        const int last = first + (static_cast<int>(area.screens.size()) - 1) * kScreenWidth;
        const int x = exit.column * kExitColumnWidth;
        const int camera = std::clamp(x - kScreenWidth / 2, first, last);
        return Arrival{i, Player{.camera = camera * kSubpixels,
                                 .x = (x - camera) * kSubpixels,
                                 .y = exit.row * kSubpixels}};
    }
    return std::nullopt;
}

} // namespace gd::game
