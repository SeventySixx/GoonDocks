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

// An explosion or a flame hurts the player (a flat damage, knockback and safety as for an enemy).
void hurt_by_weapon(Player &player, Inventory &inventory, Objects &objects, int damage);

// The falling columns of the caves: they move on, and a player under one (as of the last frame)
// loses energy. Call right after resolve_contacts, with the area the player is in.
void step_falling_columns(Player &player, Inventory &inventory, Objects &objects,
                          const assets::Area &area);

} // namespace gd::game
