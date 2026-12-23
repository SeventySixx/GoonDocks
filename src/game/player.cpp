#include "game/player.hpp"

#include "core/screen.hpp"
#include "game/collision.hpp"
#include "game/level.hpp"
#include "game/weapons.hpp"
#include "game/yoyo.hpp"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <span>

namespace gd::game {
namespace {

// Speeds are per frame, in 8.8 fixed point.
constexpr int kWalkSpeed = 0x100;
constexpr int kJumpSpeed = 0x2E0;
constexpr int kGravity = 0x1E;
constexpr int kClimbSpeed = 0xA0;
// With the shoes that can be taken.
constexpr int kHyperWalkSpeed = 0x160;
constexpr int kHyperClimbSpeed = 0x100;
constexpr int kHighJumpSpeed = 0x440;
constexpr int kSlipAcceleration = 0x0C;
constexpr int kSlipFriction = 0x04;
constexpr int kWaterAcceleration = 0x08;
constexpr int kWaterFriction = 0x02;
constexpr int kStrokeSpeed = 0x180;
constexpr int kWaterGravity = 0x08;
constexpr int kDiveSpeed = 0x100; // Either way.

// Swimming poses, from the sprite of the Stroke animation on.
constexpr std::uint8_t kStrokeSprite = 28;
constexpr std::uint8_t kSinkingAttackSprite = 12; // While sinking and attacking.
constexpr std::uint8_t kSpearStrokeSprite = 12; // The stroke after throwing the spear.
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

// Standing on a platform, relative to its position.
constexpr int kRiderHeight = 0x18; // Rows from the player down to the platform,
constexpr int kDuckedHeight = 0x10;
constexpr int kRideReach = 0x16; // the columns to each side on which he stays,
constexpr int kSideReach = 0x18; // and those at which he bumps into it, within these rows.
constexpr int kSideRows = 0x14;
constexpr int kBumpRows = 8; // How far above it his head can hit it.
constexpr int kLandingRows = 0x18;
constexpr int kRemountFrames = 8; // After walking off it.

constexpr int kEnterLadderFrames = 8;
constexpr int kLeaveLadderFrames = 16;

// Heights probed for walls, relative to the reference point.
constexpr std::array<int, 3> kWalkingHeights{8, -8, 0};
constexpr std::array<int, 4> kRisingHeights{16, 8, -8, 0};
constexpr std::array<int, 2> kCrouchingHeights{-8, 0};

class Step {
public:
    Step(Player &player, const assets::AssetPack &pack, const assets::Area &area, Objects &objects,
         Inventory *inventory)
        : player_(player), pack_(pack), area_(area), objects_(objects), inventory_(inventory),
          slippery_(player.medium == Medium::Ice), water_(player.medium == Medium::Water) {}

    AreaExit run(InputFrame held, InputFrame pressed) {
        count_safety();
        update_support();
        move_horizontally();
        if (water_) {
            return run_in_water(held, pressed);
        }
        const int direction = held.held(Button::Right) ? 1 : held.held(Button::Left) ? -1 : 0;
        switch (player_.state) {
        case PlayerState::Standing:
        case PlayerState::Walking:
            on_ground(held, pressed, direction);
            break;
        case PlayerState::Jumping:
        case PlayerState::Falling:
            in_air(direction, held, pressed);
            break;
        case PlayerState::Crouching:
            crouch(held, pressed);
            break;
        case PlayerState::Attacking:
            if (player_.attack_timer > 0 && --player_.attack_timer == 0) {
                end_attack(player_);
            } else if (player_.previous == PlayerState::Jumping ||
                       player_.previous == PlayerState::Falling) {
                in_air(direction, held, pressed);
            } else {
                brake();
            }
            break;
        case PlayerState::Climbing:
            // Leaving the area ends the frame: only the pose still changes.
            if (const AreaExit exit = climb(held); exit != AreaExit::None) {
                advance_animation(player_.animation, pack_);
                return exit;
            }
            break;
        case PlayerState::LeavingLadder:
        case PlayerState::EnteringLadder:
            finish_ladder_transition();
            break;
        case PlayerState::Hurt:
            recover();
            break;
        default: // The states of water.
            break;
        }
        advance_animation(player_.animation, pack_);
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
        const PlayerState stance = player_.stance();
        return stance == PlayerState::Jumping || stance == PlayerState::Falling ||
               stance == PlayerState::Swimming || stance == PlayerState::Sinking;
    }

