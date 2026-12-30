#include "game/yoyo.hpp"

#include <algorithm>

namespace gd::game {
namespace {

constexpr int kHoldFrames = 12; // At the end of its string.
constexpr int kYoyoCount = 0x80;
constexpr int kLastPose = 5;    // It turns when the animation is done with this one,
constexpr int kHeldPose = 4;    // and waits here.
constexpr std::uint8_t kAttackSprite = 25;

// Puts it where its path says for a pose.
void place(Yoyo &yoyo, const Player &player, const assets::AssetPack &pack, bool back, int pose,
           View view) {
    const bool crouching = player.previous == PlayerState::Crouching;
    const auto &path = pack.yoyo_paths[(crouching ? 2U : 0U) + (back ? 1U : 0U)];
    const assets::Offset offset =
        path[static_cast<std::size_t>(std::clamp(pose, 0, static_cast<int>(path.size()) - 1))];
    const int ahead = yoyo.facing_left ? -offset.x : offset.x;
    const int column = player.x / kSubpixels + ahead;
    yoyo.x = view.wide() ? column : column & 0xFF;
    yoyo.y = (player.y / kSubpixels + offset.y) & 0xFF;
}

// The pose in view: the animation has already moved on while one is still waiting.
[[nodiscard]] int shown_pose(const AnimationState &state) {
    return state.delay > 0 ? state.pose - 1 : state.pose;
}

[[nodiscard]] bool finished(const AnimationState &state) {
    return state.pose == kLastPose && state.delay == 0;
}

} // namespace

void end_attack(Player &player) {
    player.state = player.previous;
    if (player.medium == Medium::Water) {
        // Walking takes the walk of dry land. Otherwise the pose stays, and a stroke is over:
        // only a new one, or the next state, changes it.
        if (player.previous == PlayerState::Walking) {
            start_animation(player.animation, AnimationId::Walk);
        } else if (player.previous == PlayerState::Swimming ||
                   player.previous == PlayerState::Sinking) {
            start_animation(player.animation, AnimationId::Jump);
            player.animation.frozen = true;
        }
        return;
    }
    switch (player.previous) {
    case PlayerState::Standing:
        break;
    case PlayerState::Walking:
        start_animation(player.animation, AnimationId::Walk);
        break;
    case PlayerState::Jumping:
    case PlayerState::Falling:
    case PlayerState::Swimming:
    case PlayerState::Sinking:
        start_animation(player.animation, AnimationId::Jump);
        break;
    default:
        start_animation(player.animation, AnimationId::Crouch);
        break;
    }
}

// 6:93E3 writes its own count where a dive keeps its time: the dive does not end while the yo-yo
// is out, and its return gives back the state of before the throw.
void hold_dive(Player &player) {
    if (player.state == PlayerState::Diving) {
        player.timer = kYoyoCount;
    }
}

void throw_yoyo(Player &player, Objects &objects) {
    if (objects.yoyo.stage != Yoyo::Stage::Gone) {
        return;
    }
    if (player.state != PlayerState::Attacking) {
        player.previous = player.state;
        player.state = PlayerState::Attacking;
    }
    player.attack_timer = 0; // The yo-yo sets the original's counter so high that it never runs out.
    const bool in_water = player.medium == Medium::Water;
    if (in_water &&
        (player.previous == PlayerState::Swimming || player.previous == PlayerState::Sinking)) {
        // The stroke goes on under the pose of the attack.
        player.animation.sprite = kAttackSprite;
    } else {
        start_animation(player.animation, player.previous == PlayerState::Crouching
                                              ? AnimationId::CrouchAttack
                                              : AnimationId::Attack);
    }
    objects.yoyo = {.stage = Yoyo::Stage::Out};
    objects.sounds.play(Sound::Yoyo);
    start_animation(objects.yoyo.animation, AnimationId::YoyoOut);
}

void step_yoyo(Player &player, Objects &objects, const assets::AssetPack &pack, View view) {
    Yoyo &yoyo = objects.yoyo;
    yoyo.facing_left = player.facing_left;
    switch (yoyo.stage) {
    case Yoyo::Stage::Gone:
        return;
    case Yoyo::Stage::Removed:
        yoyo = {};
        return;
    case Yoyo::Stage::Out:
        hold_dive(player);
        place(yoyo, player, pack, false, shown_pose(yoyo.animation), view);
        if (finished(yoyo.animation)) {
            yoyo.animation.frozen = true;
            yoyo.timer = kHoldFrames;
            yoyo.stage = Yoyo::Stage::Held;
        }
        break;
    case Yoyo::Stage::Held:
        hold_dive(player);
        if (--yoyo.timer == 0) {
            yoyo.stage = Yoyo::Stage::Back;
            start_animation(yoyo.animation, AnimationId::YoyoBack);
        }
        place(yoyo, player, pack, false, kHeldPose, view);
        break;
    case Yoyo::Stage::Back:
        hold_dive(player);
        place(yoyo, player, pack, true, shown_pose(yoyo.animation), view);
        if (finished(yoyo.animation)) {
            yoyo.stage = Yoyo::Stage::Removed;
            end_attack(player);
        }
        break;
    }
    advance_animation(yoyo.animation, pack);
}

} // namespace gd::game
