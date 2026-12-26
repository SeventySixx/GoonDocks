#include "app/rewind.hpp"

#include <utility>

namespace gd {

void Rewind::record(const save::Snapshot &snapshot) {
    if (snapshot.game.frozen || snapshot.game.pause || snapshot.game.loading > 0) {
        return;
    }
    if (frames_.size() == kFrames) {
        frames_.pop_front();
    }
    frames_.push_back(snapshot);
}

std::optional<save::Snapshot> Rewind::back() {
    std::optional<save::Snapshot> earlier;
    for (int i = 0; i < kSpeed && !frames_.empty(); ++i) {
        earlier = std::move(frames_.back());
        frames_.pop_back();
    }
    return earlier;
}

} // namespace gd