    // Ground or a platform has been reached. An attack goes on, standing, except in water.
    void land() {
        if (player_.state == PlayerState::Attacking && !water_) {
            player_.previous = PlayerState::Standing;
            start(AnimationId::Attack);
        } else {
            player_.state = PlayerState::Standing;
            start(water_ ? AnimationId::Float : AnimationId::Stand);
        }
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

    void count_safety() {
        player_.blink = (player_.safety >> 2) & 3;
        if (player_.safety > 0) {
            --player_.safety;
        }
    }

    // The knockback ends by itself; on ice it also slows down.
    void recover() {
        if (--player_.timer == 0) {
            player_.state = PlayerState::Standing;
        }
        if (player_.medium != Medium::Dry) {
            brake();
        }
    }

    // Lands on a platform or stays on one. True if that settles what holds the player up.
    bool stand_on_platform() {
        for (std::size_t i = kFirstPlatformSlot; i < kFirstPlatformSlot + kPlatformSlots; ++i) {
            Object &platform = objects_.slots[i];
            if (platform.type == ObjectType::None || platform.type == ObjectType::Removed ||
                platform.hidden) {
                continue;
            }
            const int across = player_.x / kSubpixels - (platform.x >> 8);
            if (!airborne()) {
                if (platform.ridden) {
                    ride(platform, std::abs(across));
                    return true;
                }
                continue;
            }
            if (platform.cooldown > 0 || std::abs(across) >= kSideReach) {
                continue;
            }
            const int rows = platform.y - row();
            if (std::abs(across) >= kRideReach) {
                // Running into its side stops the player, who goes on to the background.
                // The original counts a platform above as a row nearer than one below.
                const int apart = rows >= 0 ? rows : -rows - 1;
                if ((across >= 0) == player_.facing_left && apart < kSideRows &&
                    player_.state != PlayerState::Hurt) {
                    player_.speed_x = 0;
                    return false;
                }
                continue;
            }
            // Whether the two are closing in from above.
            const bool dropping = player_.speed_y + platform.speed_y < 0;
            if (rows >= 0 && dropping && rows < kLandingRows) {
                player_.y = (platform.y - kRiderHeight) * kSubpixels + player_.y % kSubpixels;
                platform.ridden = true;
                land();
                return true;
            }
            if (rows < 0 && !dropping && -rows - 1 < kBumpRows) {
                player_.speed_y = 0;
                return true;
            }
        }
        return false;
    }

    // Carries the player along, until he has walked off the side.
    void ride(Object &platform, int across) {
        if (across < kRideReach) {
            player_.speed_x += platform.speed_x;
            const int height =
                player_.stance() == PlayerState::Crouching ? kDuckedHeight : kRiderHeight;
            player_.y = ((platform.base_y / kSubpixels - height) & 0xFF) * kSubpixels +
                        player_.y % kSubpixels;
            return;
        }
        platform.ridden = false;
        platform.cooldown = kRemountFrames;
        walk_off();
    }

    // Jumping off a moving platform adds half of its speed to the jump.
    void leave_platform() {
        for (Object &platform : objects_.slots) {
            if (platform.ridden) {
                player_.speed_y -= platform.speed_y >> 1;
                platform.ridden = false;
                return;
            }
        }
    }

    // The ground, or a platform, is gone from under the player.
    void walk_off() {
        if (player_.medium == Medium::Dry) {
            player_.speed_x = 0;
        }
        player_.speed_y = 0;
        player_.state = water_ ? PlayerState::Sinking : PlayerState::Falling;
    }

    // Lands a descending player, or starts a fall when the ground is gone.
    void update_support() {
        if (held_up() || stand_on_platform() || (airborne() && player_.speed_y >= 0)) {
            return;
        }
        const int below = player_.stance() == PlayerState::Crouching ? kFeet / 2 : kFeet;
        const bool grounded =
            is_solid(probe(-kFootSpread, below)) || is_solid(probe(kFootSpread, below));
        if (airborne() && grounded) {
            snap_to_row(0);
            land();
        } else if (!airborne() && !grounded) {
            walk_off();
        }
    }

    [[nodiscard]] std::span<const int> wall_heights() const {
        if (!water_ && airborne() && player_.speed_y < 0) {
            return kRisingHeights; // Negative speed is downwards: the feet are checked too.
        }
        if (player_.stance() == PlayerState::Crouching) {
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
        const int top = walk_speed();
        if (player_.medium == Medium::Dry) {
            player_.speed_x = direction * top;
            return;
        }
        player_.speed_x += direction * (water_ ? kWaterAcceleration : kSlipAcceleration);
        // Going left, the original compares whole pixels only: an odd top speed is passed.
        const bool too_fast =
            direction > 0 ? player_.speed_x > top : player_.speed_x < (-top & ~0xFF);
        if (too_fast) {
            player_.speed_x = direction * top;
        }
    }

    [[nodiscard]] bool wears(int shoes) const {
        return inventory_ != nullptr && inventory_->shoes == shoes;
    }

    [[nodiscard]] int walk_speed() const {
        return !water_ && wears(kHyperShoes) ? kHyperWalkSpeed : kWalkSpeed;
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

    void start(AnimationId id) { start_animation(player_.animation, id); }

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
                for (Object &object : objects_.slots) {
                    object.ridden = false;
                }
                start(state == PlayerState::Climbing ? AnimationId::Climb
                                                     : AnimationId::LadderStep);
                return true;
            }
        }
        return false;
    }

