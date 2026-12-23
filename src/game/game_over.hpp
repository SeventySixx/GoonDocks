#pragma once

#include "assets/asset_pack.hpp"
#include "core/input_frame.hpp"
#include "game/inventory.hpp"
#include "game/password.hpp"
#include "game/typewriter.hpp"

#include <cstdint>

// What follows the last life: the question whether to go on, and the password for later.
namespace gd::game {

struct GameOver {
    enum class Stage : std::uint8_t {
        Question, // Being typed.
        Waiting,  // For Start, to go on, or Select, for the password.
        Luck,     // Being typed; Start skips it.
        Telling,  // The password, being typed.
        Shown,    // Select leaves for the title.
        Continue,
        Leave,
    };
    Stage stage = Stage::Question;
    Typewriter typing{.page = assets::kQuestionPage};
    Password password{};
};

// One frame. `pressed` holds the buttons that went down on it; the seed scrambles the password.
void step_game_over(GameOver &over, const assets::Story &story, const Inventory &inventory,
                    std::uint8_t seed, InputFrame pressed);

} // namespace gd::game
