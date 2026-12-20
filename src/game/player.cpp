#include "game/player.hpp"

#include "core/screen.hpp"
#include "game/collision.hpp"
#include "game/level.hpp"

#include <algorithm>
#include <array>
#include <span>

namespace gd::game {
namespace {

// Speeds are per frame, in 8.8 fixed point.
constexpr int kWalkSpeed = 0x100;
constexpr int kAirSteerSpeed = kWalkSpeed / 2; // Against or without momentum.
constexpr int kJumpSpeed = 0x2E0;
constexpr int kGravity = 0x1E;
constexpr int kClimbSpeed = 0xA0;
constexpr int kSlipAcceleration = 0x0C;
constexpr int kSlipFriction = 0x04;
constexpr int kWaterAcceleration = 0x08;
constexpr int kWaterFriction = 0x02;
constexpr int kStrokeSpeed = 0x180;
constexpr int kWaterGravity = 0x08;
constexpr int kDiveSpeed = 0x100; // Either way.

// Swimming poses, from the sprite of the Stroke animation on.
constexpr std::uint8_t kStrokeSprite = 28;
constexpr int kStrokePoses = 3;
constexpr int kStrokeFirstDelay = 0x200;
constexpr int kStrokeSlowing = 0x40;

// A dive: through the gap, a pause, and out of the gap in the other area.
constexpr int kDiveFrames = 14;
constexpr int kEntryFromSurface = 0x44; // Row where the player comes out, having dived down,
constexpr int kEntryFromDeep = 0xB0;    // or up.
// Gaps are found this far below and above the reference point.
constexpr int kGapBelow = 14;
constexpr int kGapAbove = -10;

// Pixels around the player's reference point.
constexpr int kFootSpread = 6; // Ground and ceiling are probed this far to each side.
constexpr int kFeet = 16;      // Below the reference point; half of it while crouching.
constexpr int kWallDistance = 8;
constexpr int kHead = -8;
constexpr int kCrouchDrop = 8; // The reference point moves down while crouching.
constexpr int kLadderBelow = 24;
constexpr int kLadderEnd = 8;    // Climbing up ends when nothing is left this far below.
constexpr int kLadderColumn = 6; // Position inside a tile of a player on a ladder.

// Limits of the player and the camera, in pixels on screen.
constexpr int kMinColumn = 0x20;
constexpr int kMaxColumn = 0xE0;
constexpr int kScrollLeftColumn = 0x61; // The camera follows outside [left, right).
constexpr int kScrollRightColumn = 0xA1;
constexpr int kCeilingRow = 0x26;
constexpr int kTopLadderRow = 0x28;
constexpr int kBottomLadderRow = 0xD4;

constexpr int kEnterLadderFrames = 8;
constexpr int kLeaveLadderFrames = 16;

// Heights probed for walls, relative to the reference point.
constexpr std::array<int, 3> kWalkingHeights{8, -8, 0};
constexpr std::array<int, 4> kRisingHeights{16, 8, -8, 0};
constexpr std::array<int, 2> kCrouchingHeights{-8, 0};

class Step {
public:
    Step(Player &player, const assets::AssetPack &pack, const assets::Area &area)
        : player_(player), pack_(pack), area_(area), slippery_(player.medium == Medium::Ice),
          water_(player.medium == Medium::Water) {}

    AreaExit run(InputFrame held, InputFrame pressed) {
        update_support();
        move_horizontally();
        if (water_) {
            return run_in_water(held, pressed);
        }
        const int direction = held.held(Button::Right) ? 1 : held.held(Button::Left) ? -1 : 0;
        switch (player_.state) {
        case PlayerState::Standing:
        case PlayerState::Walking:
            on_ground(held, pressed.held(Button::A), direction);
            break;
        case PlayerState::Jumping:
        case PlayerState::Falling:
            in_air(direction);
            break;
        case PlayerState::Crouching:
            crouch(held);
            break;
        case PlayerState::Climbing:
            // Leaving the area ends the frame: nothing else happens to the player.
            if (const AreaExit exit = climb(held); exit != AreaExit::None) {
                return exit;
            }
            break;
        case PlayerState::LeavingLadder:
        case PlayerState::EnteringLadder:
            finish_ladder_transition();
            break;
        default: // The states of water.
            break;
        }
        advance_animation();
        return AreaExit::None;
    }

private:
    // The original adds the whole pixels of camera and player: the fractions are not carried.
    [[nodiscard]] int world_column() const {
        return player_.camera / kSubpixels + player_.x / kSubpixels;
    }
    [[nodiscard]] int row() const { return player_.y / kSubpixels; }

