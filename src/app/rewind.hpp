#pragma once

#include "rewindfx/history.hpp"
#include "save/save_state.hpp"

#include <cstddef>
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
    // Whether the last step back reached the first frame kept. The game then goes on, though the
    // key is still held, until it is let go (release) and pressed again.
    [[nodiscard]] bool spent() const { return spent_; }
    void release() { spent_ = false; }
    void clear() { frames_.clear(); }
    [[nodiscard]] std::size_t size() const { return frames_.size(); }

private:
    rewindfx::History<save::Snapshot> frames_{kFrames, kSpeed};
    bool spent_ = false;
};

} // namespace gd
