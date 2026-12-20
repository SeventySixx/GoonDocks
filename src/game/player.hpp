#pragma once

#include "assets/asset_pack.hpp"
#include "core/input_frame.hpp"

#include <cstdint>

// Player movement, matching the original frame by frame (tests/replay). Positions and speeds are
// 8.8 fixed point pixels. Not covered yet: water, damage, weapons, items, objects, area exits.
namespace gd::game {

inline constexpr int kSubpixels = 256;

enum class PlayerState : std::uint8_t {
    // The order matters: states from Climbing on do not need ground under the player.
    Standing,
    Walking,
    Jumping,
    Crouching,
    Falling,
    Climbing,
    LeavingLadder,
    EnteringLadder,
};

struct Player {
    // The camera is part of the simulation: where it stops at the ends of an area changes the
    // player's sub-pixel position.
    int camera = 0;  // World column of the left edge of the screen.
    int x = 0;       // Column on screen.
    int y = 0;       // Row on screen.
    int speed_x = 0; // Positive to the right. Applied on the frame after it is chosen.
    int speed_y = 0; // Positive upwards.
    int timer = 0;   // Frames left while entering or leaving a ladder.
    PlayerState state = PlayerState::Standing;

    friend bool operator==(const Player &, const Player &) = default;
};

// Advances one frame. `pressed` holds the buttons that went down on this frame. Requires a valid
// pack and one of its areas.
void step_player(Player &player, const assets::AssetPack &pack, const assets::Area &area,
                 InputFrame held, InputFrame pressed);

} // namespace gd::game
