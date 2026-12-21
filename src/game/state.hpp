#pragma once

#include "assets/asset_pack.hpp"
#include "core/input_frame.hpp"
#include "game/inventory.hpp"
#include "game/objects.hpp"
#include "game/player.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>

// The whole game at one frame, grouped by how long it lasts (decision 19), and the step that
// advances it: moving, doors and rooms, going from area to area, objects and damage.
namespace gd::game {

// A stay in a first-person room.
struct Visit {
    std::uint8_t room = 0;
    std::uint8_t character = 0; // Of the view being looked at.
    bool choosing_way = false;
    int frames = 0; // Spent in the room.
};

struct GameState {
    Player player;
    Objects objects; // Of the area: loaded again with each one.
    Inventory inventory;
    Progress progress;
    Clock clock;
    std::size_t area = 0; // Index in the pack.
    std::optional<Visit> visit;
    InputFrame previous; // Buttons held on the last frame.
    bool up_used = false;
};

enum class StepResult : std::uint8_t {
    Playing,
    Lost, // No energy left, or out of the screen. Dying is not implemented.
};

// Loads the objects of the area the player has just appeared in, and picks the standing sprite, so
// that there is one to draw at once. The pack must be valid, the area one of its own.
void enter_area(GameState &state, const assets::AssetPack &pack);

// Advances one frame.
[[nodiscard]] StepResult step(GameState &state, const assets::AssetPack &pack, InputFrame input);

} // namespace gd::game