    void fire(InputFrame held) {
        if (inventory_ != nullptr) {
            throw_weapon(player_, objects_, *inventory_, held);
        } else {
            throw_yoyo(player_, objects_);
        }
    }

    // Up with B is for the sub-weapons.
    void attack(InputFrame held) {
        if (!held.held(Button::Up)) {
            fire(held);
        } else if (inventory_ != nullptr) {
            throw_arm(player_, objects_, *inventory_);
        }
    }

    void on_ground(InputFrame held, InputFrame pressed, int direction) {
        if (pressed.held(Button::B)) {
            attack(held);
        } else if (pressed.held(Button::A)) {
            player_.speed_y = wears(kJumpingShoes) ? kHighJumpSpeed : kJumpSpeed;
            leave_platform();
            player_.state = PlayerState::Jumping;
            start(AnimationId::Jump);
            objects_.sounds.play(Sound::Jump);
            face(direction);
            if (direction != 0 && !slippery_) {
                player_.speed_x = direction * walk_speed();
            }
        } else if (direction != 0) {
            accelerate(direction);
            face(direction);
            if (player_.state == PlayerState::Standing) {
                start(AnimationId::Walk);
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
                start(AnimationId::Crouch);
            }
        } else if (!(held.held(Button::Up) && grab_ladder(kHead, PlayerState::Climbing))) {
            brake();
            player_.state = PlayerState::Standing;
            start(AnimationId::Stand);
        }
    }

