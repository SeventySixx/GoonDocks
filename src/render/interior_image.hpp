#pragma once

#include "assets/asset_pack.hpp"
#include "render/room_image.hpp"

#include <cstddef>

namespace gd {

// A first-person room as it looks to someone in it. choosing_way shows the four arrows of the GO
// command; other_foot is the second pose of the player, who walks on the spot. Requires a valid
// pack with rooms, one of them, and one of its views.
[[nodiscard]] IndexedImage draw_interior(const assets::AssetPack &pack, std::size_t room,
                                         const assets::RoomView &view, bool choosing_way,
                                         bool other_foot);

} // namespace gd
