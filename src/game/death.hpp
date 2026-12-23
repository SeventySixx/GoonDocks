#pragma once

#include "assets/asset_pack.hpp"
#include "game/state.hpp"

// Losing a life, as the original does it: the player drops to the ground and lies there, the
// screen goes black, and he comes back at a fixed place of the area. After the last life the game
// is over until Start is pressed.
namespace gd::game {

// "GAME START" stands this long, after a few frames of black, before the game goes on.
inline constexpr int kGameStartFrames = 86;
inline constexpr int kGameStartShown = 80;

// Begins when the energy is gone or the player has fallen out of the screen.
void start_death(GameState &state, bool fell_out);

// One frame of it. `state.death` must hold one.
void step_death(GameState &state, const assets::AssetPack &pack, InputFrame pressed);

} // namespace gd::game
