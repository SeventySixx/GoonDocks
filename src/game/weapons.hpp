#pragma once

#include "assets/asset_pack.hpp"
#include "game/inventory.hpp"
#include "game/objects.hpp"
#include "game/player.hpp"

// The sub-weapons thrown with Up and B: bombs and flames (slots 3 and 4 of the original).
namespace gd::game {

// Throws the sub-weapon the player has chosen, if there is one, a free slot and ammunition.
void throw_arm(Player &player, Objects &objects, Inventory &inventory);

// Advances one frame, after the yo-yo. `shift` is how far the camera moved on this frame: what
// is on screen moves the other way. The player is hurt by a bomb or a flame that is going off.
void step_arms(Player &player, Objects &objects, Inventory &inventory,
               const assets::AssetPack &pack, const assets::Area &area, int shift);

} // namespace gd::game
