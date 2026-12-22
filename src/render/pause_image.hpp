#pragma once

#include "assets/asset_pack.hpp"
#include "game/inventory.hpp"
#include "game/pause.hpp"
#include "game/player.hpp"
#include "render/room_image.hpp"

namespace gd {

// The pause menu as the original shows it: the player is in the given area. A black screen if the
// pack has no pause menu.
[[nodiscard]] IndexedImage draw_pause(const assets::AssetPack &pack, const game::Pause &pause,
                                      const game::Inventory &inventory, const assets::Area &area,
                                      const game::Player &player);

} // namespace gd
