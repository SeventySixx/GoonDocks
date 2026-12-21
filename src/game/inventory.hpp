#pragma once

// What the player carries: it outlasts areas and rooms (decision 19). Keys, ammunition and items
// join it with the behaviour that uses them.
namespace gd::game {

inline constexpr int kEnergyPerLevel = 16;
inline constexpr int kStartEnergyLevels = 2;
inline constexpr int kStartEnergy = kStartEnergyLevels * kEnergyPerLevel;

struct Inventory {
    int energy = kStartEnergy;
    int energy_levels = kStartEnergyLevels; // Of the energy the player can hold.

    [[nodiscard]] int max_energy() const { return energy_levels * kEnergyPerLevel; }

    friend bool operator==(const Inventory &, const Inventory &) = default;
};

} // namespace gd::game
