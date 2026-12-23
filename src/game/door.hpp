#pragma once

#include "game/objects.hpp"

#include <cstdint>

// Going through a door: it opens, the player goes in or comes out, and it closes again.
namespace gd::game {

struct DoorScene {
    bool out = false;         // Coming out of a room.
    int frame = 0;            // Since the door was asked for.
    std::uint8_t room = 0;    // The one behind it, when going in.
    int x = 0;                // Left edge of the door, in world pixels,
    int y = 0;                // and its top, in screen pixels.
    Clock loaded{};           // When the original loads the area, coming out.
};

// What of a door scene is on the screen.
struct DoorView {
    bool blank = false;    // The screen is dark.
    bool player = false;   // The player is in sight.
    int block = -1;        // Block of the theme drawn over the door, or none yet.
    bool sound = false;    // The door starts to move on this frame: its sound.
    bool done = false;     // The scene is over.
};

[[nodiscard]] DoorView door_view(const DoorScene &scene);

} // namespace gd::game
