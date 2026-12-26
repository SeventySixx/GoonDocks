#pragma once

#include "game/state.hpp"

#include <cstddef>
#include <optional>

namespace gd {

// What happens in a game under way that the program around it answers to.
class Watch {
public:
    struct News {
        bool hit = false;      // The player has lost energy.
        bool new_area = false; // Another area is on screen, loaded and to be seen.
    };

    // Looks at the game after a step; null when there is none.
    [[nodiscard]] News look(const game::GameState *state);
    // What is seen next is not compared with what was: the game has been changed from outside.
    void reset();

private:
    std::optional<int> energy_;
    std::optional<std::size_t> area_;
};

} // namespace gd
