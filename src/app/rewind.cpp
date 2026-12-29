#include "app/rewind.hpp"

namespace gd {

void Rewind::record(const save::Snapshot &snapshot) {
    if (snapshot.game.frozen || snapshot.game.pause || snapshot.game.loading > 0) {
        return;
    }
    frames_.record(snapshot);
}

std::optional<save::Snapshot> Rewind::back() {
    auto earlier = frames_.back();
    spent_ = frames_.size() == 0;
    return earlier;
}

} // namespace gd
