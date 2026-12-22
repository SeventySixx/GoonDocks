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

int whole(int fixed) {
    return (fixed >> 8) & 0xFF;
}

// The two slots' places on screen are one byte, whole pixels, with a fraction apart.
int with_whole(int fixed, int pixels) {
    return (pixels & 0xFF) << 8 | (fixed & 0xFF);
}

// Whether the ground is under it.
bool grounded(const Arm &arm, const Player &player, const assets::AssetPack &pack,
              const assets::Area &area) {
    return is_solid(cell_kind(pack, area, player.camera / kSubpixels + whole(arm.x),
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

void hurt_player(Arm &arm, Player &player, Inventory &inventory, Objects &objects) {
    if (player.safety == 0 && near(player.x / kSubpixels, whole(arm.x)) &&
        near(player.y / kSubpixels, whole(arm.y))) {
        hurt_by_weapon(player, inventory, objects.yoyo, kDamage);
    }
}

void step_bomb(Arm &arm, Player &player, Inventory &inventory, Objects &objects,
               const assets::AssetPack &pack, const assets::Area &area) {
    switch (arm.state) {
    case 0:
        if (--arm.timer == 0) {
            burst(arm);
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
               const assets::AssetPack &pack, const assets::Area &area) {
    switch (arm.state) {
    case 0:
        arm.x = (arm.x + (arm.left ? -arm.speed_x : arm.speed_x)) & 0xFFFF;
        fall(arm);
        if (grounded(arm, player, pack, area)) {
            land(arm);
        }
        break;
    case 1:
        start_animation(arm.animation, static_cast<AnimationId>(kFlameAnimation));
        arm.timer = kFireTimer;
        arm.state = kBurning;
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

void step_arms(Player &player, Objects &objects, Inventory &inventory,
               const assets::AssetPack &pack, const assets::Area &area, int shift) {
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
                                                         area);
        // Out of the screen it is gone; the screen moves under it as the camera scrolls.
        if (whole(arm.y) < kEdge || whole(arm.y) >= 0x100 - kEdge) {
            remove(arm);
        } else {
            arm.x = with_whole(arm.x, whole(arm.x) + shift);
            if (whole(arm.x) < kEdge || whole(arm.x) >= 0x100 - kEdge) {
                remove(arm);
            }
        }
        advance_animation(arm.animation, pack);
    }
}

} // namespace gd::game
