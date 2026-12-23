#include "game/finale.hpp"

namespace gd::game {
namespace {

// Frames of the doors' stage (1:9021-9096): when each step of the doors opens, then her view.
constexpr std::array<int, 4> kDoorFrames{2, 3, 37, 38};
constexpr int kEnterFrame = 104;
constexpr int kAnnieFrame = 109; // Her view has dissolved in.
constexpr int kStarAt = 7;       // The star goes with this twinkle.
constexpr int kCheerFrames = 258;
constexpr int kThanksMessage = 0x26;
constexpr int kCheerMessage = 0x5D;
constexpr std::uint8_t kBirdAnimation = 0x57;

void move_annie(Finale &finale, const assets::AssetPack &pack, FinaleStep &step) {
    if (finale.star) {
        ++finale.star_frames;
    }
    advance_animation(finale.bird, pack);
    if (finale.delay > 0) {
        --finale.delay;
        return;
    }
    const auto &twinkles = pack.story.finale.twinkles;
    if (finale.next >= twinkles.size()) {
        finale.stage = Finale::Stage::Cheer;
        finale.frame = 0;
        finale.star = false;
        finale.watcher = true;
        step.message = kCheerMessage;
        step.cheer = true;
        return;
    }
    if (finale.next == kStarAt && !finale.starred) {
        finale.starred = true;
        finale.star = true;
    }
    finale.delay = twinkles[finale.next].delay;
    finale.sprites = twinkles[finale.next].sprites;
    ++finale.next;
}

} // namespace

FinaleStep step_finale(Finale &finale, const assets::AssetPack &pack) {
    FinaleStep step;
    ++finale.frame;
    switch (finale.stage) {
    case Finale::Stage::Doors:
        for (const int frame : kDoorFrames) {
            finale.doors += finale.frame == frame ? 1 : 0;
        }
        if (finale.frame == kEnterFrame) {
            start_animation(finale.bird, static_cast<AnimationId>(kBirdAnimation));
            step.enter = true;
            step.message = kThanksMessage;
        }
        if (finale.frame == kAnnieFrame) {
            finale.stage = Finale::Stage::Annie;
        }
        break;
    case Finale::Stage::Annie:
        move_annie(finale, pack, step);
        break;
    case Finale::Stage::Cheer:
        if (finale.frame == kCheerFrames) {
            finale.stage = Finale::Stage::Over;
        }
        break;
    case Finale::Stage::Over:
        break;
    }
    return step;
}

} // namespace gd::game
