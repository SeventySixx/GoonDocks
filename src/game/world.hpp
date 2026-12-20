#pragma once

#include "assets/asset_pack.hpp"
#include "game/player.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>

// How the areas and the first-person rooms of the world are connected. Water is not covered yet.
namespace gd::game {

// Takes a player who climbed out of an area into the one above or below. Areas are stacked by
// their number, with one detour through layer 2. Returns the index of the new area in the pack,
// or nothing, leaving the player alone, when there is no area there.
[[nodiscard]] std::optional<std::size_t> cross_area(const assets::AssetPack &pack, std::size_t area,
                                                    AreaExit exit, Player &player);

// The room behind the door the player stands at, if any. Every door is open: locks need items.
[[nodiscard]] std::optional<std::uint8_t> find_door(const assets::AssetPack &pack, std::size_t area,
                                                    const Player &player);

[[nodiscard]] const assets::RoomView *find_view(const assets::AssetPack &pack,
                                                std::uint8_t character);

struct Arrival {
    std::size_t area = 0; // Index in the pack.
    Player player;
};

// Where the player stands after leaving a room through an exit to the world.
[[nodiscard]] std::optional<Arrival> leave_room(const assets::AssetPack &pack,
                                                const assets::Exit &exit);

} // namespace gd::game
