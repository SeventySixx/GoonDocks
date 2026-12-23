#pragma once

#include "assets/asset_pack.hpp"
#include "game/animation.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

// The finale, played in the room where Annie is locked up: the doors open, she speaks and moves,
// and somebody cheers. The ending follows (game/ending.hpp).
namespace gd::game {

struct Finale {
    enum class Stage : std::uint8_t { Doors, Annie, Cheer, Over };
    Stage stage = Stage::Doors;
    int frame = 0; // In the stage.
    int doors = 0; // Steps of the doors that have opened: assets::Finale::doors.
    // Annie's moves.
    std::size_t next = 0; // Of the twinkles.
    int delay = 0;
    bool starred = false; // The star has been let go.
    bool star = false;    // It is in sight,
    int star_frames = 0;  // this long.
    std::array<assets::TwinkleSprite, 2> sprites{};
    AnimationState bird{};
    bool watcher = false; // Who comes to see at the end.
};

// What a frame of the finale asks of the room.
struct FinaleStep {
    bool enter = false; // Annie's view is to be shown.
    int message = -1;   // Something is to be said.
    bool cheer = false; // Somebody cheers.
};

[[nodiscard]] FinaleStep step_finale(Finale &finale, const assets::AssetPack &pack);

} // namespace gd::game
