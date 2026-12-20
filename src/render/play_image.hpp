#pragma once

#include "game/objects.hpp"
#include "game/player.hpp"
#include "render/room_image.hpp"

namespace gd {

// The playfield as the camera of the player sees it, with the player on it. Requires a valid
// pack and one of its areas.
[[nodiscard]] IndexedImage draw_play(const assets::AssetPack &pack, const assets::Area &area,
                                     const game::Player &player, const game::Objects &objects);

} // namespace gd
