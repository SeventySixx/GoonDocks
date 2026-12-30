#pragma once

#include "assets/asset_pack.hpp"
#include "game/inventory.hpp"
#include "game/objects.hpp"
#include "game/player.hpp"

#include <vector>

namespace gd::game {

// What touches what. An enemy touching the player takes energy and knocks them back; else the
// yo-yo on it takes a hit point. Call after step_objects: each enemy slot is checked every fourth
// frame. A player left with no energy is dead, which is for the caller to deal with.
void resolve_contacts(Player &player, Inventory &inventory, Objects &objects,
                      const assets::AssetPack &pack, Clock clock, View view = {});

// An explosion or a flame hurts the player (a flat damage, knockback and safety as for an enemy).
void hurt_by_weapon(Player &player, Inventory &inventory, Objects &objects, int damage);

// The falling columns of the caves: they move on, and a player under one (as of the last frame)
// loses energy. Call right after resolve_contacts, with the area the player is in.
void step_falling_columns(Player &player, Inventory &inventory, Objects &objects,
                          const assets::Area &area, bool alive);

// A falling column of an area: its world column, and how far its fall has gone (0 while it has not
// started, and for one that has not been on screen).
struct ColumnView {
    int x = 0;
    int frames = 0;
};
[[nodiscard]] std::vector<ColumnView> falling_columns(const Objects &objects,
                                                      const assets::Area &area);

} // namespace gd::game
