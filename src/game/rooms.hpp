#pragma once

#include "assets/asset_pack.hpp"
#include "core/input_frame.hpp"
#include "game/inventory.hpp"

#include <cstddef>
#include <cstdint>
#include <span>

// What goes on in a first-person room: the menu of commands, taking what is there, and the text
// that is typed out. Leaving a room belongs to the world (state.cpp).
namespace gd::game {

enum class Command : int { Go, Hit, Take, Tools };
inline constexpr int kCommands = 4;

// A stay in a first-person room.
struct Visit {
    std::uint8_t room = 0;
    std::uint8_t character = 0; // Of the view being looked at.
    bool choosing_way = false;  // GO has been chosen.
    int frames = 0;             // Spent in the room.
    int command = 0;            // Where the menu's cursor is.
    int message = -1;           // Being shown, or none.
    int typed = 0;              // Its bytes gone through: one past the end when it is all out.
    int wait = 0;               // Frames since the last one.

    [[nodiscard]] bool typing(const assets::AssetPack &pack) const;
    // What is on screen of the message.
    [[nodiscard]] std::span<const std::uint8_t> text(const assets::AssetPack &pack) const;
};

// Whether the view has something the player can still take.
[[nodiscard]] bool can_take(const assets::RoomView &view, const Inventory &inventory);

// Starts looking at a view: the menu starts over, and whoever is there speaks.
void look_at(Visit &visit, const assets::AssetPack &pack, const Inventory &inventory,
             std::uint8_t character);

// One frame in the room, except for the ways out once GO is chosen.
void step_room(Visit &visit, const assets::AssetPack &pack, Inventory &inventory,
               InputFrame pressed);

} // namespace gd::game
