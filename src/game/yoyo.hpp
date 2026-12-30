#pragma once

#include "assets/asset_pack.hpp"
#include "game/objects.hpp"
#include "game/player.hpp"

namespace gd::game {

// Back to what the player was doing, as when the yo-yo comes back.
void end_attack(Player &player);

// Throws it, if it is not out already; the player attacks until it is back.
void throw_yoyo(Player &player, Objects &objects);

// Advances one frame, after the player and before the other objects.
void step_yoyo(Player &player, Objects &objects, const assets::AssetPack &pack, View view = {});

} // namespace gd::game
