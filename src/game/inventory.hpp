#pragma once

#include <cstdint>

// What the player carries, and what has happened so far: both outlast areas and rooms
// (decision 19). Items join them with the behaviour that uses them.
namespace gd::game {

inline constexpr int kEnergyPerLevel = 16;
inline constexpr int kStartEnergyLevels = 2;
inline constexpr int kStartEnergy = kStartEnergyLevels * kEnergyPerLevel;
inline constexpr int kStartLives = 3;

// The pairs of shoes that can be worn, and the weapon of B that the diving suit puts in his hands.
inline constexpr int kPlainShoes = 0;
inline constexpr int kHyperShoes = 1;   // Faster walking and climbing, except in water.
inline constexpr int kJumpingShoes = 2; // Higher jumps.
inline constexpr int kDivingWeapon = 3;

// Bits of the equipment taken in the rooms.
inline constexpr std::uint8_t kHelmet = 0x01; // Traps and the like bounce off.
inline constexpr std::uint8_t kCoat = 0x02;   // Nothing that falls from above hurts.
inline constexpr std::uint8_t kHyperShoesTaken = 0x04;
inline constexpr std::uint8_t kJumpingShoesTaken = 0x08;
inline constexpr std::uint8_t kVest = 0x10; // Halves what hurts.

struct Inventory {
    int energy = kStartEnergy;
    int energy_levels = kStartEnergyLevels; // Of the energy the player can hold.
    int lives = kStartLives;

    int weapon = 0;     // What B throws: 0 the yo-yo, 1 the slingshot, 2 the boomerang, 3 see above.
    int sub_weapon = 0; // What Up and B throw: 0 nothing, 1 bombs, 2 fire.
    int keys = 0;
    int max_keys = 0;
    int ammo_1 = 0; // Two stocks of ammunition; which weapon takes which is not known yet.
    int max_ammo_1 = 0;
    int ammo_2 = 0;
    int max_ammo_2 = 0;
    int shoes = kPlainShoes; // Which pair is worn.
    int slingshot_shots = 0;
    bool has_slingshot = false; // What the rare prize gives.
    bool has_boomerang = false; // Enemies of type 26 take it away.

    // What has been taken in the rooms, a bit for each thing.
    std::uint8_t tools = 0;       // The ladder is bit 5, the key holder bit 4.
    std::uint8_t equipment = 0;
    std::uint8_t key_holders = 0;
    std::uint8_t bomb_boxes = 0;
    std::uint8_t fire_boxes = 0;
    std::uint8_t locator = 0;
    std::uint8_t rescued = 0;   // Goonies freed, a bit for each.
    bool healer_hit = false;    // Hit once, the healer heals from then on.
    std::uint8_t lives_had = 0; // Rooms that give a life once.

    [[nodiscard]] int max_energy() const { return energy_levels * kEnergyPerLevel; }

    friend bool operator==(const Inventory &, const Inventory &) = default;
};

// Counters that choose what a pick-up gives.
struct Progress {
    int prize_countdown = 30; // Pick-ups left before the rare one.
    int prize_cycle = 0;      // Pick-ups since the last heart.
    bool warned = false;      // Told that the energy is low.

    friend bool operator==(const Progress &, const Progress &) = default;
};

} // namespace gd::game
