#pragma once

#include "assets/asset_pack.hpp"
#include "game/inventory.hpp"
#include "game/objects.hpp"

#include <cstddef>
#include <limits>
#include <optional>
#include <span>

namespace gd::game {

// Something an enemy makes: in a given slot, or in the last free one of the intruders'.
inline constexpr std::size_t kAnySlot = std::numeric_limits<std::size_t>::max();

struct Made {
    Object object;
    std::size_t slot = kAnySlot;
    std::optional<Object> second{}; // Another, when two are made at once.
    std::size_t second_slot = kAnySlot;
};

// What an enemy needs to know about the world around it.
struct Surroundings {
    std::size_t slot;
    std::span<const Object> slots; // All of them, as they were before this one acts.
    const assets::AssetPack &pack;
    const assets::Area &area;
    int camera;   // World column of the left edge of the screen, whole pixels.
    int player_x; // Column and row of the player on screen.
    int player_y;
    Clock clock;
    const Inventory &inventory;
    Progress &progress;
    bool water; // The player moves in it.
    Sounds &sounds;
    bool blast; // A bomb of the player is going off.
    View view{}; // What is in sight beyond the screen's sides.
};

// What a pick-up holds, in the original's numbers; it keeps it where a shooter keeps its own.
enum class Gift : std::uint8_t { Ammo1, Ammo2, Energy, Keys, Slingshot };

// A thief of type 26 makes off, towards the player's side.
void send_off(Object &thief, const assets::AssetPack &pack, int player_column, View view = {});

// Types whose behaviour is done. The others stand where they appear.
[[nodiscard]] bool has_behaviour(ObjectType type);

// One frame of an enemy's own behaviour: before it is scrolled with the camera.
// It may make another object, such as a shot.
[[nodiscard]] std::optional<Made> step_enemy(Object &enemy, const Surroundings &world);

} // namespace gd::game