    [[nodiscard]] CellKind probe(int dx, int dy) const {
        return cell_kind(pack_, area_, world_column() + dx, (row() + dy) & 0xFF);
    }

    [[nodiscard]] bool airborne() const {
        return player_.state == PlayerState::Jumping || player_.state == PlayerState::Falling ||
               player_.state == PlayerState::Swimming || player_.state == PlayerState::Sinking;
    }

    // On a ladder or in a dive, nothing has to hold the player up.
    [[nodiscard]] bool held_up() const {
        switch (player_.state) {
        case PlayerState::Climbing:
        case PlayerState::LeavingLadder:
        case PlayerState::EnteringLadder:
        case PlayerState::Diving:
        case PlayerState::Loading:
        case PlayerState::Emerging:
            return true;
        default:
            return false;
        }
    }

    // Moves to the top of the tile row `offset` pixels below, dropping the fraction.
    void snap_to_row(int offset) { player_.y = ((row() + offset) & 0xF8) * kSubpixels; }

    // Lands a descending player, or starts a fall when the ground is gone.
    void update_support() {
        if (held_up() || (airborne() && player_.speed_y >= 0)) {
            return;
        }
        const int below = player_.state == PlayerState::Crouching ? kFeet / 2 : kFeet;
        const bool grounded =
            is_solid(probe(-kFootSpread, below)) || is_solid(probe(kFootSpread, below));
        if (airborne() && grounded) {
            snap_to_row(0);
            player_.state = PlayerState::Standing;
            start(water_ ? PlayerAnimation::Float : PlayerAnimation::Stand);
        } else if (!airborne() && !grounded) {
            if (player_.medium == Medium::Dry) {
                player_.speed_x = 0;
            }
            player_.speed_y = 0;
            player_.state = water_ ? PlayerState::Sinking : PlayerState::Falling;
        }
    }

    [[nodiscard]] std::span<const int> wall_heights() const {
        if (!water_ && airborne() && player_.speed_y < 0) {
            return kRisingHeights; // Negative speed is downwards: the feet are checked too.
        }
        if (player_.state == PlayerState::Crouching) {
            return kCrouchingHeights;
        }
        return kWalkingHeights;
    }

    void move_horizontally() {
        const int speed = player_.speed_x;
        if (speed == 0) {
            return;
        }
        const int side = speed > 0 ? kWallDistance : -kWallDistance;
        for (const int height : wall_heights()) {
            if (is_solid(probe(side, height))) {
                player_.speed_x = 0;
                return;
            }
        }
        move_camera_or_player(speed);
    }

    void move_camera_or_player(int speed) {
        constexpr int kScreenSpan = kScreenWidth * kSubpixels;
        const int first = area_.first_screen * kScreenSpan;
        const int last = first + (static_cast<int>(area_.screens.size()) - 1) * kScreenSpan;
        const int column = player_.x / kSubpixels;
        const bool scroll = speed > 0 ? column >= kScrollRightColumn &&
                                            player_.camera / kScreenSpan != last / kScreenSpan
                                      : column < kScrollLeftColumn && player_.camera > first;
        if (scroll) {
            player_.camera += speed;
            // Reaching the last screen, or passing the first one, stops the camera exactly there.
            if (speed > 0 && player_.camera >= last) {
                player_.camera = last;
            } else if (speed < 0 && player_.camera < first) {
                player_.camera = first;
            }
            return;
        }
        player_.x += speed;
        if (speed > 0 && player_.x >= kMaxColumn * kSubpixels) {
            player_.x = kMaxColumn * kSubpixels;
        } else if (speed < 0 && player_.x < kMinColumn * kSubpixels) {
            player_.x = kMinColumn * kSubpixels;
        }
    }

    // Walking speed, reached at once on dry ground.
    void accelerate(int direction) {
        if (player_.medium == Medium::Dry) {
            player_.speed_x = direction * kWalkSpeed;
            return;
        }
        player_.speed_x += direction * (water_ ? kWaterAcceleration : kSlipAcceleration);
        if (direction * player_.speed_x > kWalkSpeed) {
            player_.speed_x = direction * kWalkSpeed;
        }
    }

    void brake() {
        const int friction = water_ ? kWaterFriction : kSlipFriction;
        if (player_.medium == Medium::Dry) {
            player_.speed_x = 0;
        } else if (player_.speed_x > 0) {
            player_.speed_x = std::max(player_.speed_x - friction, 0);
        } else {
            player_.speed_x = std::min(player_.speed_x + friction, 0);
        }
    }

    // Restarts an animation: its first pose shows at the end of this frame.
    void start(PlayerAnimation id) {
        player_.animation = {.id = id, .sprite = player_.animation.sprite};
    }

