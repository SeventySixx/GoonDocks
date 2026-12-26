#pragma once

#include "save/save_state.hpp"

#include <cstddef>
#include <deque>
#include <optional>

namespace gd {

// The last seconds of a game, one snapshot a frame, to go back through. Kept in memory only.
class Rewind {
public:
    static constexpr std::size_t kFrames = 600; // Ten seconds.
    static constexpr int kSpeed = 2;            // Frames gone back at each step.

    // Keeps the game as it is. A paused or loading game is not kept: nothing happens in it, and
    // going back passes over it.
    void record(const save::Snapshot &snapshot);
    // The game a step earlier, which is then forgotten; nothing when there is no more.
    [[nodiscard]] std::optional<save::Snapshot> back();
    void clear() { frames_.clear(); }
    [[nodiscard]] std::size_t size() const { return frames_.size(); }

private:
    std::deque<save::Snapshot> frames_;
};

} // namespace gd
