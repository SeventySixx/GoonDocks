#include "game/weapons.hpp"

#include "game/collision.hpp"
#include "game/damage.hpp"
#include "game/yoyo.hpp"

#include <algorithm>
#include <cstdlib>

namespace gd::game {
namespace {

constexpr int kBombTimer = 0x3C;
constexpr int kFireTimer = 0x3C;
constexpr int kBurstTimer = 0x3C;
constexpr int kFireAttackFrames = 0x10;
constexpr std::uint8_t kBombFlags = 0x08;
constexpr std::uint8_t kFireFlags = 0x04;
constexpr int kGravity = 0x18;
constexpr int kFireRise = 0x100; // Vertical speed of a flame as it is thrown.
constexpr int kFireSpeed = 0x180;
constexpr int kFeet = 8;
constexpr int kEdge = 8; // Nearer than this to the edge of the screen, it is gone.
constexpr int kHurtReach = 14;
constexpr int kDamage = 8;
constexpr std::uint8_t kBombAnimation = 0x19;
constexpr std::uint8_t kBurstAnimation = 0x1A;
constexpr std::uint8_t kFlameFlightAnimation = 0x3B;
constexpr std::uint8_t kFlameAnimation = 0x3C;
constexpr std::uint8_t kBurning = 2;
constexpr std::uint8_t kShotFlags = 0x40;
constexpr std::uint8_t kBoomerangFlags = 0x02;
constexpr int kShotSpeed = 0x300;
constexpr int kBoomerangTimer = 0x28; // Frames of its flight out.
constexpr int kThrowAttackFrames = 0x10;
constexpr int kCatchReach = 6; // How near the player the boomerang has to come back.
constexpr int kHomingSpeed = 0x280;
constexpr std::uint8_t kBoomerangAnimation = 0x1B;
constexpr std::uint8_t kShotAnimation = 0x43;
constexpr std::uint8_t kShootAnimation = 0x41;
constexpr std::uint8_t kCrouchShootAnimation = 0x42;
// The diving suit's spear: a shot of its own looks, that needs no ammunition.
constexpr std::uint8_t kSpearFlags = 0x20;
constexpr std::uint8_t kSpearThrowAnimation = 0x44;
constexpr std::uint8_t kSpearAnimation = 0x45;
constexpr int kSpearDrop = 4;
// The stages of the boomerang: out, slowing down, turning, coming back.
constexpr std::uint8_t kOut = 0;
constexpr std::uint8_t kSlowing = 1;
constexpr std::uint8_t kTurning = 2;
constexpr std::uint8_t kHoming = 3;

int whole(int fixed) {
    return (fixed >> 8) & 0xFF;
}

// The two slots' places on screen are one byte, whole pixels, with a fraction apart.
int with_whole(int fixed, int pixels) {
    return (pixels & 0xFF) << 8 | (fixed & 0xFF);
}

// The column is a byte in the original. In a wide view it goes beyond, and left of the screen.
int column_of(const Arm &arm) {
    return arm.x >> 8;
}

void move_across(Arm &arm, View view) {
    const int speed = static_cast<std::int16_t>(arm.speed_x); // Negative as it turns back.
    arm.x += arm.left ? -speed : speed;
    if (!view.wide()) {
        arm.x &= 0xFFFF;
    }
}

void set_column(Arm &arm, int column, View view) {
    arm.x = view.wide() ? column * 256 + (arm.x & 0xFF) : with_whole(arm.x, column);
}

// Whether the ground is under it.
bool grounded(const Arm &arm, const Player &player, const assets::AssetPack &pack,
              const assets::Area &area) {
    return is_solid(cell_kind(pack, area, player.camera / kSubpixels + column_of(arm),
                              (whole(arm.y) + kFeet) & 0xFF));
}

void fall(Arm &arm) {
    arm.speed_y -= kGravity;
    arm.y = (arm.y - arm.speed_y) & 0xFFFF;
}

void land(Arm &arm) {
    arm.y = with_whole(arm.y, whole(arm.y) & 0xF8);
    arm.state = 1;
}

void burst(Arm &arm) {
    start_animation(arm.animation, static_cast<AnimationId>(kBurstAnimation));
    arm.timer = kBurstTimer;
    arm.state = kBurning;
}

// The original takes the difference as a byte and flips it when it is negative, which is one
// short of its size: the player may be one more pixel away on the side where it is smaller.
bool near(int player, int arm) {
    const int difference = player - arm;
    return (difference >= 0 ? difference : -difference - 1) < kHurtReach;
}

// Marks it for freeing on the next update: the original overwrites its type.
void remove(Arm &arm) {
    arm.type = 0;
    arm.removed = true;
}

// What a throw that is an attack does to the player.
void attack_pose(Player &player, AnimationId standing, AnimationId crouching) {
    if (player.state != PlayerState::Attacking) {
        player.previous = player.state;
        player.state = PlayerState::Attacking;
    }
    player.attack_timer = kThrowAttackFrames;
    start_animation(player.animation,
                    player.previous == PlayerState::Crouching ? crouching : standing);
}

void throw_spear(Player &player, Arm &arm) {
    const bool swimming = player.state == PlayerState::Swimming ||
                          (player.state == PlayerState::Attacking &&
                           player.previous == PlayerState::Swimming);
    // Not again until the pose of the last throw is over.
    if (swimming && player.state == PlayerState::Attacking) {
        return;
    }
    if (player.state != PlayerState::Attacking) {
        player.previous = player.state;
        player.state = PlayerState::Attacking;
    }
    player.attack_timer = kThrowAttackFrames;
    // Swimming, the pose changes with the stroke (see the player's movement).
    if (!swimming) {
        start_animation(player.animation, static_cast<AnimationId>(kSpearThrowAnimation));
    }
    arm.type = Arm::kShot;
    arm.flags = kSpearFlags;
    arm.left = player.facing_left;
    arm.speed_x = kShotSpeed;
    arm.state = 0;
    arm.x = with_whole(arm.x, player.x / kSubpixels);
    arm.y = with_whole(arm.y, player.y / kSubpixels + (swimming ? 0 : kSpearDrop));
    start_animation(arm.animation, static_cast<AnimationId>(kSpearAnimation));
}

// The way the directions held send the boomerang: ahead when they say nothing, or nonsense.
void aim(Arm &arm, const Player &player, InputFrame held) {
    const bool right = held.held(Button::Right);
    const bool left = held.held(Button::Left);
    const bool up = held.held(Button::Up);
    const bool down = held.held(Button::Down);
    const bool odd = (right && left) || (up && down);
    const bool sideways = !odd && (right || left);
    const bool upright = !odd && (up || down);
    if (sideways && upright) {
        arm.up = up;
        arm.left = left;
        arm.speed_x = arm.speed_y = 0x1D0;
        arm.drag = arm.lift = 0x17;
    } else if (upright) {
        arm.up = up;
        arm.speed_x = 0;
        arm.speed_y = 0x280;
        arm.drag = 0;
        arm.lift = 0x20;
    } else {
        arm.left = sideways ? left : player.facing_left;
        arm.speed_x = 0x280;
        arm.speed_y = 0;
        arm.drag = 0x20;
        arm.lift = 0;
    }
}

// Moves it by its speeds, which are 16-bit and go negative as the boomerang turns.
void fly(Arm &arm, View view) {
    move_across(arm, view);
    arm.y = (arm.y + (arm.up ? -arm.speed_y : arm.speed_y)) & 0xFFFF;
}

// The screen moves under it. False when that leaves it out of the screen.
bool stays_on_screen(Arm &arm, int shift, View view) {
    if (whole(arm.y) < kEdge || whole(arm.y) >= 0x100 - kEdge) {
        return false;
    }
    set_column(arm, column_of(arm) + shift, view);
    return column_of(arm) >= kEdge - view.before && column_of(arm) < 0x100 - kEdge + view.after;
}

// How far apart, and which side, as the original subtracts: one more when it carries a borrow.
struct Gap {
    int distance = 0;
    bool before = false; // The player is left of it, or above.
};
Gap gap(int player, int arm, bool borrow) {
    const int difference = player - arm - (borrow ? 1 : 0);
    return difference >= 0 ? Gap{difference, false} : Gap{-difference - 1, true};
}

// Heads for the player: full speed along the longer way, in proportion along the other.
void home(Arm &arm, const Player &player, std::uint8_t frame) {
    // Every sixteenth frame the original plays the boomerang's sound first, which changes what
    // its first subtraction borrows.
    Gap rows = gap(player.y / kSubpixels, whole(arm.y), (frame & 0x0F) != 0);
    Gap columns = gap(player.x / kSubpixels, column_of(arm), rows.before);
    rows.distance = std::max(rows.distance, 1);
    columns.distance = std::max(columns.distance, 1);
    arm.up = rows.before;
    arm.left = columns.before;
    const bool sideways = columns.distance >= rows.distance;
    const int longer = sideways ? columns.distance : rows.distance;
    const int shorter = sideways ? rows.distance : columns.distance;
    const int ratio = longer < 0x80 ? shorter * 0x100 / longer : shorter * 0x80 / (longer >> 1);
    const int other = 2 * ratio + (ratio >> 1);
    arm.speed_x = sideways ? kHomingSpeed : other;
    arm.speed_y = sideways ? other : kHomingSpeed;
}

[[nodiscard]] bool negative(int speed) {
    return (speed & 0x8000) != 0;
}

// Whether a speed has turned back as fast as the boomerang flies. `limit` is negative.
[[nodiscard]] bool past(int speed, int limit) {
    return limit != 0 && (speed >> 8) == (limit >> 8) && (speed & 0xFF) < (limit & 0xFF);
}

void step_shot(Arm &arm, int shift, View view) {
    move_across(arm, view);
    if (!stays_on_screen(arm, shift, view)) {
        remove(arm);
    }
}

void step_boomerang(Arm &arm, const Player &player, int shift, std::uint8_t frame, View view) {
    // Out of the screen it starts back at once.
    const auto move = [&] {
        fly(arm, view);
        if (!stays_on_screen(arm, shift, view)) {
            arm.state = kHoming;
            return false;
        }
        return true;
    };
    switch (arm.state) {
    case kOut:
        if (--arm.timer == 0) {
            arm.state = kSlowing;
        } else {
            move();
        }
        break;
    case kSlowing:
        arm.speed_x = (arm.speed_x - arm.drag) & 0xFFFF;
        if (!negative(arm.speed_x)) {
            arm.speed_y = (arm.speed_y - arm.lift) & 0xFFFF;
        }
        if (negative(arm.speed_x) || negative(arm.speed_y)) {
            arm.speed_x = arm.speed_y = 0;
            arm.state = kTurning;
        } else {
            move();
        }
        break;
    case kTurning: {
        arm.speed_x = (arm.speed_x - arm.drag) & 0xFFFF;
        arm.speed_y = (arm.speed_y - arm.lift) & 0xFFFF;
        const bool both = arm.drag != 0 && arm.lift != 0;
        const int limit_x = both ? 0xFE30 : arm.drag != 0 ? 0xFD80 : 0;
        const int limit_y = both ? 0xFE30 : arm.drag == 0 ? 0xFD80 : 0;
        if (past(arm.speed_y, limit_y) || past(arm.speed_x, limit_x)) {
            arm.state = kHoming;
        } else {
            move();
        }
        break;
    }
    default: {
        home(arm, player, frame);
        const bool inside = move();
        // Caught. The first comparison carries a borrow when the boomerang is on the screen.
        const auto caught = [](int of_player, int of_arm, bool borrow) {
            const int difference = of_player - of_arm - (borrow ? 1 : 0);
            return (difference >= 0 ? difference : -difference - 1) < kCatchReach;
        };
        if (caught(player.x / kSubpixels, column_of(arm), inside) &&
            caught(player.y / kSubpixels, whole(arm.y), true)) {
            remove(arm);
        }
        break;
    }
    }
}

void hurt_player(Arm &arm, Player &player, Inventory &inventory, Objects &objects) {
    if (player.safety == 0 && near(player.x / kSubpixels, column_of(arm)) &&
        near(player.y / kSubpixels, whole(arm.y))) {
        hurt_by_weapon(player, inventory, objects, kDamage);
    }
}

void step_bomb(Arm &arm, Player &player, Inventory &inventory, Objects &objects,
               const assets::AssetPack &pack, const assets::Area &area, View) {
    switch (arm.state) {
    case 0:
        if (--arm.timer == 0) {
            burst(arm);
            objects.sounds.play(Sound::Bomb);
        } else {
            fall(arm);
            if (grounded(arm, player, pack, area)) {
                land(arm);
            }
        }
        break;
    case 1:
        if (--arm.timer == 0) {
            burst(arm);
            objects.sounds.play(Sound::Bomb);
        }
        break;
    default:
        if (--arm.timer == 0) {
            remove(arm);
        } else {
            hurt_player(arm, player, inventory, objects);
        }
        break;
    }
}

void step_fire(Arm &arm, Player &player, Inventory &inventory, Objects &objects,
               const assets::AssetPack &pack, const assets::Area &area, View view) {
    switch (arm.state) {
    case 0:
        move_across(arm, view);
        fall(arm);
        if (grounded(arm, player, pack, area)) {
            land(arm);
        }
        break;
    case 1:
        start_animation(arm.animation, static_cast<AnimationId>(kFlameAnimation));
        arm.timer = kFireTimer;
        arm.state = kBurning;
        objects.sounds.play(Sound::Flame);
        break;
    default:
        if (--arm.timer == 0) {
            remove(arm);
        } else {
            hurt_player(arm, player, inventory, objects);
        }
        break;
    }
}

} // namespace

void throw_arm(Player &player, Objects &objects, Inventory &inventory) {
    const auto free = std::find_if(objects.arms.begin(), objects.arms.end(),
                                   [](const Arm &arm) { return arm.type == 0 && !arm.removed; });
    if (free == objects.arms.end()) {
        return;
    }
    Arm &arm = *free;
    const int x = player.x / kSubpixels;
    const int y = player.y / kSubpixels;
    if (inventory.sub_weapon == 1 && inventory.ammo_1 > 0) {
        --inventory.ammo_1;
        arm.type = Arm::kBomb;
        arm.timer = kBombTimer;
        arm.flags = kBombFlags;
        arm.speed_y = 0;
        start_animation(arm.animation, static_cast<AnimationId>(kBombAnimation));
    } else if (inventory.sub_weapon == 2 && inventory.ammo_2 > 0) {
        --inventory.ammo_2;
        objects.sounds.play(Sound::Fire);
        // The player attacks, for a little while, as when throwing the yo-yo.
        if (player.state != PlayerState::Attacking) {
            player.previous = player.state;
            player.state = PlayerState::Attacking;
        }
        player.attack_timer = kFireAttackFrames;
        start_animation(player.animation, player.previous == PlayerState::Crouching
                                              ? AnimationId::CrouchAttack
                                              : AnimationId::Attack);
        arm.type = Arm::kFire;
        arm.flags = kFireFlags;
        arm.left = player.facing_left;
        arm.speed_y = kFireRise;
        arm.speed_x = kFireSpeed;
        start_animation(arm.animation, static_cast<AnimationId>(kFlameFlightAnimation));
    } else {
        return;
    }
    arm.state = 0;
    arm.x = with_whole(arm.x, x);
    arm.y = with_whole(arm.y, y);
}

void throw_weapon(Player &player, Objects &objects, Inventory &inventory, InputFrame held) {
    Arm &first = objects.shots[0];
    const bool first_free =
        objects.yoyo.stage == Yoyo::Stage::Gone && first.type == 0 && !first.removed;
    const int x = player.x / kSubpixels;
    const int y = player.y / kSubpixels;
    if (inventory.weapon == 0) {
        if (first.type == 0 && !first.removed) {
            throw_yoyo(player, objects);
        }
        return;
    }
    Arm *arm = first_free ? &first : nullptr;
    // Shots can use the second slot too.
    Arm &second = objects.shots[1];
    const bool shoots = inventory.weapon == 1 || inventory.weapon == kDivingWeapon;
    if (shoots && arm == nullptr && second.type == 0 && !second.removed) {
        arm = &second;
    }
    if (inventory.weapon == kDivingWeapon) {
        if (arm != nullptr) {
            const bool first_throw = arm->type == 0;
            throw_spear(player, *arm);
            if (first_throw && arm->type == Arm::kShot) {
                objects.sounds.play(Sound::Spear);
            }
        }
        return;
    }
    if (inventory.weapon == 1) {
        if (arm == nullptr) {
            return;
        }
        // The last shot leaves the player with the yo-yo, and without a slingshot.
        inventory.slingshot_shots = std::max(inventory.slingshot_shots - 1, 0);
        if (inventory.slingshot_shots == 0) {
            inventory.weapon = 0;
            inventory.has_slingshot = false;
        }
        objects.sounds.play(Sound::Slingshot);
        attack_pose(player, static_cast<AnimationId>(kShootAnimation),
                    static_cast<AnimationId>(kCrouchShootAnimation));
        arm->type = Arm::kShot;
        arm->flags = kShotFlags;
        arm->left = player.facing_left;
        arm->speed_x = kShotSpeed;
        start_animation(arm->animation, static_cast<AnimationId>(kShotAnimation));
    } else if (inventory.weapon == 2 && arm != nullptr) {
        attack_pose(player, AnimationId::Attack, AnimationId::CrouchAttack);
        arm->type = Arm::kBoomerang;
        arm->flags = kBoomerangFlags;
        arm->timer = kBoomerangTimer;
        aim(*arm, player, held);
        start_animation(arm->animation, static_cast<AnimationId>(kBoomerangAnimation));
    } else {
        return;
    }
    arm->state = 0;
    arm->x = with_whole(arm->x, x);
    arm->y = with_whole(arm->y, y);
}

void step_arms(Player &player, Objects &objects, Inventory &inventory,
               const assets::AssetPack &pack, const assets::Area &area, int shift,
               std::uint8_t frame, View view) {
    for (Arm &arm : objects.shots) {
        if (arm.removed) {
            arm.removed = false;
            arm.y = with_whole(arm.y, 0xF8);
        } else if (arm.type != 0) {
            if (arm.type == Arm::kShot) {
                step_shot(arm, shift, view);
            } else {
                if ((frame & 0x0F) == 0) {
                    objects.sounds.play(Sound::Boomerang);
                }
                step_boomerang(arm, player, shift, frame, view);
            }
            advance_animation(arm.animation, pack);
        }
    }
    for (Arm &arm : objects.arms) {
        if (arm.removed) {
            arm.removed = false;
            arm.y = with_whole(arm.y, 0xF8);
            continue;
        }
        if (arm.type == 0) {
            continue;
        }
        (arm.type == Arm::kBomb ? step_bomb : step_fire)(arm, player, inventory, objects, pack,
                                                         area, view);
        if (!stays_on_screen(arm, shift, view)) {
            remove(arm);
        }
        advance_animation(arm.animation, pack);
    }
}

} // namespace gd::game
