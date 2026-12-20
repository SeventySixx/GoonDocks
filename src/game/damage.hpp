#pragma once

#include "assets/asset_pack.hpp"
#include "game/objects.hpp"
#include "game/player.hpp"

namespace gd::game {

// Takes energy from a player touching an enemy and knocks him back. Call after step_objects: each
// enemy slot is checked every fourth frame. A player left with no energy is dead, which is for
// the caller to deal with.
void touch_enemies(Player &player, const Objects &objects, const assets::AssetPack &pack,
                   Clock clock);

} // namespace gd::game
