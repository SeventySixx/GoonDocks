#include "game/world.hpp"

#include "core/screen.hpp"

#include <algorithm>
#include <cstdlib>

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
constexpr std::uint8_t kGoingOff = 2; // State of a bomb or flame.
constexpr int kBlastAcross = 8;
constexpr int kBlastDown = 16;

constexpr int kExitColumnWidth = 16;

// Themes that change how the player moves.
constexpr int kWaterTheme = 2;
constexpr int kIceTheme = 4;

bool near_door(int door, int player) {
    const int distance = door - (player - kDoorOffset);
    return distance >= kDoorBefore && distance <= kDoorAfter;
}

} // namespace

Medium medium_at(const assets::Area &area, int camera) {
    const int last = static_cast<int>(area.screens.size()) - 1;
    const int screen = std::clamp(camera / kScreenWidth - area.first_screen, 0, last);
    switch (area.screens[static_cast<std::size_t>(screen)].theme) {
    case kWaterTheme:
        return Medium::Water;
    case kIceTheme:
        return Medium::Ice;
    default:
        return Medium::Dry;
    }
}

std::optional<std::size_t> cross_area(const assets::AssetPack &pack, std::size_t area,
                                      AreaExit exit, Player &player) {
    if (exit == AreaExit::None) {
        return std::nullopt;
    }
    const bool down = exit == AreaExit::Below;
    int layer = pack.areas[area].layer;
    const int index = pack.areas[area].index + (down ? 1 : -1);
    int column = player.camera / kSubpixels;
    // A dive has already placed the player, and has no detour.
    const bool dive = player.state == PlayerState::Loading;

    if (!dive && down && layer == kDetourLayer && column / kScreenWidth == 0) {
        layer = 0;
        column += kDetourShift;
    } else if (!dive && !down && layer == 0 && index == kDetourArea &&
               column / kScreenWidth >= kDetourFirstScreen) {
        layer = kDetourLayer;
        column -= kDetourShift;
    }

    for (std::size_t i = 0; i < pack.areas.size(); ++i) {
        if (pack.areas[i].layer == layer && pack.areas[i].index == index) {
            // The fraction of the camera is lost when the new area is drawn.
            player.camera = column * kSubpixels;
            player.medium = medium_at(pack.areas[i], column);
            player.speed_x = 0;
            player.safety = 0; // Cleared with the loading of an area.
            if (dive) {
                return i;
            }
            player.y =
                (down ? kEntryFromAbove : kEntryFromBelow) * kSubpixels + player.y % kSubpixels;
            player.animation = {.id = AnimationId::Climb, .sprite = player.animation.sprite};
            return i;
        }
    }
    return std::nullopt;
}

bool is_open(const assets::Door &door, const Objects &objects) {
    return door.lock == assets::kOpenDoor || objects.opened[door.flag];
}

void open_doors(Objects &objects, const assets::AssetPack &pack, std::size_t area, int camera,
                std::uint8_t frame) {
    if ((frame & 1U) == 0) {
        return;
    }
    const assets::Area &here = pack.areas[area];
    for (const assets::Door &door : pack.interiors.doors) {
        if (door.layer != here.layer || door.area != here.index || is_open(door, objects) ||
            (door.lock != assets::kBombDoor && door.lock != assets::kFireDoor)) {
            continue;
        }
        const std::uint8_t opener = door.lock == assets::kBombDoor ? Arm::kBomb : Arm::kFire;
        for (const Arm &arm : objects.arms) {
            if (arm.type != opener || arm.removed || arm.state != kGoingOff) {
                continue;
            }
            // The original subtracts and flips the bits of what is negative: one short of the
            // distance on that side. Only across does it then add the one back to the reach.
            const int across = door.x - (camera + ((arm.x >> 8) & 0xFF) - kDoorOffset);
            const int down = door.y - ((((arm.y >> 8) & 0xFF) - kDoorOffset) & 0xFF);
            if ((across >= 0 ? across : -across - 1) < kBlastAcross &&
                (down >= 0 ? down : -down - 1) < kBlastDown) {
                objects.opened[door.flag] = true;
            }
        }
    }
}

const assets::Door *door_of(const assets::AssetPack &pack, std::size_t area, std::uint8_t room) {
    const assets::Area &here = pack.areas[area];
    for (const assets::Door &door : pack.interiors.doors) {
        if (door.layer == here.layer && door.area == here.index && door.room == room) {
            return &door;
        }
    }
    return nullptr;
}

const assets::Door *door_near(const assets::AssetPack &pack, std::size_t area, int column) {
    const assets::Area &here = pack.areas[area];
    for (const assets::Door &door : pack.interiors.doors) {
        if (door.layer == here.layer && door.area == here.index &&
            std::abs(door.x - column) < kScreenWidth / 4) {
            return &door;
        }
    }
    return nullptr;
}

std::optional<std::uint8_t> find_door(const assets::AssetPack &pack, std::size_t area,
                                      const Player &player, const Objects &objects) {
    const assets::Area &here = pack.areas[area];
    const int x = player.camera / kSubpixels + player.x / kSubpixels;
    const int y = player.y / kSubpixels;
    for (const assets::Door &door : pack.interiors.doors) {
        if (door.layer == here.layer && door.area == here.index && near_door(door.x, x) &&
            near_door(door.y, y) && is_open(door, objects)) {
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

Player arrive(const assets::Area &area, int column, int row) {
    // The camera centres the player as far as the area allows.
    const int first = area.first_screen * kScreenWidth;
    const int last = first + (static_cast<int>(area.screens.size()) - 1) * kScreenWidth;
    const int camera = std::clamp(column - kScreenWidth / 2, first, last);
    return Player{.camera = camera * kSubpixels,
                  .x = (column - camera) * kSubpixels,
                  .y = row * kSubpixels,
                  .medium = medium_at(area, camera)};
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
        return Arrival{i, arrive(area, exit.column * kExitColumnWidth, exit.row)};
    }
    return std::nullopt;
}

} // namespace gd::game
