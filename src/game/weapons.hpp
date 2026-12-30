#pragma once

#include "assets/asset_pack.hpp"
#include "core/input_frame.hpp"
#include "game/inventory.hpp"
#include "game/objects.hpp"
#include "game/player.hpp"

// What the player throws: the weapons of B (the yo-yo, see yoyo.hpp, the slingshot and the
// boomerang) and those of Up and B (bombs and flames).
namespace gd::game {

// Throws the sub-weapon the player has chosen, if there is one, a free slot and ammunition.
void throw_arm(Player &player, Objects &objects, Inventory &inventory);

// Uses the weapon of B the player has chosen, if there is room for it. The directions held aim
// the boomerang.
void throw_weapon(Player &player, Objects &objects, Inventory &inventory, InputFrame held);

// Advances one frame, after the yo-yo. `shift` is how far the camera moved on this frame: what
// is on screen moves the other way. The player is hurt by a bomb or a flame that is going off.
// `frame` is the original's frame counter.
void step_arms(Player &player, Objects &objects, Inventory &inventory,
               const assets::AssetPack &pack, const assets::Area &area, int shift,
               std::uint8_t frame, View view = {});

} // namespace gd::game
