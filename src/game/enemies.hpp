#pragma once

#include "assets/asset_pack.hpp"
#include "game/objects.hpp"

#include <cstddef>
#include <optional>

namespace gd::game {

// What an enemy needs to know about the world around it.
struct Surroundings {
    std::size_t slot;
    const assets::AssetPack &pack;
    const assets::Area &area;
    int camera;   // World column of the left edge of the screen, whole pixels.
    int player_x; // Column and row of the player on screen.
    int player_y;
    Clock clock;
};

// Types whose behaviour is done. The others stand where they appear.
[[nodiscard]] bool has_behaviour(ObjectType type);

// One frame of an enemy's own behaviour: before it is scrolled with the camera.
// It may make another object, such as a shot.
[[nodiscard]] std::optional<Object> step_enemy(Object &enemy, const Surroundings &world);

} // namespace gd::game
