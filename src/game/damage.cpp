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
// Types that do something else than hurt on contact.
constexpr int kSpecial = 0x1A;
constexpr int kPickup = 0x37;

[[nodiscard]] bool touches(const Player &player, const Object &enemy, const assets::AssetPack &pack,
                           const assets::EnemyKind &kind) {
    const bool crouching = player.state == PlayerState::Crouching;
    const assets::HitBox &box = crouching ? pack.crouch_box : pack.player_box;
    const int column = enemy.x >> 8;
    const int centre = player.y / kSubpixels + (crouching ? 0 : kStandingCentre);
    return column >= 0 && column < kScreenWidth &&
           std::abs(column - player.x / kSubpixels) < box.x + kind.box.x &&
           std::abs(enemy.y - centre) < box.y + kind.box.y;
}

void hurt(Player &player, int damage) {
    player.safety = kSafeFrames;
    player.energy = std::max(player.energy - damage, 0);
    // Only a player on the ground is knocked back.
    const bool grounded = player.state == PlayerState::Standing ||
                          player.state == PlayerState::Walking ||
                          player.state == PlayerState::Crouching;
    if (player.energy == 0 || !grounded || player.medium == Medium::Water) {
        return;
    }
    if (player.state == PlayerState::Crouching) {
        player.y -= kCrouchRise * kSubpixels;
    }
    start_animation(player.animation, AnimationId::Stand);
    player.speed_x = player.facing_left ? kKnockbackSpeed : -kKnockbackSpeed;
    player.timer = kKnockbackFrames;
    player.state = PlayerState::Hurt;
}

} // namespace

void touch_enemies(Player &player, const Objects &objects, const assets::AssetPack &pack,
                   Clock clock) {
    for (std::size_t slot = kFirstDwellerSlot; slot < objects.slots.size(); ++slot) {
        const Object &enemy = objects.slots[slot];
        const auto type = static_cast<std::size_t>(enemy.type);
        if ((slot & 3U) != (clock.frame & 3U) || player.safety > 0 || type == 0 ||
            type >= pack.enemies.size() || type == kSpecial || type == kPickup ||
            (enemy.flags & assets::kHarmful) == 0) {
            continue;
        }
        const assets::EnemyKind &kind = pack.enemies[type];
        if (touches(player, enemy, pack, kind)) {
            hurt(player, kind.damage);
        }
    }
}

} // namespace gd::game
