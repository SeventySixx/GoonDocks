#pragma once

#include "assets/asset_pack.hpp"
#include "core/input_frame.hpp"

#include <cstdint>

// Player movement, matching the original frame by frame (tests/replay). Positions and speeds are
// 8.8 fixed point pixels. Not covered yet: water, damage, weapons, items, objects, doors.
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

// Animation numbers of the original, as found in the asset pack.
enum class PlayerAnimation : std::uint8_t {
    Stand = 0,
    Walk = 1,
    Jump = 2,
    Crouch = 3,
    Climb = 4,
    LadderStep = 7,
};

// The edge of the area a player has climbed past.
enum class AreaExit : std::uint8_t { None, Above, Below };

struct AnimationState {
    PlayerAnimation id = PlayerAnimation::Stand;
    int pose = 0;        // Next pose to show.
    int delay = 0;       // Frames before showing it.
    bool frozen = false; // Keeps the current pose.
    std::uint8_t sprite = 0;

    friend bool operator==(const AnimationState &, const AnimationState &) = default;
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
    bool facing_left = false;
    AnimationState animation{};

    friend bool operator==(const Player &, const Player &) = default;
};

// Advances one frame. `pressed` holds the buttons that went down on this frame. Requires a valid
// pack and one of its areas. When the result is not None, the player has left the area: see
// game/world.hpp.
[[nodiscard]] AreaExit step_player(Player &player, const assets::AssetPack &pack,
                                   const assets::Area &area, InputFrame held, InputFrame pressed);

} // namespace gd::game
