#include "game/damage.hpp"

#include "core/screen.hpp"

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
// Types that do something else than hurt on contact.
constexpr int kSpecial = 0x1A;
constexpr int kPickup = 0x37;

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
        enemy.type = ObjectType::Dying;
        enemy.state = 0;
        enemy.flags = 0;
        enemy.stun = 0;
        enemy.blink = 0;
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
            type == kSpecial || type == kPickup || column < 0 || column >= kScreenWidth) {
            continue;
        }
        const assets::EnemyKind &kind = pack.enemies[type];
        if ((enemy.flags & assets::kHarmful) != 0 && player.safety == 0 &&
            touches(player, enemy, pack, kind)) {
            hurt(player, inventory, objects.yoyo, kind.damage);
        } else {
            strike(enemy, objects.yoyo, pack, kind);
        }
    }
}

} // namespace gd::game
