#pragma once

#include "assets/asset_pack.hpp"
#include "game/objects.hpp"
#include "game/player.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>

// How the areas and the first-person rooms of the world are connected. Water is not covered yet.
namespace gd::game {

// What a player loaded into an area moves in, when the camera is at a world column.
[[nodiscard]] Medium medium_at(const assets::Area &area, int camera);

// Takes a player who climbed or dived out of an area into the one above or below. Areas are
// stacked by their number, and ladders have one detour through layer 2. Returns the index of the
// new area in the pack, or nothing, leaving the player alone, when there is no area there.
[[nodiscard]] std::optional<std::size_t> cross_area(const assets::AssetPack &pack, std::size_t area,
                                                    AreaExit exit, Player &player);

// The door of an area with a room behind it; none for a room the area has no door to.
[[nodiscard]] const assets::Door *door_of(const assets::AssetPack &pack, std::size_t area,
                                          std::uint8_t room);

// A door of an area at about a world column, or none.
[[nodiscard]] const assets::Door *door_near(const assets::AssetPack &pack, std::size_t area,
                                            int column);

// The room behind the door the player stands at, if any and if it is not locked.
[[nodiscard]] std::optional<std::uint8_t> find_door(const assets::AssetPack &pack, std::size_t area,
                                                    const Player &player, const Objects &objects);

// Whether a door of the area the objects belong to can be gone through.
[[nodiscard]] bool is_open(const assets::Door &door, const Objects &objects);

// A bomb or a flame going off next to a locked door opens it. `camera` is in pixels, `frame` is
// the original's frame counter: it looks on every other one.
void open_doors(Objects &objects, const assets::AssetPack &pack, std::size_t area, int camera,
                std::uint8_t frame);

[[nodiscard]] const assets::RoomView *find_view(const assets::AssetPack &pack,
                                                std::uint8_t character);

struct Arrival {
    std::size_t area = 0; // Index in the pack.
    Player player;
};

// A player standing at a world column and row of an area, with the camera as the original puts it.
[[nodiscard]] Player arrive(const assets::Area &area, int column, int row);

// Where the player stands after leaving a room through an exit to the world.
[[nodiscard]] std::optional<Arrival> leave_room(const assets::AssetPack &pack,
                                                const assets::Exit &exit);

} // namespace gd::game
