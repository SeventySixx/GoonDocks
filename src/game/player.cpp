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

constexpr int kSlipperyTheme = 4;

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
        : player_(player), pack_(pack), area_(area), slippery_(on_slippery_floor()) {}

    AreaExit run(InputFrame held, InputFrame pressed) {
        update_support();
        move_horizontally();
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

    [[nodiscard]] bool on_slippery_floor() const {
        const int screen = world_column() / kScreenWidth - area_.first_screen;
        const int last = static_cast<int>(area_.screens.size()) - 1;
        return area_.screens[static_cast<std::size_t>(std::clamp(screen, 0, last))].theme ==
               kSlipperyTheme;
    }

    [[nodiscard]] bool airborne() const {
        return player_.state == PlayerState::Jumping || player_.state == PlayerState::Falling;
    }

    // Moves to the top of the tile row `offset` pixels below, dropping the fraction.
    void snap_to_row(int offset) { player_.y = ((row() + offset) & 0xF8) * kSubpixels; }

    // Lands a descending player, or starts a fall when the ground is gone.
    void update_support() {
        if (player_.state >= PlayerState::Climbing || (airborne() && player_.speed_y >= 0)) {
            return;
        }
        const int below = player_.state == PlayerState::Crouching ? kFeet / 2 : kFeet;
        const bool grounded =
            is_solid(probe(-kFootSpread, below)) || is_solid(probe(kFootSpread, below));
        if (airborne() && grounded) {
            snap_to_row(0);
            player_.state = PlayerState::Standing;
            start(PlayerAnimation::Stand);
        } else if (!airborne() && !grounded) {
            if (!slippery_) {
                player_.speed_x = 0;
            }
            player_.speed_y = 0;
            player_.state = PlayerState::Falling;
        }
    }

    [[nodiscard]] std::span<const int> wall_heights() const {
        if (airborne() && player_.speed_y < 0) {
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

    // Walking speed, reached at once unless the floor is slippery.
    void accelerate(int direction) {
        if (!slippery_) {
            player_.speed_x = direction * kWalkSpeed;
            return;
        }
        player_.speed_x += direction * kSlipAcceleration;
        if (direction * player_.speed_x > kWalkSpeed) {
            player_.speed_x = direction * kWalkSpeed;
        }
    }

    void brake() {
        if (!slippery_) {
            player_.speed_x = 0;
        } else if (player_.speed_x > 0) {
            player_.speed_x = std::max(player_.speed_x - kSlipFriction, 0);
        } else {
            player_.speed_x = std::min(player_.speed_x + kSlipFriction, 0);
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
        player_.speed_y -= kGravity;
        player_.y = (player_.y - player_.speed_y) & 0xFFFF; // Rows wrap around.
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
};

} // namespace

AreaExit step_player(Player &player, const assets::AssetPack &pack, const assets::Area &area,
                     InputFrame held, InputFrame pressed) {
    return Step(player, pack, area).run(held, pressed);
}

} // namespace gd::game
