#include "game/damage.hpp"

#include "core/screen.hpp"
#include "game/enemies.hpp"

#include <algorithm>
#include <cstdlib>

namespace gd::game {
namespace {

constexpr int kSafeFrames = 60;
constexpr int kKnockbackFrames = 8;
constexpr int kKnockbackSpeed = 0x180; // Away from where the player faces.
constexpr int kStandingCentre = 4;     // Rows below the reference point; none while crouching.
constexpr int kCrouchRise = 8;         // A crouching player stands up.
constexpr int kStunFrames = 0x20;
constexpr int kYoyoDamage = 1;
constexpr std::uint8_t kYoyoReaches = 0x80; // Flag of an enemy the yo-yo can hit.
// These do not die when their hit points run out: it is for their behaviour to deal with.
constexpr int kFirstSturdy = 0x25;
constexpr int kLastSturdy = 0x27;
constexpr int kPrizeAmount = 3; // Keys or ammunition in a pick-up,
constexpr int kHeartEnergy = 8;
constexpr int kSpecialUses = 0x28;
constexpr int kTheftReachX = 9; // A thief has to be this close, on top of touching.
constexpr int kTheftReachY = 12;
constexpr int kTheftFrames = 0x60;

[[nodiscard]] bool touches(const Player &player, const Object &enemy, const assets::AssetPack &pack,
                           const assets::EnemyKind &kind) {
    const bool crouching = player.stance() == PlayerState::Crouching;
    const assets::HitBox &box = crouching ? pack.crouch_box : pack.player_box;
    const int column = enemy.x >> 8;
    const int centre = player.y / kSubpixels + (crouching ? 0 : kStandingCentre);
    return !enemy.hidden && std::abs(column - player.x / kSubpixels) < box.x + kind.box.x &&
           std::abs(enemy.y - centre) < box.y + kind.box.y;
}

void hurt(Player &player, Inventory &inventory, Yoyo &yoyo, int damage) {
    player.safety = kSafeFrames;
    inventory.energy = std::max(inventory.energy - damage, 0);
    const PlayerState stance = player.stance();
    // Only a player on the ground is knocked back.
    const bool grounded = stance == PlayerState::Standing || stance == PlayerState::Walking ||
                          stance == PlayerState::Crouching;
    if (inventory.energy == 0 || !grounded || player.medium == Medium::Water) {
        return;
    }
    // The original empties the weapon's slot whether or not it is in use.
    if (player.state == PlayerState::Attacking || stance == PlayerState::Crouching) {
        yoyo.stage = Yoyo::Stage::Removed;
    }
    if (stance == PlayerState::Crouching) {
        player.y -= kCrouchRise * kSubpixels;
    }
    start_animation(player.animation, AnimationId::Stand);
    player.speed_x = player.facing_left ? kKnockbackSpeed : -kKnockbackSpeed;
    player.timer = kKnockbackFrames;
    player.state = PlayerState::Hurt;
}

void take(Object &pickup, Inventory &inventory) {
    const auto add = [](int &stock, int amount, int most) {
        stock = std::min(stock + amount, most);
    };
    switch (static_cast<Gift>(pickup.shot)) {
    case Gift::Ammo2:
        add(inventory.ammo_2, kPrizeAmount, inventory.max_ammo_2);
        break;
    case Gift::Ammo1:
        add(inventory.ammo_1, kPrizeAmount, inventory.max_ammo_1);
        break;
    case Gift::Energy:
        add(inventory.energy, kHeartEnergy, inventory.max_energy());
        break;
    case Gift::Keys:
        add(inventory.keys, kPrizeAmount, inventory.max_keys);
        break;
    case Gift::Special:
        inventory.special_uses = kSpecialUses;
        inventory.has_special = true;
        break;
    }
    pickup.type = ObjectType::Removed;
}

// A thief on the player takes what it is after, or gives up.
void rob(const Player &player, Object &thief, Inventory &inventory, const assets::AssetPack &pack) {
    if (thief.shot != 0 || thief.state >= 3 ||
        std::abs(player.x / kSubpixels - (thief.x >> 8)) >= kTheftReachX ||
        std::abs(player.y / kSubpixels - thief.y) >= kTheftReachY) {
        return;
    }
    if (!inventory.guarded_item) {
        send_off(thief, pack, player.x / kSubpixels);
        thief.fall_limit = 0;
        return;
    }
    inventory.guarded_item = false;
    const auto &animations = pack.enemies[static_cast<std::size_t>(thief.type)].animations;
    if (animations.size() > 1) {
        start_animation(thief.animation, static_cast<AnimationId>(animations[1]));
    }
    thief.gravity = kTheftFrames;
    thief.state = 4;
}

void strike(Object &enemy, const Yoyo &yoyo, const assets::AssetPack &pack,
            const assets::EnemyKind &kind) {
    const bool on_it = yoyo.flying() && (enemy.flags & kYoyoReaches) != 0 &&
                       std::abs((enemy.x >> 8) - yoyo.x) < pack.yoyo_box.x + kind.box.x &&
                       std::abs(enemy.y - yoyo.y) < pack.yoyo_box.y + kind.box.y;
    if (!on_it || enemy.struck) {
        enemy.struck = on_it;
        return;
    }
    enemy.struck = true;
    enemy.hit_points = std::max(enemy.hit_points - kYoyoDamage, 0);
    const int type = static_cast<int>(enemy.type);
    if (enemy.hit_points > 0) {
        enemy.stun = kStunFrames;
    } else if (type < kFirstSturdy || type > kLastSturdy) {
        enemy.fall_limit = type; // Which it was: not all leave a pick-up.
        enemy.type = ObjectType::Dying;
        enemy.state = 0;
        enemy.flags = 0;
        enemy.stun = 0;
        enemy.blink = 0;
    } else {
        // Knocked down, not killed.
        enemy.state = 4;
        enemy.phase = 0;
    }
}

} // namespace

void resolve_contacts(Player &player, Inventory &inventory, Objects &objects,
                      const assets::AssetPack &pack, Clock clock) {
    for (std::size_t slot = kFirstDwellerSlot; slot < objects.slots.size(); ++slot) {
        Object &enemy = objects.slots[slot];
        const auto type = static_cast<std::size_t>(enemy.type);
        const int column = enemy.x >> 8;
        if ((slot & 3U) != (clock.frame & 3U) || type == 0 || type >= pack.enemies.size() ||
            column < 0 || column >= kScreenWidth) {
            continue;
        }
        const assets::EnemyKind &kind = pack.enemies[type];
        // A pick-up is taken even by a player who cannot be hurt.
        const bool special = enemy.type == ObjectType::Pickup;
        if ((enemy.flags & assets::kHarmful) != 0 && (special || player.safety == 0) &&
            touches(player, enemy, pack, kind)) {
            if (special) {
                take(enemy, inventory);
            } else if (enemy.type == ObjectType::Thief) {
                rob(player, enemy, inventory, pack);
            } else {
                hurt(player, inventory, objects.yoyo, kind.damage);
            }
        } else {
            strike(enemy, objects.yoyo, pack, kind);
        }
    }
}

} // namespace gd::game
