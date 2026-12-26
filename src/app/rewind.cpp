#include "app/rewind.hpp"

namespace gd {

void Rewind::record(const save::Snapshot &snapshot) {
    if (snapshot.game.frozen || snapshot.game.pause || snapshot.game.loading > 0) {
        return;
    }
    frames_.record(snapshot);
}

} // namespace gd
