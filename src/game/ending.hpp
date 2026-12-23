#pragma once

#include "assets/asset_pack.hpp"
#include "core/input_frame.hpp"
#include "game/animation.hpp"
#include "game/typewriter.hpp"

#include <cstdint>

// The ending: the news is told while the last of the Fratellis is taken away, then the last words
// stay until Start.
namespace gd::game {

struct Ending {
    enum class Stage : std::uint8_t { Told, Last, Leave };
    Stage stage = Stage::Told;
    Typewriter typing{.page = assets::kEndingPage};
    // Who walks to the van.
    bool walking = true;
    int x = 0xF0;
    int y = 0x6C;
    AnimationState walk{};
};

[[nodiscard]] Ending begin_ending();

// One frame. `frame` is the game's counter, `pressed` the buttons that went down.
void step_ending(Ending &ending, const assets::AssetPack &pack, std::uint8_t frame,
                 InputFrame pressed);

} // namespace gd::game
