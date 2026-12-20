#include "game/enemies.hpp"

#include "core/screen.hpp"
#include "game/collision.hpp"

#include <cstdint>
#include <cstdlib>

// Behaviours of the enemies, a port of the original's; the numbers of its routines are given
// for the one who needs to compare (all in PRG bank 0). Positions and speeds are 8.8.
namespace gd::game {
namespace {

constexpr int kPuffFrames = 0x40; // Before an enemy is there for good, a puff of smoke.
constexpr int kPuff = 0x0D;       // Its animation.

constexpr int kJumpGravity = 0x20; // Type 1 jumps.
constexpr int kJumpSpeed = -0x300;
constexpr int kJumpFallLimit = 3;
constexpr int kLandedFrames = 0x20;
constexpr int kFloorStep = 3;            // How far ahead of itself an enemy looks for ground.
constexpr int kBounceType = 0x0C;        // The only type that bounces off a ceiling.
constexpr int kWalkerFallGravity = 0x28; // Type 4 falls,
constexpr int kWalkerFallLimit = 3;
constexpr int kChargeFrames = 0x16;   // and charges at a player in view.
constexpr int kChargeRows = 0x28;     // Seen this near in rows
constexpr int kChargeColumns = 0x38;  // and columns, if it looks at the player.
constexpr int kChargeFactor = 2;      // The speed is multiplied by 1 << this.
constexpr int kChargeStop = 0x0C;     // It stops this far beyond the player.
constexpr int kCooldownFrames = 0x28; // Type 4 turns when it has walked this long.
constexpr int kTurnShort = 0x20;
constexpr int kHoverGravity = 0x1C; // Type 5 hovers up and down,
constexpr int kHoverLimit = 2;      // up to this speed in rows a frame,
constexpr int kDiveNear = 0x20;     // and dives on a player this many columns away,
constexpr int kDiveFar = 0x30;      // up to this many.
constexpr int kDiveWait = 0x28;
constexpr int kDiveLimit = 0x7F; // A dive does not turn back.
constexpr int kDiveTop = 0x38;   // It goes when it is out of this window.
constexpr int kDiveBottom = 0xD8;
constexpr int kDiveStep = 4; // Distance, in bits, for one of its speeds.
constexpr int kLeftThird = 0x40;
constexpr int kRightThird = 0xC0;

// What a cell is, in the original's numbers.
enum Cell : int { kEmpty, kLadder, kSolid, kAlternate };

[[nodiscard]] const assets::EnemyKind &kind_of(const Object &enemy, const Surroundings &world) {
    return world.pack.enemies[static_cast<std::size_t>(enemy.type)];
}

[[nodiscard]] int column_of(const Object &enemy) {
    return enemy.x >> 8;
}

// The column as the original keeps it, in a byte.
[[nodiscard]] int byte_column(const Object &enemy) {
    return column_of(enemy) & 0xFF;
}

[[nodiscard]] int player_column(const Surroundings &world) {
    return world.player_x & 0xFF;
}

// The original keeps one byte of flags for being off the screen, or at its edge.
[[nodiscard]] bool outside(const Object &enemy) {
    return column_of(enemy) < 0 || column_of(enemy) >= kScreenWidth || enemy.hidden;
}

void animate(Object &enemy, const Surroundings &world, std::size_t index) {
    const auto &list = kind_of(enemy, world).animations;
    if (index < list.size()) {
        start_animation(enemy.animation, static_cast<AnimationId>(list[index]));
    }
}

void next_state(Object &enemy) {
    ++enemy.state;
}

// Counts a byte down; true when it reaches zero.
[[nodiscard]] bool count_down(int &counter) {
    counter = (counter - 1) & 0xFF;
    return counter == 0;
}

[[nodiscard]] int wrap16(int value) {
    return static_cast<std::int16_t>(value);
}

// 911E and 9131: what every enemy does after it appears.
void appear(Object &enemy, const Surroundings &world) {
    if (enemy.state == 0) {
        enemy.flags = 0;
        enemy.timer = kPuffFrames;
        start_animation(enemy.animation, static_cast<AnimationId>(kPuff));
        next_state(enemy);
    } else if (--enemy.timer == 0) {
        const assets::EnemyKind &kind = kind_of(enemy, world);
        enemy.flags = kind.flags;
        enemy.hit_points = kind.hit_points;
        next_state(enemy);
    }
}

// 98A1 and 98C3: goes one way or the other at the speed of its type.
void go(Object &enemy, const Surroundings &world, bool rightwards) {
    const int speed = kind_of(enemy, world).speed;
    enemy.direction = rightwards ? 0 : 1;
    enemy.speed_x = rightwards ? speed : wrap16(-speed);
}

// 989C: towards the player; off the screen, towards the right half.
void go_towards_player(Object &enemy, const Surroundings &world) {
    go(enemy, world,
       outside(enemy) ? byte_column(enemy) >= 0x80 : player_column(world) >= byte_column(enemy));
}

// 98DA.
void go_to_far_side(Object &enemy, const Surroundings &world) {
    go(enemy, world, byte_column(enemy) >= 0x80);
}

// 98E1.
void turn_round(Object &enemy, const Surroundings &world) {
    go(enemy, world, enemy.direction != 0);
}

[[nodiscard]] int cell_at(const Object &enemy, const Surroundings &world, int across, int down) {
    return static_cast<int>(cell_kind(
        world.pack, world.area, world.camera + column_of(enemy) + across, (enemy.y + down) & 0xFF));
}

// The original tells cells apart with a number that is not the order of CellKind: it asks for 1
// and 2 where this asks for a solid cell, and for 0 and 3 where it asks for a way through.
[[nodiscard]] bool blocks(int cell) {
    return cell == kSolid || cell == kAlternate;
}

[[nodiscard]] bool lets_through(int cell) {
    return cell == kEmpty || cell == kLadder;
}

// Towards where the enemy looks.
[[nodiscard]] int ahead(const Object &enemy, int distance) {
    return enemy.direction != 0 ? -distance : distance;
}

// What an enemy finds around it (99CA, 998D and 9942 of the original).
struct Probe {
    bool no_ground_ahead = false; // A little ahead, at its feet.
    bool wall = false;
    bool ceiling = false;
};

[[nodiscard]] Probe look_ahead(const Object &enemy, const Surroundings &world) {
    const assets::EnemyKind &kind = kind_of(enemy, world);
    Probe probe;
    probe.no_ground_ahead =
        lets_through(cell_at(enemy, world, ahead(enemy, kFloorStep), kind.reach.y));
    probe.wall = blocks(cell_at(enemy, world, ahead(enemy, kind.reach.x), 0));
    return probe;
}

[[nodiscard]] bool wall_in_the_way(const Object &enemy, const Surroundings &world) {
    const assets::EnemyKind &kind = kind_of(enemy, world);
    return blocks(cell_at(enemy, world, ahead(enemy, kind.reach.x), kind.reach.y)) ||
           blocks(cell_at(enemy, world, ahead(enemy, kind.reach.x), 0));
}

[[nodiscard]] bool ceiling_above(const Object &enemy, const Surroundings &world) {
    const assets::EnemyKind &kind = kind_of(enemy, world);
    return blocks(cell_at(enemy, world, 0, -kind.reach.y));
}

void move_x(Object &enemy) {
    enemy.x += enemy.speed_x;
}

void move_y(Object &enemy) {
    const int total = ((enemy.y << 8) | enemy.y_fraction) + enemy.speed_y;
    enemy.y_fraction = total & 0xFF;
    enemy.y = (total >> 8) & 0xFF;
}

// 97EC: the feet go to the top of a row of tiles.
void settle(Object &enemy, const Surroundings &world) {
    const int below = kind_of(enemy, world).reach.y;
    enemy.y = ((enemy.y & 0xF8) + (-(below & 7) & 7)) & 0xFF;
    enemy.y_fraction = 0;
}

// 91AB: a jump or a fall, and what it meets. When it lands, the state moves on.
void fall(Object &enemy, const Surroundings &world) {
    enemy.speed_y = wrap16(enemy.speed_y + enemy.gravity);
    if (enemy.speed_y >= 0) {
        const int rows = enemy.speed_y >> 8;
        if (rows > enemy.fall_limit ||
            (rows == enemy.fall_limit && (enemy.speed_y & 0xFF) >= enemy.timer)) {
            enemy.speed_y = enemy.fall_limit * 256 + enemy.timer;
        }
    }
    move_y(enemy);
    const int before = enemy.x;
    move_x(enemy);
    if (wall_in_the_way(enemy, world)) {
        enemy.x = before;
    }
    if (ceiling_above(enemy, world) && enemy.speed_y < 0) {
        enemy.speed_y = wrap16(-enemy.speed_y);
        if (static_cast<int>(enemy.type) == kBounceType) {
            return;
        }
    }
    if (look_ahead(enemy, world).no_ground_ahead) {
        return;
    }
    settle(enemy, world);
    enemy.timer = kLandedFrames;
    next_state(enemy);
}

// Type 1: jumps from place to place.
void jumper(Object &enemy, const Surroundings &world) {
    switch (enemy.state) {
    case 2:
        animate(enemy, world, 0);
        go_towards_player(enemy, world);
        next_state(enemy);
        break;
    case 3:
        enemy.gravity = kJumpGravity;
        enemy.speed_y = kJumpSpeed;
        enemy.fall_limit = kJumpFallLimit;
        enemy.timer = 0;
        next_state(enemy);
        break;
    case 4:
        fall(enemy, world);
        if (enemy.state != 4) {
            animate(enemy, world, 1);
        }
        break;
    default:
        if (--enemy.timer != 0) {
            break;
        }
        animate(enemy, world, 0);
        enemy.state = 3;
        if (outside(enemy)) {
            go_to_far_side(enemy, world);
        } else {
            switch (world.clock.random & 3) {
            case 0:
                go_to_far_side(enemy, world);
                break;
            case 1:
                turn_round(enemy, world);
                break;
            default:
                go_towards_player(enemy, world);
                break;
            }
        }
        break;
    }
}

// 92AD: how long before a walker turns round.
void set_walk_timer(Object &enemy, const Surroundings &world) {
    enemy.timer = 0;
    int frames = world.clock.random >> 1;
    if (frames < kTurnShort) {
        frames = ((frames + world.clock.random) & 0xFF) | kTurnShort;
    }
    enemy.aux = frames;
}

// 92D2: a charge, which makes it fast, and its end.
void charge(Object &enemy, const Surroundings &world) {
    const int player = player_column(world);
    const int here = byte_column(enemy);
    if (enemy.timer != 0) {
        if (enemy.animation.delay != 0) {
            --enemy.animation.delay;
        }
        bool over = true;
        if (!outside(enemy)) {
            if (enemy.direction != 0) {
                const int first = (player - kChargeStop) & 0xFF;
                over = first - here - (player >= kChargeStop ? 0 : 1) >= 0;
            } else {
                over = !(((player + kChargeStop) & 0xFF) - here >= 0);
            }
        }
        if (over) {
            enemy.aux = kCooldownFrames;
            enemy.timer = 0;
            enemy.speed_x >>= kChargeFactor;
        }
        return;
    }
    if (outside(enemy) || (world.slot & 7) != static_cast<std::size_t>(world.clock.frame & 7)) {
        return;
    }
    if (std::abs(world.player_y - enemy.y) >= kChargeRows) {
        return;
    }
    const int left_of = (here - player - 1) & 0xFF;
    const bool player_is_left = here > player;
    const int distance = player_is_left ? left_of : (-left_of) & 0xFF;
    if (distance >= kChargeColumns || enemy.direction != (player_is_left ? 1 : 0)) {
        return;
    }
    enemy.speed_x = wrap16(enemy.speed_x << kChargeFactor);
    enemy.aux = kChargeFrames;
    enemy.timer = kChargeFrames;
}

// 9264: walks to and fro, and charges.
void walk(Object &enemy, const Surroundings &world) {
    const int before = enemy.x;
    move_x(enemy);
    charge(enemy, world);
    bool turn = false;
    if ((world.clock.frame & 1) == 0) {
        if (count_down(enemy.aux)) {
            turn = true;
        } else if (((world.slot ^ static_cast<std::size_t>(world.clock.frame)) & 1) == 0) {
            return;
        }
    }
    if (!turn) {
        const Probe probe = look_ahead(enemy, world);
        if (!probe.no_ground_ahead && !probe.wall) {
            return;
        }
        if (probe.no_ground_ahead) {
            const assets::EnemyKind &kind = kind_of(enemy, world);
            const bool left_open = lets_through(cell_at(enemy, world, -kind.reach.x, kind.reach.y));
            const bool right_open = lets_through(cell_at(enemy, world, kind.reach.x, kind.reach.y));
            if (!left_open) {
                enemy.x = before;
                go(enemy, world, false);
            } else if (right_open) {
                enemy.state = 4; // No ground anywhere around: it falls.
                enemy.speed_x = 0;
                return;
            } else {
                enemy.x = before;
                go(enemy, world, true);
            }
            set_walk_timer(enemy, world);
            return;
        }
    }
    enemy.x = before;
    turn_round(enemy, world);
    set_walk_timer(enemy, world);
}

// Type 4: walks about, charges at the player and falls off edges.
void walker(Object &enemy, const Surroundings &world) {
    switch (enemy.state) {
    case 2:
        animate(enemy, world, 0);
        go_towards_player(enemy, world);
        next_state(enemy);
        break;
    case 3:
        walk(enemy, world);
        break;
    case 4:
        enemy.speed_y = 0;
        enemy.timer = 0;
        enemy.gravity = kWalkerFallGravity;
        enemy.fall_limit = kWalkerFallLimit;
        next_state(enemy);
        break;
    case 5:
        fall(enemy, world);
        break;
    default:
        if (count_down(enemy.timer)) {
            enemy.state = 2;
        }
        break;
    }
}

// 941A: a speed that goes up and down.
void hover(Object &enemy) {
    if (enemy.aux == 0) {
        enemy.speed_y = wrap16(enemy.speed_y + enemy.gravity);
        if (enemy.speed_y >= 0 && (enemy.speed_y >> 8) >= enemy.fall_limit) {
            enemy.aux ^= 0xFF;
        }
    } else {
        enemy.speed_y = wrap16(enemy.speed_y - enemy.gravity);
        if (enemy.speed_y < 0 && (wrap16(-enemy.speed_y) >> 8) >= enemy.fall_limit) {
            enemy.aux ^= 0xFF;
        }
    }
    move_x(enemy);
    move_y(enemy);
}

// 94A0: a type 5 enemy hovers, and sets off when the player is under it.
void bat_hover(Object &enemy, const Surroundings &world) {
    const int turned_at = enemy.aux;
    hover(enemy);
    if (enemy.aux == turned_at) {
        return;
    }
    const int distance = std::abs(player_column(world) - byte_column(enemy));
    if (distance >= kDiveNear && distance < kDiveFar) {
        enemy.aux = kDiveWait;
        next_state(enemy);
    } else if (outside(enemy)) {
        go_to_far_side(enemy, world);
    } else if (byte_column(enemy) < kLeftThird) {
        go(enemy, world, true);
    } else if (byte_column(enemy) >= kRightThird) {
        go(enemy, world, false);
    }
}

// 94DB: after a wait, a dive at the player, by how far down it is.
void bat_aim(Object &enemy, const Surroundings &world) {
    if (!count_down(enemy.aux)) {
        return;
    }
    next_state(enemy);
    go_towards_player(enemy, world);
    enemy.fall_limit = kDiveLimit;
    enemy.gravity = kHoverGravity;
    const int below = (enemy.y - world.player_y) & 0xFF;
    const bool above = enemy.y < world.player_y;
    const int distance = above ? (world.player_y - enemy.y) & 0xFF : below;
    enemy.speed_y = world.pack.dive_speeds[static_cast<std::size_t>(distance >> kDiveStep)];
    enemy.aux = above ? 1 : 0;
    if (above) {
        enemy.speed_y = wrap16(-enemy.speed_y);
    }
}

// Type 5: hovers, then dives.
void bat(Object &enemy, const Surroundings &world) {
    switch (enemy.state) {
    case 2:
        animate(enemy, world, 0);
        go_towards_player(enemy, world);
        enemy.gravity = kHoverGravity;
        enemy.aux = 0;
        enemy.speed_y = 0;
        enemy.fall_limit = kHoverLimit;
        enemy.timer = 0;
        next_state(enemy);
        break;
    case 3:
        bat_hover(enemy, world);
        break;
    case 4:
        bat_aim(enemy, world);
        break;
    default:
        hover(enemy);
        if (enemy.y >= kDiveBottom || enemy.y < kDiveTop) {
            enemy.type = ObjectType::Removed;
        }
        break;
    }
}

} // namespace

bool has_behaviour(ObjectType type) {
    const int number = static_cast<int>(type);
    return number == 1 || number == 4 || number == 5;
}

void step_enemy(Object &enemy, const Surroundings &world) {
    if (enemy.state < 2) {
        appear(enemy, world);
        return;
    }
    switch (static_cast<int>(enemy.type)) {
    case 1:
        jumper(enemy, world);
        break;
    case 4:
        walker(enemy, world);
        break;
    case 5:
        bat(enemy, world);
        break;
    default:
        break;
    }
}

} // namespace gd::game
