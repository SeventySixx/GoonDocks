#include "game/ending.hpp"

namespace gd::game {
namespace {

// 7:D098: a step to the left every fourth frame, and up into the van at its step.
constexpr int kStepMask = 3;
constexpr int kNearVan = 0xA0;
constexpr int kKerb = 0x91;
constexpr int kInside = 0x9E;
constexpr int kGone = 0x8C;
constexpr std::uint8_t kWalkAnimation = 0x26;

void walk(Ending &ending, const assets::AssetPack &pack, std::uint8_t frame) {
    advance_animation(ending.walk, pack);
    if (ending.x < kNearVan && (ending.x == kKerb || ending.x < kInside)) {
        --ending.y;
    }
    if ((frame & kStepMask) == 0 && --ending.x < kGone) {
        ending.walking = false;
    }
}

} // namespace

Ending begin_ending() {
    Ending ending;
    start_animation(ending.walk, static_cast<AnimationId>(kWalkAnimation));
    return ending;
}

void step_ending(Ending &ending, const assets::AssetPack &pack, std::uint8_t frame,
                 InputFrame pressed) {
    switch (ending.stage) {
    case Ending::Stage::Told:
        if (ending.walking) {
            walk(ending, pack, frame);
        }
        step_typing(ending.typing, pack.story, pack.story.narrator_talk, {});
        if (ending.typing.done) {
            ending.stage = Ending::Stage::Last;
        }
        break;
    case Ending::Stage::Last:
        if (pressed.held(Button::Start)) {
            ending.stage = Ending::Stage::Leave;
        }
        break;
    case Ending::Stage::Leave:
        break;
    }
}

} // namespace gd::game
