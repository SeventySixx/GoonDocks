#pragma once

#include "assets/asset_pack.hpp"
#include "game/ending.hpp"
#include "render/room_image.hpp"

namespace gd {

// The ending as the original shows it.
[[nodiscard]] IndexedImage draw_ending(const assets::AssetPack &pack, const game::Ending &ending);

} // namespace gd
