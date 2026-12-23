#pragma once

#include "assets/asset_pack.hpp"
#include "game/state.hpp"

#include <cstddef>
#include <cstdint>

// The demo of play: the game itself, from a set place, with recorded buttons.
namespace gd::game {

struct DemoRun {
    std::size_t demo = 0;
    std::size_t next = 0;     // The press to take once this one is over,
    int left = 0;             // the frames this one still lasts,
    std::uint8_t buttons = 0; // and what it holds.
    int frames = 0;           // Played.
    int loading = 0;          // Frames the original spends loading an area, dark.
    bool over = false;
};

// Sets the state up as the demo starts. False if the pack has no such demo or no place for it.
[[nodiscard]] bool start_demo(GameState &state, DemoRun &run, const assets::AssetPack &pack,
                              std::size_t demo);

// One frame of it. Nothing happens once it is over.
void step_demo(GameState &state, DemoRun &run, const assets::AssetPack &pack);

} // namespace gd::game
