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
// What bounces off the helmet: how it goes up and away.
constexpr int kBounceGravity = 0x18;
constexpr int kBounceRise = 0x180;
constexpr int kBounceDrift = 0x80;
constexpr int kBounceState = 3;
constexpr int kStandingCentre = 4;     // Rows below the reference point; none while crouching.
constexpr int kCrouchRise = 8;         // A crouching player stands up.
constexpr int kStunFrames = 0x20;
constexpr int kYoyoDamage = 1; // And of the slingshot and the boomerang.
constexpr std::uint8_t kYoyoReaches = 0x80; // Flag of an enemy the yo-yo can hit.
constexpr std::uint8_t kArmReaches = 0xEE;  // Flags that must be on both an enemy and a weapon.
constexpr std::uint8_t kBurning = 2;
// These do not die when their hit points run out: it is for their behaviour to deal with.
constexpr int kFirstSturdy = 0x25;
constexpr int kLastSturdy = 0x27;
constexpr int kPrizeAmount = 3; // Keys or ammunition in a pick-up,
constexpr int kHeartEnergy = 8;
constexpr int kSlingshotShots = 0x28;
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

void hurt(Player &player, Inventory &inventory, Objects &objects, int damage,
          bool by_weapon = false) {
    player.safety = kSafeFrames;
    if ((inventory.equipment & kVest) != 0) {
        damage = std::max(damage >> 1, 1);
    }
    inventory.energy = std::max(inventory.energy - damage, 0);
    if (inventory.energy > 0) {
        objects.sounds.play(Sound::Hurt);
    }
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
    if (frees && inventory.weapon == 0) {
        objects.yoyo.stage = Yoyo::Stage::Removed;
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

void hurt_by_weapon(Player &player, Inventory &inventory, Objects &objects, int damage) {
    hurt(player, inventory, objects, damage, true);
    player.safety = kWeaponSafeFrames;
}

namespace {

// Whether what the player wears keeps an enemy from hurting him. The helmet also sends it off.
[[nodiscard]] bool warded(const Player &player, Object &enemy, const Inventory &inventory,
                          Sounds &sounds) {
    const bool falls = enemy.type == ObjectType::Trap || enemy.type == ObjectType::Lurker;
    if ((inventory.equipment & kHelmet) != 0 && falls) {
        enemy.state = kBounceState;
        enemy.flags = 0;
        enemy.gravity = kBounceGravity;
        enemy.speed_y = -kBounceRise;
        enemy.speed_x = player.facing_left ? -kBounceDrift : kBounceDrift;
        sounds.play(Sound::Bounced);
        return true;
    }
    return (inventory.equipment & kCoat) != 0 && enemy.type == ObjectType::Burster;
}

void take(Object &pickup, Inventory &inventory, Sounds &sounds) {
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
    case Gift::Slingshot:
        inventory.slingshot_shots = kSlingshotShots;
        inventory.has_slingshot = true;
        break;
    }
    const auto gift = static_cast<Gift>(pickup.shot);
    sounds.play(gift == Gift::Keys     ? Sound::Keys
                : gift == Gift::Energy ? Sound::Energy
                                       : Sound::Taken);
    pickup.type = ObjectType::Removed;
}

// The thief makes off with the boomerang.
void steal(Object &thief, Inventory &inventory, const assets::AssetPack &pack, Sounds &sounds) {
    sounds.play(Sound::Stolen);
    inventory.has_boomerang = false;
    if (inventory.weapon == 2) {
        inventory.weapon = 0;
    }
    const auto &animations = pack.enemies[static_cast<std::size_t>(thief.type)].animations;
    if (animations.size() > 1) {
        start_animation(thief.animation, static_cast<AnimationId>(animations[1]));
    }
    thief.gravity = kTheftFrames;
    thief.state = 4;
}

// A thief on the player takes what it is after, or gives up.
void rob(const Player &player, Object &thief, Inventory &inventory, const assets::AssetPack &pack,
         Sounds &sounds, View view) {
    if (thief.shot != 0 || thief.state >= 3 ||
        std::abs(player.x / kSubpixels - (thief.x >> 8)) >= kTheftReachX ||
        std::abs(player.y / kSubpixels - thief.y) >= kTheftReachY) {
        return;
    }
    if (!inventory.has_boomerang) {
        send_off(thief, pack, player.x / kSubpixels, view);
        thief.fall_limit = 0;
        return;
    }
    steal(thief, inventory, pack, sounds);
}

// The tongue or the lance an enemy holds goes with it (0:B076, 0:A88D).
void let_go(Objects &objects, std::size_t holder) {
    for (std::size_t slot = holder + 1; slot < objects.slots.size(); ++slot) {
        Object &held = objects.slots[slot];
        const bool tongue = held.type == ObjectType::Tongue;
        const bool lance = held.type == ObjectType::Lance;
        if ((tongue && static_cast<std::size_t>(held.phase) == holder) ||
            (lance && static_cast<std::size_t>(held.shot) == holder)) {
            held.type = ObjectType::Removed;
        }
    }
}

// One landed blow: the enemy flashes, or dies, or (the sturdy ones) is knocked down.
void wound(Object &enemy, int damage, const assets::AssetPack &pack, Sounds &sounds) {
    enemy.hit_points = std::max(enemy.hit_points - damage, 0);
    const int type = static_cast<int>(enemy.type);
    const auto &heard = pack.sound.hit_sounds;
    if (enemy.hit_points == 0 && type >= kFirstSturdy && type <= kLastSturdy) {
        sounds.play(Sound::KnockedDown);
    } else if (static_cast<std::size_t>(type) < heard.size()) {
        sounds.play(heard[static_cast<std::size_t>(type)]);
    }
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

// Each weapon slot counts once for as long as it stays on an enemy. True on the frame it lands.
bool lands(Object &enemy, int slot, bool on_it) {
    const auto bit = static_cast<std::uint8_t>(1U << slot);
    const bool was = (enemy.struck & bit) != 0;
    enemy.struck = static_cast<std::uint8_t>(on_it ? enemy.struck | bit : enemy.struck & ~bit);
    return on_it && !was;
}

[[nodiscard]] bool overlaps(const Object &enemy, int x, int y, const assets::HitBox &reach,
                            const assets::EnemyKind &kind) {
    return std::abs((enemy.x >> 8) - x) < reach.x + kind.box.x &&
           std::abs(enemy.y - y) < reach.y + kind.box.y;
}

// The yo-yo, or what else is in the first two weapon slots, or a bomb or flame in the third (the
// fourth never hits). A bomb counts only while it goes off; a flame hits with a small box while it
// flies and a large one while it burns. A slingshot's shot is gone once it has hit.
void strike(Object &enemy, Objects &objects, Inventory &inventory, const assets::AssetPack &pack,
            const assets::EnemyKind &kind) {
    const Yoyo &yoyo = objects.yoyo;
    const bool yoyo_on = yoyo.flying() && (enemy.flags & kYoyoReaches) != 0 &&
                         overlaps(enemy, yoyo.x, yoyo.y, pack.yoyo_box, kind);
    std::array<Arm *, 3> slots{&objects.shots[0], &objects.shots[1], &objects.arms[0]};
    for (int slot = 0; slot < 3; ++slot) {
        Arm &arm = *slots[static_cast<std::size_t>(slot)];
        const bool used = arm.type != 0 && !arm.removed;
        if (slot == 0 && !used) {
            if (lands(enemy, slot, yoyo_on)) {
                wound(enemy, kYoyoDamage, pack, objects.sounds);
            }
            continue;
        }
        bool on_it = false;
        if (used && (enemy.flags & arm.flags & kArmReaches) != 0 &&
            (arm.type != Arm::kBomb || arm.state == kBurning)) {
            const std::size_t box = arm.type < Arm::kBomb    ? arm.type
                                    : arm.type == Arm::kBomb ? 5U
                                    : arm.state == kBurning  ? 6U
                                                             : 2U;
            on_it = overlaps(enemy, arm.x >> 8, (arm.y >> 8) & 0xFF,
                             pack.weapon_boxes[box], kind);
        }
        if (!lands(enemy, slot, on_it)) {
            continue;
        }
        if (arm.type == Arm::kBoomerang && enemy.type == ObjectType::Thief) {
            arm.type = 0;
            arm.removed = true;
            steal(enemy, inventory, pack, objects.sounds);
            continue;
        }
        const int damage = arm.type == Arm::kBomb   ? kind.bomb_damage
                           : arm.type == Arm::kFire ? kind.fire_damage
                                                    : kYoyoDamage;
        if (arm.type == Arm::kShot) {
            arm.type = 0;
            arm.removed = true;
        }
        wound(enemy, damage, pack, objects.sounds);
    }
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
constexpr int kBufferRoom = 40;    // A column takes its turn while the buffer holds less.
constexpr int kColumnBytes = 37;   // What goes into it: a column,
constexpr int kStripBytes = 37;    // a strip of background (every sixth one is shorter),
constexpr int kEnergyBytes = 24;   // the energy bar,
constexpr int kFigureBytes = 10;   // one of the other figures.
constexpr int kStripAhead = 0x160; // How far from the camera the strips are drawn, to the right
constexpr int kStripBehind = 0x80; // and to the left.
constexpr int kPushesRight = 0xA1; // Where on the screen the player pushes the view on,
constexpr int kPushesLeft = 0x60;  // and back.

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

std::vector<ColumnView> falling_columns(const Objects &objects, const assets::Area &area) {
    std::vector<ColumnView> views;
    for (const ColumnList &list : kColumnLists) {
        if (list.layer != area.layer || list.area != area.index) {
            continue;
        }
        for (int i = 0; i < list.count; ++i) {
            const int entry = list.first + 2 * i;
            const FallingColumn &column =
                objects.falling[static_cast<std::size_t>((entry >> 1) & 1)];
            views.push_back({list.columns[static_cast<std::size_t>(i)],
                             column.entry == entry ? column.timer : 0});
        }
    }
    return views;
}

void step_falling_columns(Player &player, Inventory &inventory, Objects &objects,
                          const assets::Area &area, bool alive) {
    // Everything drawn goes through one buffer, and a column only takes its turn while little is
    // in it. A column takes most of it, so does the background, drawn a strip at a time while the
    // view moves or the player pushes it, and less so the figures of the status bar.
    const int view = player.camera / kSubpixels;
    const int left = area.first_screen * kScreenWidth;
    const int right = left + static_cast<int>(area.screens.size()) * kScreenWidth;
    // 6:8786. The dead no longer decide: what was being drawn goes on being drawn.
    if (alive) {
        const int x = player.x / kSubpixels;
        // Pushing against a wall counts too, and so does the view catching up with a player.
        const bool held = player.x == objects.columns_x; // Where it was, moving or not.
        // The view is moved before a player who stops has lost its speed.
        const int speed = player.speed_x != 0 ? player.speed_x : objects.columns_speed;
        const bool on = player.camera > objects.columns_camera ||
                        (held && speed > 0 && x >= kPushesRight &&
                         view < right - kScreenWidth);
        const bool back = player.camera < objects.columns_camera ||
                          (held && speed < 0 && x <= kPushesLeft && view > left);
        objects.columns_scroll = on ? 1 : back ? -1 : 0;
        objects.columns_camera = player.camera;
        objects.columns_x = player.x;
        objects.columns_speed = player.speed_x;
    }
    if (objects.crushing && player.safety == 0 && (inventory.equipment & kCoat) == 0) {
        hurt(player, inventory, objects, kColumnDamage);
    }
    objects.crushing = false;

    int buffered = 0;
    if ((objects.columns_scroll > 0 && view + kStripAhead < right) ||
        (objects.columns_scroll < 0 && view - kStripBehind >= left)) {
        buffered += kStripBytes;
    }
    const std::array<int, 5> figures{inventory.energy, inventory.keys, inventory.ammo_1,
                                     inventory.ammo_2, inventory.slingshot_shots};
    if (const auto &before = objects.columns_figures; before[0] >= 0) {
        if (figures[0] != before[0]) {
            buffered += kEnergyBytes;
        }
        if (!std::equal(figures.begin() + 1, figures.end(), before.begin() + 1)) {
            buffered += kFigureBytes;
        }
    }
    objects.columns_figures = figures;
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
            // With the buffer too full, a column only notices its place.
            if (buffered >= kBufferRoom) {
                continue;
            }
            buffered += column.timer < kColumnDrawn ? kColumnBytes : 0;
            if (column.timer == 0) {
                objects.sounds.play(Sound::Column);
            }
            if (column.timer >= kColumnFirst && column.timer < kColumnLast &&
                under_column(player, offset & 0xFF, (offset >> 8) & 0xFF)) {
                objects.crushing = true;
            }
            column.timer = column.timer + 1 >= kColumnCycle ? 0 : column.timer + 1;
        }
    }
}

void resolve_contacts(Player &player, Inventory &inventory, Objects &objects,
                      const assets::AssetPack &pack, Clock clock, View view) {
    for (std::size_t slot = kFirstDwellerSlot; slot < objects.slots.size(); ++slot) {
        Object &enemy = objects.slots[slot];
        const auto type = static_cast<std::size_t>(enemy.type);
        const int column = enemy.x >> 8;
        if ((slot & 3U) != (clock.frame & 3U) || type == 0 || type >= pack.enemies.size() ||
            column < -view.before || column >= kScreenWidth + view.after || enemy.hidden) {
            continue;
        }
        const assets::EnemyKind &kind = pack.enemies[type];
        // A pick-up is taken even by a player who cannot be hurt.
        // A flashing enemy is checked twice on its turn, before and after its count goes down
        // (0:8008).
        const bool flashing = enemy.stun > 0;
        const bool special = enemy.type == ObjectType::Pickup;
        if ((enemy.flags & assets::kHarmful) != 0 && (special || player.safety == 0) &&
            touches(player, enemy, pack, kind)) {
            if (special) {
                take(enemy, inventory, objects.sounds);
            } else if (enemy.type == ObjectType::Thief) {
                // It cannot take a boomerang that is in the air.
                const Arm &first = objects.shots[0];
                if (first.type != Arm::kBoomerang || first.removed || !inventory.has_boomerang) {
                    rob(player, enemy, inventory, pack, objects.sounds, view);
                }
            } else if (warded(player, enemy, inventory, objects.sounds)) {
                // As a check that finds no contact: the weapons still have their turn.
                strike(enemy, objects, inventory, pack, kind);
            } else {
                hurt(player, inventory, objects, kind.damage);
                // The second check finds the player safe, and the weapons have their turn.
                if (flashing) {
                    strike(enemy, objects, inventory, pack, kind);
                }
            }
        } else {
            strike(enemy, objects, inventory, pack, kind);
            // A blow the first of the two lands is one count down by the end of the frame.
            if (flashing && enemy.stun == kStunFrames) {
                --enemy.stun;
            }
        }
        // The later slots have their turns after it in the original, and see it dead.
        if (enemy.type == ObjectType::Dying) {
            let_go(objects, slot);
        }
    }
}

} // namespace gd::game
