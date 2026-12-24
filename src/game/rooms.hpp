#pragma once

#include "assets/asset_pack.hpp"
#include "core/input_frame.hpp"
#include "game/finale.hpp"
#include "game/inventory.hpp"
#include "game/sounds.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

// What goes on in a first-person room: the menu of commands, what they find and take, and the text
// that is typed out. Leaving a room belongs to the world (state.cpp).
namespace gd::game {

enum class Command : int { Go, Hit, Take, Tools };
inline constexpr int kCommands = 4;

// The tools, in the order of their menu: four on its first page and three on the second.
enum class Tool : int { Candle, Hammer, Ladder, Key, Glasses, Transceiver, DivingSuit };
inline constexpr int kToolsPerPage = 4;

// A stay in a first-person room.
struct Visit {
    enum class Mode : std::uint8_t { Menu, Way, Hit, Tools, Take, Use };
    // What a key would open.
    enum class Locked : std::uint8_t { Nothing, Prisoner, Thing };

    std::uint8_t room = 0;
    std::uint8_t character = 0; // Of the view being looked at.
    Mode mode = Mode::Menu;     // Way: GO has been chosen,
    int asked = 0;              // so many frames ago.
    int frames = 0;             // Spent in the room.
    int changing = 0;           // Frames until this view, just chosen, is on screen.
    int command = 0;            // Where the menu's cursor is.
    int message = -1;           // Being shown, or none.
    int typed = 0;              // Its bytes gone through: one past the end when it is all out.
    int wait = 0;               // Frames since the last one.

    // The view as it has become. All of it starts over when the view is left.
    bool has_item = false; // Something is in sight to be taken,
    bool found_again = false; // even if the player has it already.
    std::uint8_t item = 0;
    std::uint8_t item_sprite = 0;
    std::uint8_t occupant_sprite = 0;
    std::uint8_t flags = 0; // Of RoomView, less what has been found.
    Locked locked = Locked::Nothing;
    bool lit = false;          // By the candle.
    int secret = -1;           // The kind of secret found, or -1.
    std::uint8_t ladder_spot = 0;   // Where a ladder can go (assets::kLadder...).
    std::uint8_t ladder = 0;        // Where one has been put.
    bool up_open = false;           // A way up has been opened.
    bool diving = false;            // Leaving through the pool.
    int patch = -1;                 // Drawn over the view, or -1,
    int patch_place = 0;            // at one of four places.
    int hits = 0;                   // On whoever takes five.
    bool hammer = false;            // The next hit is with it.

    int tool_page = 0;
    int tool_slot = 0;
    int cursor_x = 0; // Of HIT.
    int cursor_y = 0;
    std::optional<Finale> finale{}; // Nothing answers while it plays.
    int tune = 0;                   // Which of the two tunes of the rooms plays: 1, 2 or none.
    Sounds sounds{};

    [[nodiscard]] bool typing(const assets::AssetPack &pack) const;
    // What is on screen of the message.
    [[nodiscard]] std::span<const std::uint8_t> text(const assets::AssetPack &pack) const;
};

// Whether something is in sight that the player can still take.
[[nodiscard]] bool can_take(const Visit &visit, const Inventory &inventory);

// Starts looking at a view: the menu starts over, and whoever is there speaks.
void look_at(Visit &visit, const assets::AssetPack &pack, Inventory &inventory,
             std::uint8_t character);

// One frame in the room, except for the ways out once GO is chosen.
void step_room(Visit &visit, const assets::AssetPack &pack, Inventory &inventory, InputFrame held,
               InputFrame pressed);

// The number of the sound the room's music is, or 0 for none.
[[nodiscard]] std::uint8_t room_tune(const Visit &visit);

} // namespace gd::game
