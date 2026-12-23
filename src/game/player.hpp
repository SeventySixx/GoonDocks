#pragma once

#include "assets/asset_pack.hpp"
#include "core/input_frame.hpp"
#include "game/animation.hpp"
#include "game/inventory.hpp"
#include "game/objects.hpp"

#include <cstdint>

// Player movement, matching the original frame by frame (tests/replay). Positions and speeds are
// 8.8 fixed point pixels. Not covered yet: other weapons, items, doors.
namespace gd::game {

inline constexpr int kSubpixels = 256;

enum class PlayerState : std::uint8_t {
    // The order matters: states from Climbing on do not need ground under the player.
    Standing,
    Walking,
    Jumping,
    Crouching,
    Falling,
    Hurt,      // Knocked back by an enemy.
    Attacking, // While the yo-yo is out; see `previous`.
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

// The edge of the area a player has climbed past.
enum class AreaExit : std::uint8_t { None, Above, Below };

struct Player {
    // The camera is part of the simulation: where it stops at the ends of an area changes the
    // player's sub-pixel position.
    int camera = 0;       // World column of the left edge of the screen.
    int x = 0;            // Column on screen.
    int y = 0;            // Row on screen.
    int speed_x = 0;      // Positive to the right. Applied on the frame after it is chosen.
    int speed_y = 0;      // Positive upwards.
    int timer = 0;        // Frames left of a ladder step, a stage of a dive or a knockback.
    int safety = 0;       // Frames during which nothing can hurt again.
    int blink = 0;        // Changes the colours of the sprite while safe.
    int attack_timer = 0; // Frames left of an attack that ends by itself (the flame); 0: not one.
    // Frames of attacks in water until one is cut short: the original counts them in a byte that
    // the yo-yo does not set, so every 256th such frame ends the attack under way.
    std::uint8_t water_attack_count = 0;
    int stroke_delay = 0; // Frames between swimming poses, 8.8: each stroke lasts longer.
    PlayerState state = PlayerState::Standing;
    PlayerState previous = PlayerState::Standing; // What an attacking player was doing.
    bool facing_left = false;
    Medium medium = Medium::Dry;
    AnimationState animation{};

    // What moving and being touched go by.
    [[nodiscard]] PlayerState stance() const {
        return state == PlayerState::Attacking ? previous : state;
    }

    friend bool operator==(const Player &, const Player &) = default;
};

// Advances one frame. `pressed` holds the buttons that went down on this frame. Requires a valid
// pack and one of its areas. When the result is not None, the player has left the area: see
// game/world.hpp.
// The objects of the area can be stood on, and are told so.
[[nodiscard]] AreaExit step_player(Player &player, const assets::AssetPack &pack,
                                   const assets::Area &area, Objects &objects, InputFrame held,
                                   InputFrame pressed, Inventory *inventory = nullptr);

} // namespace gd::game
