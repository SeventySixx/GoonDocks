#pragma once

#include "assets/asset_pack.hpp"
#include "core/input_frame.hpp"

#include <cstdint>

// Player movement, matching the original frame by frame (tests/replay). Positions and speeds are
// 8.8 fixed point pixels. Not covered yet: damage, weapons, items, objects, doors.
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
    // In water only.
    Swimming, // After a stroke.
    Sinking,
    Diving,   // Going through a gap in the floor or in the ceiling, to another area.
    Loading,  // Waiting there before coming out of the gap,
    Emerging, // and coming out of it.
};

// What the player moves in. The original decides it when it loads an area, from the theme in view,
// and keeps it until the next load.
enum class Medium : std::uint8_t { Dry, Ice, Water };

// Animation numbers of the original, as found in the asset pack.
enum class PlayerAnimation : std::uint8_t {
    Stand = 0,
    Walk = 1,
    Jump = 2,
    Crouch = 3,
    Climb = 4,
    LadderStep = 7,
    Wade = 9,    // Walking in water.
    Float = 22,  // Standing in water.
    Stroke = 49, // Swimming, sinking and diving.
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
    int camera = 0;       // World column of the left edge of the screen.
    int x = 0;            // Column on screen.
    int y = 0;            // Row on screen.
    int speed_x = 0;      // Positive to the right. Applied on the frame after it is chosen.
    int speed_y = 0;      // Positive upwards.
    int timer = 0;        // Frames left of a ladder step or of a stage of a dive.
    int stroke_delay = 0; // Frames between swimming poses, 8.8: each stroke lasts longer.
    PlayerState state = PlayerState::Standing;
    bool facing_left = false;
    Medium medium = Medium::Dry;
    AnimationState animation{};

    friend bool operator==(const Player &, const Player &) = default;
};

// Advances one frame. `pressed` holds the buttons that went down on this frame. Requires a valid
// pack and one of its areas. When the result is not None, the player has left the area: see
// game/world.hpp.
[[nodiscard]] AreaExit step_player(Player &player, const assets::AssetPack &pack,
                                   const assets::Area &area, InputFrame held, InputFrame pressed);

} // namespace gd::game
