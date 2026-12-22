#pragma once

// What the player carries, and what has happened so far: both outlast areas and rooms
// (decision 19). Items join them with the behaviour that uses them.
namespace gd::game {

inline constexpr int kEnergyPerLevel = 16;
inline constexpr int kStartEnergyLevels = 2;
inline constexpr int kStartEnergy = kStartEnergyLevels * kEnergyPerLevel;
inline constexpr int kStartLives = 3;

struct Inventory {
    int energy = kStartEnergy;
    int energy_levels = kStartEnergyLevels; // Of the energy the player can hold.
    int lives = kStartLives;

    int weapon = 0;     // What B throws: 0 the yo-yo (the others are not made yet).
    int sub_weapon = 0; // What Up and B throw: 0 nothing, 1 bombs, 2 fire.
    int keys = 0;
    int max_keys = 0;
    int ammo_1 = 0; // Two stocks of ammunition; which weapon takes which is not known yet.
    int max_ammo_1 = 0;
    int ammo_2 = 0;
    int max_ammo_2 = 0;
    int special_uses = 0;      // Of what the rare prize gives,
    bool has_special = false;  // and whether there is any.
    bool guarded_item = false; // Something enemies of type 26 take away; which item, not known.

    [[nodiscard]] int max_energy() const { return energy_levels * kEnergyPerLevel; }

    friend bool operator==(const Inventory &, const Inventory &) = default;
};

// Counters that choose what a pick-up gives.
struct Progress {
    int prize_countdown = 30; // Pick-ups left before the rare one.
    int prize_cycle = 0;      // Pick-ups since the last heart.

    friend bool operator==(const Progress &, const Progress &) = default;
};

} // namespace gd::game
