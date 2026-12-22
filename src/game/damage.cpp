#include "game/damage.hpp"

#include "core/screen.hpp"
#include "game/enemies.hpp"

#include <algorithm>
#include <array>
#include <cstdlib>

namespace gd::game {
namespace {

constexpr int kSafeFrames = 60;
constexpr int kWeaponSafeFrames = 62; // The same, set before the frame's own count.
constexpr int kKnockbackFrames = 8;
constexpr int kKnockbackSpeed = 0x180; // Away from where the player faces.
constexpr int kStandingCentre = 4;     // Rows below the reference point; none while crouching.
constexpr int kCrouchRise = 8;         // A crouching player stands up.
constexpr int kStunFrames = 0x20;
constexpr int kYoyoDamage = 1;
constexpr std::uint8_t kYoyoReaches = 0x80; // Flag of an enemy the yo-yo can hit.
constexpr std::uint8_t kArmReaches = 0xEE;  // Flags that must be on both an enemy and a weapon.
constexpr std::uint8_t kBurning = 2;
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

void hurt(Player &player, Inventory &inventory, Yoyo &yoyo, int damage, bool by_weapon = false) {
    player.safety = kSafeFrames;
    inventory.energy = std::max(inventory.energy - damage, 0);
    const PlayerState stance = player.stance();
    // Only a player on the ground is knocked back.
    const bool grounded = stance == PlayerState::Standing || stance == PlayerState::Walking ||
                          stance == PlayerState::Crouching;
    if (inventory.energy == 0 || !grounded || player.medium == Medium::Water) {
        return;
    }
    // The original empties the weapon's slot whether or not it is in use. A blast does it only to
    // a player attacking on his feet; contact also does it to one who crouches.
    const bool crouching = stance == PlayerState::Crouching;
    const bool frees = by_weapon ? player.state == PlayerState::Attacking && !crouching
                                 : player.state == PlayerState::Attacking || crouching;
    if (frees) {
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

} // namespace

void hurt_by_weapon(Player &player, Inventory &inventory, Yoyo &yoyo, int damage) {
    hurt(player, inventory, yoyo, damage, true);
    player.safety = kWeaponSafeFrames;
}

namespace {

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

// One landed blow: the enemy flashes, or dies, or (the sturdy ones) is knocked down.
void wound(Object &enemy, int damage) {
    enemy.hit_points = std::max(enemy.hit_points - damage, 0);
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
    wound(enemy, kYoyoDamage);
}

// A bomb counts only while it goes off; a flame hits with a small box while it flies and a large
// one while it burns. Only the first of the two slots hits anything.
void strike_arm(Object &enemy, const Arm &arm, const assets::AssetPack &pack,
                const assets::EnemyKind &kind) {
    bool on_it = false;
    if (arm.type != 0 && !arm.removed && (enemy.flags & arm.flags & kArmReaches) != 0 &&
        (arm.type != Arm::kBomb || arm.state == kBurning)) {
        const std::size_t box = arm.type == Arm::kBomb ? 5 : arm.state == kBurning ? 6 : 2;
        const assets::HitBox &reach = pack.weapon_boxes[box];
        on_it = std::abs((enemy.x >> 8) - ((arm.x >> 8) & 0xFF)) < reach.x + kind.box.x &&
                std::abs(enemy.y - ((arm.y >> 8) & 0xFF)) < reach.y + kind.box.y;
    }
    if (!on_it || enemy.struck_by_arm) {
        enemy.struck_by_arm = on_it;
        return;
    }
    enemy.struck_by_arm = true;
    wound(enemy, arm.type == Arm::kBomb ? kind.bomb_damage : kind.fire_damage);
}

// The world columns of the falling ceilings, in the order of the original's list, with the offset
// of each one in that list (two bytes apiece; the lists of the areas are apart).
struct ColumnList {
    std::uint8_t layer;
    std::uint8_t area;
    int first;
    std::array<int, 5> columns;
    int count;
};
constexpr std::array<ColumnList, 2> kColumnLists{{
    {1, 5, 0, {0x080, 0x1E0, 0x260, 0x4A0, 0x540}, 5},
    {1, 6, 12, {0x1E0, 0x280, 0x520, 0x660, 0}, 4},
}};
constexpr int kColumnDamage = 8;
constexpr int kColumnFirst = 5; // Frames of the timer in which it hurts, from and up to.
constexpr int kColumnLast = 0x2D;
constexpr int kColumnCycle = 0xFA;
constexpr int kColumnDrawn = 0x32; // Frames of the timer in which the column is drawn.
constexpr int kColumnWidth = 0x20;
constexpr int kColumnTop = 0x38;
constexpr int kColumnBottom = 0xE0;

[[nodiscard]] bool under_column(const Player &player, int low, int high) {
    int left = low;
    int right = low + kColumnWidth;
    const int carry = right >> 8;
    right &= 0xFF;
    const int sum = (high + carry) & 0xFF;
    if (sum == 1) {
        right = 0xFF;
    } else if (sum != 0 && (high & 0x80) != 0) {
        left = 0;
    }
    const int x = player.x / kSubpixels;
    const int y = player.y / kSubpixels;
    return x >= left && x < right && y >= kColumnTop && y < kColumnBottom;
}

} // namespace

void step_falling_columns(Player &player, Inventory &inventory, Objects &objects,
                          const assets::Area &area) {
    // Drawing a column takes most of the original's buffer for the video chip, so a column that
    // follows one is left alone if the camera moved on this frame or the last, or the energy
    // changed.
    const int camera = player.camera / kSubpixels;
    const bool scrolled = camera != objects.columns_camera;
    bool busy = scrolled || objects.columns_scrolled;
    objects.columns_camera = camera;
    objects.columns_scrolled = scrolled;
    if (objects.crushing && player.safety == 0) {
        hurt(player, inventory, objects.yoyo, kColumnDamage);
        busy = true;
    }
    objects.crushing = false;
    bool drawn = false;
    for (const ColumnList &list : kColumnLists) {
        if (list.layer != area.layer || list.area != area.index) {
            continue;
        }
        for (int i = 0; i < list.count; ++i) {
            const int entry = list.first + 2 * i;
            const int offset =
                list.columns[static_cast<std::size_t>(i)] - player.camera / kSubpixels;
            // On screen, or just left of it.
            if (offset < -kColumnWidth || offset > 0xFF) {
                continue;
            }
            FallingColumn &column = objects.falling[static_cast<std::size_t>((entry >> 1) & 1)];
            if (column.entry != entry) {
                column = FallingColumn{entry, 0};
            }
            // What a column draws fills the original's buffer for the video chip, and the columns
            // after it only notice their place.
            if (drawn && busy) {
                continue;
            }
            drawn = column.timer < kColumnDrawn;
            if (column.timer >= kColumnFirst && column.timer < kColumnLast &&
                under_column(player, offset & 0xFF, (offset >> 8) & 0xFF)) {
                objects.crushing = true;
            }
            column.timer = column.timer + 1 >= kColumnCycle ? 0 : column.timer + 1;
        }
    }
}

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
            strike_arm(enemy, objects.arms[0], pack, kind);
        }
    }
}

} // namespace gd::game