    void crouch(InputFrame held, InputFrame pressed) {
        brake();
        if (held.held(Button::Down) && pressed.held(Button::B)) {
            fire(held);
        } else if (held.held(Button::Down)) {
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

    void in_air(int direction, InputFrame held, InputFrame pressed) {
        if (direction != 0 && slippery_) {
            accelerate(direction);
        } else if (direction != 0 && player_.speed_x != direction * walk_speed()) {
            player_.speed_x = direction * (walk_speed() / 2);
        }
        if (pressed.held(Button::B)) {
            fire(held);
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
        const int speed = wears(kHyperShoes) ? kHyperClimbSpeed : kClimbSpeed;
        if (held.held(Button::Down)) {
            player_.y += speed;
            if (row() >= kBottomLadderRow) {
                return AreaExit::Below;
            }
            if (is_solid(probe(0, kFeet))) {
                snap_to_row(0);
                player_.state = PlayerState::Standing;
                start(AnimationId::Stand);
            }
        } else if (held.held(Button::Up)) {
            player_.y -= speed;
            if (row() < kTopLadderRow) {
                return AreaExit::Above;
            }
            if (probe(0, kLadderEnd) == CellKind::Empty) {
                player_.timer = kLeaveLadderFrames;
                player_.state = PlayerState::LeavingLadder;
                start(AnimationId::LadderStep);
            }
        }
        return AreaExit::None;
    }

    AreaExit run_in_water(InputFrame held, InputFrame pressed) {
        bool idle = false; // The buttons count from the next frame.
        switch (player_.state) {
        case PlayerState::Swimming:
            animate_stroke();
            fall(kWaterGravity);
            break;
        case PlayerState::Sinking:
            player_.animation = {
                .id = AnimationId::Stroke, .frozen = true, .sprite = kStrokeSprite};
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
                idle = true;
            }
            break;
        case PlayerState::Attacking:
            // Swimming or sinking go on, with the buttons, but in the pose of the attack.
            if (const bool timed = player_.attack_timer > 0;
                timed ? --player_.attack_timer == 0 : --player_.water_attack_count == 0) {
                player_.water_attack_count = 0;
                cut_water_attack(timed);
                idle = true;
            } else if (player_.previous == PlayerState::Swimming) {
                if (inventory_ != nullptr && inventory_->weapon == kDivingWeapon) {
                    animate_stroke(kSpearStrokeSprite);
                }
                fall(kWaterGravity);
            } else if (player_.previous == PlayerState::Sinking) {
                player_.animation.sprite = kSinkingAttackSprite;
                fall(kWaterGravity);
            } else {
                brake();
            }
            break;
        default:
            break;
        }
        switch (idle ? PlayerState::Emerging : player_.state) {
        case PlayerState::Standing:
        case PlayerState::Walking:
        case PlayerState::Swimming:
        case PlayerState::Sinking:
            control_in_water(held, pressed);
            break;
        case PlayerState::Attacking:
            if (player_.previous == PlayerState::Swimming ||
                player_.previous == PlayerState::Sinking) {
                control_in_water(held, pressed);
            }
            break;
        default:
            break;
        }
        advance_animation(player_.animation, pack_);
        return AreaExit::None;
    }

    // An attack that ends by its count: unlike a yo-yo coming back, walking wades again. A timed
    // weapon (the suit's spear) has let the stroke go on; the yo-yo had stopped it.
    void cut_water_attack(bool timed) {
        player_.state = player_.previous;
        if (player_.state == PlayerState::Walking) {
            start(AnimationId::Wade);
        } else if (player_.state == PlayerState::Swimming && !timed) {
            start_animation(player_.animation, AnimationId::Jump);
            player_.animation.frozen = true;
        } else if (player_.state == PlayerState::Sinking) {
            player_.animation.sprite = kStrokeSprite;
        }
    }

    void control_in_water(InputFrame held, InputFrame pressed) {
        if (dive()) {
            return;
        }
        const int direction = held.held(Button::Right) ? 1 : held.held(Button::Left) ? -1 : 0;
        if (pressed.held(Button::B)) {
            attack(held);
        } else if (pressed.held(Button::A)) {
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
                start(AnimationId::Wade);
            }
            if (!airborne()) {
                player_.state = PlayerState::Walking;
            }
        } else {
            if (!airborne()) {
                start(AnimationId::Float);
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
        objects_.sounds.play(Sound::Dive);
        start(AnimationId::Stroke);
        advance_animation(player_.animation, pack_);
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
        objects_.sounds.play(Sound::Jump);
        player_.state = PlayerState::Swimming;
        player_.stroke_delay = kStrokeFirstDelay;
        player_.animation = {.id = AnimationId::Stroke,
                             .delay = kStrokeFirstDelay / kSubpixels,
                             .frozen = true,
                             .sprite = player_.animation.sprite};
    }

    void animate_stroke(std::uint8_t first = kStrokeSprite) {
        AnimationState &state = player_.animation;
        // A yo-yo coming back puts an end to the stroke.
        if (state.id != AnimationId::Stroke || --state.delay > 0) {
            return;
        }
        state.pose = (state.pose + 1) % kStrokePoses;
        state.sprite = static_cast<std::uint8_t>(first + state.pose);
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
            start(AnimationId::Stand);
        } else {
            player_.state = PlayerState::Climbing;
            start(AnimationId::Climb);
        }
    }

    Player &player_;
    const assets::AssetPack &pack_;
    const assets::Area &area_;
    Objects &objects_;
    Inventory *inventory_;
    const bool slippery_;
    const bool water_;
};

} // namespace

AreaExit step_player(Player &player, const assets::AssetPack &pack, const assets::Area &area,
                     Objects &objects, InputFrame held, InputFrame pressed, Inventory *inventory) {
    return Step(player, pack, area, objects, inventory).run(held, pressed);
}

} // namespace gd::game
