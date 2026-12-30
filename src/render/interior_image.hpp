#pragma once

#include "assets/asset_pack.hpp"
#include "game/inventory.hpp"
#include "game/rooms.hpp"
#include "render/room_image.hpp"

namespace gd {

// A first-person room as it looks to someone in it: what is there, the menu's cursor, the arrows
// of GO and the message being typed. other_foot is the second pose of the player, who walks on the
// spot. Requires a valid pack with rooms and a visit to one of them. Over the screen's width, the
// room stays in the middle and the sides take the colour around it.
[[nodiscard]] IndexedImage draw_interior(const assets::AssetPack &pack, const game::Visit &visit,
                                         const game::Inventory &inventory, bool other_foot,
                                         int width = kScreenWidth);

} // namespace gd
