#pragma once

#include "assets/asset_pack.hpp"
#include "game/animation.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

// The things that move in an area, in fixed slots updated in order, as in the original
// (decision 18). Only the moving platforms so far.
namespace gd::game {

inline constexpr std::size_t kSlots = 16; // Slot 0 stands for the player and stays empty.
inline constexpr std::size_t kFirstPlatformSlot = 5;
inline constexpr std::size_t kPlatformSlots = 3;

// The original's numbers.
enum class ObjectType : std::uint8_t {
    None = 0,
    Bobbing = 0x38, // A platform swinging up and down.
    Shuttle = 0x39, // Goes to and fro between walls or the edges of the screen.
    Timed = 0x3A,   // Goes to and fro for a fixed time, with pauses.
    Removed = 0x41, // Frees its slot on the next update.
};

// Positions and speeds are 8.8 fixed point pixels.
struct Object {
    ObjectType type = ObjectType::None;
    std::uint8_t state = 0; // Of its behaviour.
    std::uint8_t entry = 0; // Which record of the area's list it is, counted from 1.
    int x = 0;              // On screen; may be outside it.
    int y = 0;              // Row on screen, whole pixels.
    int base_y = 0;         // The row it will take on the next update, with its fraction.
    int center_y = 0;       // Around which it swings.
    int speed_x = 0;        // Positive to the right.
    int speed_y = 0;        // Positive downwards.
    int timer = 0;
    int direction = 0; // 0 right, 1 left.
    int cooldown = 0;  // Frames during which it cannot be landed on.
    bool ridden = false;
    bool hidden = false; // At the edge of the screen or beyond: cannot be stood on.
    AnimationState animation{};

    friend bool operator==(const Object &, const Object &) = default;
};

struct Objects {
    std::array<Object, kSlots> slots{};
    int first = 0;  // Records of the area's list around the camera: from `first`
    int last = 0;   // up to, not including, `last`.
    int camera = 0; // World column of the screen's left edge at the last update, whole pixels.

    friend bool operator==(const Objects &, const Objects &) = default;
};

// The objects of an area just loaded, with the camera (8.8) where it is.
[[nodiscard]] Objects load_objects(const assets::Area &area, int camera);

// Advances one frame, after the player, with the camera (8.8) where the player left it.
void step_objects(Objects &objects, const assets::AssetPack &pack, const assets::Area &area,
                  int camera);

} // namespace gd::game
