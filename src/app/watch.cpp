#include "app/watch.hpp"

namespace gd {

Watch::News Watch::look(const game::GameState *state) {
    News news;
    if (state == nullptr) {
        reset();
        return news;
    }
    // Nothing but a hit takes energy away.
    news.hit = energy_ && state->inventory.energy < *energy_;
    energy_ = state->inventory.energy;
    // An area counts once it can be seen; the first one of a game is where the game began.
    if (state->loading == 0 && !state->door && !state->death) {
        news.new_area = area_ && *area_ != state->area;
        area_ = state->area;
    }
    return news;
}

void Watch::reset() {
    energy_.reset();
    area_.reset();
}

} // namespace gd
