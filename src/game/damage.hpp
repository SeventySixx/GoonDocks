#pragma once

#include "assets/asset_pack.hpp"
#include "game/inventory.hpp"
#include "game/objects.hpp"
#include "game/player.hpp"

namespace gd::game {

// What touches what. An enemy touching the player takes energy and knocks them back; else the
// yo-yo on it takes a hit point. Call after step_objects: each enemy slot is checked every fourth
// frame. A player left with no energy is dead, which is for the caller to deal with.
void resolve_contacts(Player &player, Inventory &inventory, Objects &objects,
                      const assets::AssetPack &pack, Clock clock);

} // namespace gd::game
