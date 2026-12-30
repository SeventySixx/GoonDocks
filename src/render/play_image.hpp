#pragma once

#include "game/objects.hpp"
#include "game/player.hpp"
#include "render/room_image.hpp"

namespace gd {

// A door being gone through: where it is (world column, screen row), the block of the theme drawn
// over it (none if negative) and whether the player is in sight.
struct DoorShown {
    int x = 0;
    int y = 0;
    int block = -1;
    bool player = true;
};

// The playfield as the camera of the player sees it, with the player on it. Requires a valid
// pack and one of its areas. A width over the screen's shows more of the area on both sides,
// without going past its ends; an area narrower than that is centred between black bands.
[[nodiscard]] IndexedImage draw_play(const assets::AssetPack &pack, const assets::Area &area,
                                     const game::Player &player, const game::Objects &objects,
                                     const DoorShown *door = nullptr,
                                     int width = kScreenWidth);

} // namespace gd
