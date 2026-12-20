#include "game/animation.hpp"

#include <cstddef>

namespace gd::game {

void start_animation(AnimationState &state, AnimationId id) {
    state = {.id = id, .sprite = state.sprite};
}

void advance_animation(AnimationState &state, const assets::AssetPack &pack) {
    if (state.frozen) {
        return;
    }
    if (state.delay > 0) {
        --state.delay;
        return;
    }
    for (const assets::Animation &animation : pack.animations) {
        if (animation.id == static_cast<std::uint8_t>(state.id)) {
            if (state.pose >= static_cast<int>(animation.sprites.size())) {
                state.pose = 0;
            }
            state.sprite = animation.sprites[static_cast<std::size_t>(state.pose)];
            state.delay = animation.duration;
            state.frozen = animation.holds;
            ++state.pose;
            return;
        }
    }
}

} // namespace gd::game