    void advance_animation() {
        AnimationState &state = player_.animation;
        if (state.frozen) {
            return;
        }
        if (state.delay > 0) {
            --state.delay;
            return;
        }
        for (const assets::Animation &animation : pack_.animations) {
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

    void face(int direction) {
        if (direction != 0) {
            player_.facing_left = direction < 0;
        }
    }

    // Takes hold of a ladder found `height` pixels away, aligning to it.
    bool grab_ladder(int height, PlayerState state) {
        for (const int offset : {0, 2}) {
            if (probe(-offset, height) == CellKind::Ladder) {
                const int aligned = ((world_column() - offset) & ~(kTileSize - 1)) + kLadderColumn -
                                    player_.camera / kSubpixels;
                player_.x = (aligned & 0xFF) * kSubpixels + player_.x % kSubpixels;
                player_.speed_x = 0;
                player_.state = state;
                start(state == PlayerState::Climbing ? PlayerAnimation::Climb
                                                     : PlayerAnimation::LadderStep);
                return true;
            }
        }
        return false;
    }

    void on_ground(InputFrame held, bool jump, int direction) {
        if (jump) {
            player_.speed_y = kJumpSpeed;
            player_.state = PlayerState::Jumping;
            start(PlayerAnimation::Jump);
            face(direction);
            if (direction != 0 && !slippery_) {
                player_.speed_x = direction * kWalkSpeed;
            }
        } else if (direction != 0) {
            accelerate(direction);
            face(direction);
            if (player_.state == PlayerState::Standing) {
                start(PlayerAnimation::Walk);
            }
            player_.state = PlayerState::Walking;
        } else if (held.held(Button::Down)) {
            // The ladder is looked for before moving down; both cases then move by a tile.
            const bool ladder = grab_ladder(kLadderBelow, PlayerState::EnteringLadder);
            player_.y += kCrouchDrop * kSubpixels;
            if (ladder) {
                player_.timer = kEnterLadderFrames;
            } else {
                player_.speed_x = 0;
                player_.state = PlayerState::Crouching;
                start(PlayerAnimation::Crouch);
            }
        } else if (!(held.held(Button::Up) && grab_ladder(kHead, PlayerState::Climbing))) {
            brake();
            player_.state = PlayerState::Standing;
            start(PlayerAnimation::Stand);
        }
    }

    void crouch(InputFrame held) {
        brake();
        if (held.held(Button::Down)) {
            face(held.held(Button::Right) ? 1 : held.held(Button::Left) ? -1 : 0);
        } else {
            player_.y -= kCrouchDrop * kSubpixels;
            player_.state = PlayerState::Standing;
        }
    }

    [[nodiscard]] bool under_ceiling() const {
        return row() < kCeilingRow || is_solid(probe(-kFootSpread, kHead)) ||
               is_solid(probe(0, kHead)) || is_solid(probe(kFootSpread, kHead));
    }

    void in_air(int direction) {
        if (direction != 0 && slippery_) {
            accelerate(direction);
        } else if (direction != 0 && player_.speed_x != direction * kWalkSpeed) {
            player_.speed_x = direction * kAirSteerSpeed;
        }
        fall(kGravity);
    }

    // Applies the vertical speed. Rows wrap around.
    void rise_or_drop() { player_.y = (player_.y - player_.speed_y) & 0xFFFF; }

    void fall(int gravity) {
        player_.speed_y -= gravity;
        rise_or_drop();
        if (player_.speed_y >= 0 && under_ceiling()) {
            // Pushed back below the ceiling; the fraction is kept.
            player_.y = ((row() + 8) & 0xF8) * kSubpixels + player_.y % kSubpixels;
            player_.speed_y = 0;
        }
    }

    AreaExit climb(InputFrame held) {
        // The climbing animation only runs while the player moves.
        player_.animation.frozen = !held.held(Button::Down) && !held.held(Button::Up);
        if (held.held(Button::Down)) {
            player_.y += kClimbSpeed;
            if (row() >= kBottomLadderRow) {
                return AreaExit::Below;
            }
            if (is_solid(probe(0, kFeet))) {
                snap_to_row(0);
                player_.state = PlayerState::Standing;
                start(PlayerAnimation::Stand);
            }
        } else if (held.held(Button::Up)) {
            player_.y -= kClimbSpeed;
            if (row() < kTopLadderRow) {
                return AreaExit::Above;
            }
            if (probe(0, kLadderEnd) == CellKind::Empty) {
                player_.timer = kLeaveLadderFrames;
                player_.state = PlayerState::LeavingLadder;
                start(PlayerAnimation::LadderStep);
            }
        }
        return AreaExit::None;
    }

    AreaExit run_in_water(InputFrame held, InputFrame pressed) {
        switch (player_.state) {
        case PlayerState::Swimming:
            animate_stroke();
            fall(kWaterGravity);
            break;
        case PlayerState::Sinking:
            player_.animation = {
                .id = PlayerAnimation::Stroke, .frozen = true, .sprite = kStrokeSprite};
            fall(kWaterGravity);
            break;
        case PlayerState::Diving:
            if (--player_.timer > 0) {
                rise_or_drop();
                break;
            }
            return come_out();
        case PlayerState::Loading:
            if (--player_.timer == 0) {
                player_.timer = kDiveFrames;
                player_.state = PlayerState::Emerging;
            }
            break;
        case PlayerState::Emerging:
            if (--player_.timer > 0) {
                rise_or_drop();
            } else {
                start_stroke();
            }
            break;
        default:
            break;
        }
        switch (player_.state) {
        case PlayerState::Standing:
        case PlayerState::Walking:
        case PlayerState::Swimming:
        case PlayerState::Sinking:
            control_in_water(held, pressed);
            break;
        default:
            break;
        }
        advance_animation();
        return AreaExit::None;
    }

    void control_in_water(InputFrame held, InputFrame pressed) {
        if (dive()) {
            return;
        }
        const int direction = held.held(Button::Right) ? 1 : held.held(Button::Left) ? -1 : 0;
        if (pressed.held(Button::A)) {
            player_.speed_y = kStrokeSpeed;
            if (direction != 0) {
                accelerate(direction);
                face(direction);
            }
            start_stroke();
        } else if (direction != 0) {
            accelerate(direction);
            face(direction);
            if (player_.state == PlayerState::Standing) {
                start(PlayerAnimation::Wade);
            }
            if (!airborne()) {
                player_.state = PlayerState::Walking;
            }
        } else {
            if (!airborne()) {
                start(PlayerAnimation::Float);
                player_.state = PlayerState::Standing;
            }
            brake();
        }
    }

    // Goes through a gap in the floor when sinking onto it, or in the ceiling otherwise.
    bool dive() {
        const bool down = player_.speed_y < 0;
        if (probe(0, down ? kGapBelow : kGapAbove) != CellKind::Ladder) {
            return false;
        }
        player_.speed_y = down ? -kDiveSpeed : kDiveSpeed;
        player_.speed_x = 0;
        player_.timer = kDiveFrames;
        player_.state = PlayerState::Diving;
        start(PlayerAnimation::Stroke);
        advance_animation();
        return true;
    }

    // The gap leads to the area below or above, on its opposite side.
    AreaExit come_out() {
        const bool down = player_.speed_y < 0;
        player_.y =
            (down ? kEntryFromSurface : kEntryFromDeep) * kSubpixels + player_.y % kSubpixels;
        player_.timer = kDiveFrames;
        player_.state = PlayerState::Loading;
        return down ? AreaExit::Below : AreaExit::Above;
    }

    // The pose changes by itself, not through the animation table.
    void start_stroke() {
        player_.state = PlayerState::Swimming;
        player_.stroke_delay = kStrokeFirstDelay;
        player_.animation = {.id = PlayerAnimation::Stroke,
                             .delay = kStrokeFirstDelay / kSubpixels,
                             .frozen = true,
                             .sprite = player_.animation.sprite};
    }

    void animate_stroke() {
        AnimationState &state = player_.animation;
        if (--state.delay > 0) {
            return;
        }
        state.pose = (state.pose + 1) % kStrokePoses;
        state.sprite = static_cast<std::uint8_t>(kStrokeSprite + state.pose);
        player_.stroke_delay = std::min(player_.stroke_delay + kStrokeSlowing, 0x7FFF);
        state.delay = player_.stroke_delay / kSubpixels;
    }

    void finish_ladder_transition() {
        if (--player_.timer > 0) {
            return;
        }
        if (player_.state == PlayerState::LeavingLadder) {
            player_.y -= kCrouchDrop * kSubpixels;
            player_.state = PlayerState::Standing;
            start(PlayerAnimation::Stand);
        } else {
            player_.state = PlayerState::Climbing;
            start(PlayerAnimation::Climb);
        }
    }

    Player &player_;
    const assets::AssetPack &pack_;
    const assets::Area &area_;
    const bool slippery_;
    const bool water_;
};

} // namespace

AreaExit step_player(Player &player, const assets::AssetPack &pack, const assets::Area &area,
                     InputFrame held, InputFrame pressed) {
    return Step(player, pack, area).run(held, pressed);
}

} // namespace gd::game
