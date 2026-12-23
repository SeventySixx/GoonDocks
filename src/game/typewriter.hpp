#pragma once

#include "assets/asset_pack.hpp"

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

// A page typed a character at a time over a still screen, while whoever tells it moves their mouth.
namespace gd::game {

struct Typewriter {
    std::size_t page = 0;
    std::size_t line = 0;
    std::size_t column = 0;
    int wait = 0;
    std::uint8_t silence = 0; // Frames since the last character that was not a space.
    bool done = false;
    bool struck = false; // A character that is heard was written on this frame.
    std::vector<assets::Cell> cells{}; // What has been written over the screen so far.
};

// Goes on to another page of the same screen.
void start_page(Typewriter &typing, std::size_t page);

// One frame: `talk` is the narrator's mouth and eyes (assets::kTalkStamps, or none), `password`
// what a password line shows.
void step_typing(Typewriter &typing, const assets::Story &story,
                 std::span<const assets::Stamp> talk, std::span<const std::uint8_t> password);

} // namespace gd::game
