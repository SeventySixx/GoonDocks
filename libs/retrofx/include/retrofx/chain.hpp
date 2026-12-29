#pragma once

#include <array>
#include <span>
#include <string>
#include <string_view>
#include <vector>

// The filters there are and the order and settings a player gives them. No SDL here: a game's
// settings and menus need only this.
namespace retrofx {

inline constexpr int kMaxParameters = 8;

struct Parameter {
    const char *id;
    const char *name; // For the player.
    float lowest;
    float highest;
    float step;
    float preset; // Its value until changed.
    std::span<const char *const> names{}; // Of its values, from the lowest up; or none.
};

struct Effect {
    const char *id; // Kept in saved settings.
    const char *name;
    std::span<const Parameter> parameters;
    int scale;   // The pass makes a picture this many times the game's screen; 0: as shown.
    bool linear; // The pass reads its input with bilinear filtering.
    // Stays at the head of the chain, in the order of effects(): it cannot be moved.
    bool fixed = false;
    // Filters of the same group are alternatives: at most one of them is on.
    const char *group = nullptr;
};

// Every filter, in the order a new chain lists them.
[[nodiscard]] std::span<const Effect> effects();

struct Item {
    int effect = 0; // Index into effects().
    bool enabled = false;
    std::array<float, kMaxParameters> values{};

    friend bool operator==(const Item &, const Item &) = default;
};

// Every filter once, in the order they are applied, each on or off.
class Chain {
public:
    Chain();

    [[nodiscard]] const std::vector<Item> &items() const { return items_; }
    [[nodiscard]] bool active() const; // Whether any is on.

    void toggle(int position); // Turning one on turns off the others of its group.
    // Whether a filter can go earlier (-1) or later (+1): not past the ends, and neither a fixed
    // one nor past one.
    [[nodiscard]] bool can_move(int position, int by) const;
    // Moves it so. False if it cannot.
    [[nodiscard]] bool move(int position, int by);
    // Changes a parameter by whole steps, within its limits. False if nothing changed.
    [[nodiscard]] bool adjust(int position, int parameter, int steps);
    void reset(int position); // The filter's parameters, as at first.

    // One line, such as "crt:1:0.03,-8;scanlines:0:0.5,1.2". What a line does not name comes,
    // with its defaults, at the end; the fixed filters are at the head whatever it says.
    [[nodiscard]] std::string write() const;
    [[nodiscard]] static Chain parse(std::string_view text);

    friend bool operator==(const Chain &, const Chain &) = default;

private:
    std::vector<Item> items_;
};

} // namespace retrofx
