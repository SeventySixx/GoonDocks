#pragma once

#include "assets/asset_pack.hpp"

#include <cstdint>

// The original's animations, shared by the player and the objects.
namespace gd::game {

// Animation numbers of the original, as found in the asset pack.
enum class AnimationId : std::uint8_t {
    Stand = 0,
    Walk = 1,
    Jump = 2,
    Crouch = 3,
    Climb = 4,
    Attack = 5,
    CrouchAttack = 6,
    LadderStep = 7,
    Wade = 9, // Walking in water.
    YoyoOut = 10,
    YoyoBack = 11,
    Platform = 12, // A moving platform.
    Dying = 13,    // An enemy.
    Float = 22,    // Standing in water.
    Stroke = 49,   // Swimming, sinking and diving.
    Fall = 72,     // Dying: falling,
    Lie = 73,      // then on the ground.
    FallInWater = 74,
    LieInWater = 75,
};

struct AnimationState {
    AnimationId id = AnimationId::Stand;
    int pose = 0;        // Next pose to show.
    int delay = 0;       // Frames before showing it.
    bool frozen = false; // Keeps the current pose.
    std::uint8_t sprite = 0;

    friend bool operator==(const AnimationState &, const AnimationState &) = default;
};

// Restarts an animation: its first pose shows at the next advance.
void start_animation(AnimationState &state, AnimationId id);

// Once a frame.
void advance_animation(AnimationState &state, const assets::AssetPack &pack);

} // namespace gd::game
