#include "game/enemies.hpp"

#include "core/screen.hpp"
#include "game/collision.hpp"

#include <cstdint>
#include <algorithm>
#include <cstdlib>
#include <optional>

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
constexpr int kFloorStep = 3; // How far ahead of itself an enemy looks for ground.
constexpr int kCharger = 4;
constexpr int kBounceType = 0x0C;    // The only type that bounces off a ceiling.
constexpr int kHopperGravity = 0x28; // Type 12 hops: up this fast,
constexpr int kHopperJump = -0x300;
constexpr int kHopperLimit = 1;
constexpr int kHopperAirBase = 0x1C; // in the air this long, plus its slot,
constexpr int kHopperDrag = 2;       // slowing down sideways by this much a frame,
constexpr int kHopperLow = 0x50;     // hops again if lower than this row,
constexpr int kHopperFar = 0x38;     // or if the player is not further below than this.
constexpr int kHopperPick = 0x1F;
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

constexpr int kShotType = 0x30; // Type 6 shoots,
constexpr int kShotFrames = 0x60;
constexpr int kShotRows = 0x20; // at a player this near in rows
constexpr int kShotNear = 0x20; // and between these columns away,
constexpr int kShotFar = 0x40;
constexpr int kShotFirst = 8;    // after this many frames of it,
constexpr int kShotAim = 0x30;   // aims for this long,
constexpr int kShotFire = 0x10;  // fires when this is left,
constexpr int kShotPause = 0x40; // and waits at least this long.
constexpr int kPatrolMax = 0x18;
constexpr int kChaseStart = 0x10; // Type 19 goes for a player this near in rows,
constexpr int kChaseStop = 0x40;  // until he is this far.
constexpr int kChaseWait = 8;
constexpr int kGhostTimes = 3;      // Type 7 comes this many times,
constexpr int kGhostRing = 0x60;    // closing in from this far,
constexpr int kGhostStay = 0x80;    // then staying this long.
constexpr int kGhostFlicker = 0x40; // For the first half of that it flickers.
constexpr int kGhostStartColumn = 0x20;
constexpr int kGhostStartRow = 0x80;
constexpr int kGhostTop = 0x30; // It does not show above or below these rows.
constexpr int kGhostBottom = 0xD8;
constexpr int kSwooperLowerHalf = 0xB0; // Type 8 comes at the height of the player: low
constexpr int kSwooperLow = 0xA0;
constexpr int kSwooperHigh = 0x50; // or high.
constexpr int kSwooperGravity = 0x38;
constexpr int kHoverLimitSwooper = 3;
constexpr int kSwooperRush = 0x56;
constexpr int kBruteWaitMin = 0x30; // Type 35 waits, below this long, a little more:
constexpr int kBruteWaitAdd = 0x20;
constexpr int kBruteRush = 0x28;     // rushes this long,
constexpr int kBruteFar = 0x40;      // goes for a player further than this
constexpr int kBruteNear = 0x28;     // and keeps away from one nearer than this.
constexpr int kBruteEdgeFar = 0x38;  // At an edge it looks at a player further than this,
constexpr int kBruteEdgeNear = 0x30; // and turns from one nearer than this.
constexpr int kBruteJump = 0x300;    // A jump at a wall.
constexpr int kBruteSame = 5;        // Back where it jumped, within this.
constexpr int kBruteBack = 0x30;
constexpr int kBruteCooldown = 0x40;
constexpr int kThrowSpeed = 0x500; // Types 20 to 22 are thrown up this fast,
constexpr int kScatterSpeed = 0x1C0;
constexpr int kGravityBase = 0x24;
constexpr int kDebrisMinWait = 4;
constexpr int kDripGravity = 0x40;
constexpr int kDripLanded = 0x3D; // and the animation of what lies on the ground.
constexpr std::size_t kFirstFallerSlot = 9;
constexpr int kBombType = 0x2B; // Type 16 lobs these,
constexpr int kBombGravity = 0x20;
constexpr int kBombLimit = 3;
constexpr int kBombThrow = 0x300;
constexpr int kDriftNear = 4; // and keeps to a place that drifts, by steps,
constexpr int kDriftStep = 3; // away from a player this near.
constexpr int kSlowStep = 3;  // Type 17 slows down by this much a frame,
constexpr int kSluggardWait = 0x10;
constexpr int kTrapGravity = 0x28; // Type 23 drops at 2 rows a frame
constexpr int kTrapLimit = 4;
constexpr int kTrapSpeed = 0x200;
constexpr int kTrapNear = 0x20;    // when the player is this near.
constexpr int kHomeWait = 0x20;    // Types 15 and 30 stand this long,
constexpr int kHomeWaitMin = 0x10; // at least this long after the first time,
constexpr int kHomeRange = 6;      // and walk back to within this many steps of home.
// Types 37 to 39 walk, jump gaps and walls, and attack; knocked down, they get up again.
constexpr int kClimberType = 0x25; // Uses ladders and throws what bounces,
constexpr int kBomberType = 0x26;  // throws what splits in three,
constexpr int kGunmanType = 0x27;  // shoots.
constexpr int kBouncerType = 0x28;
constexpr int kSplitterType = 0x29;
constexpr int kBulletType = 0x2C;
constexpr int kClimberFar = 0x38; // Rows to the player from which it goes for a ladder.
constexpr int kClimberLongWalk = 0x80;
constexpr int kWantsUp = 0x08; // What it looks for,
constexpr int kWantsDown = 0x10;
constexpr int kLadderBeyond = 8; // this far below or above its reach.
constexpr int kLadderAside = 3;
constexpr int kClimbSpeed = 0x80;
constexpr int kClimbPause = 0x18;
constexpr int kClimbSink = 8; // It begins a way down this much lower,
constexpr int kClimbOver = 4; // and ends a way up this much higher.
constexpr int kBouncerGravity = 0x20;
constexpr int kBouncerLimit = 3;
constexpr int kBouncerThrow = -0x300;
constexpr int kBouncerBurst = 0x20; // Frames of the explosion.
constexpr int kSplitterNear = 0x20;
constexpr int kSplitterShortest = 2;
constexpr int kSplitterSpread = 0xE0;
constexpr int kBulletFrames = 0x80;
constexpr int kBulletAbove = 5; // How high above itself it shoots.
constexpr int kGunmanWait = 0x40;
constexpr int kGunmanGravity = 0x14;
constexpr int kGunmanJump = -0x300;
constexpr int kGunmanFallLimit = 4;
constexpr int kGunmanSameColumn = 5; // Back where it jumped from, within this.
constexpr int kGunmanLanded = 0x80;
constexpr int kGunmanAim = 0x30;
constexpr int kGunmanFire = 0x18; // It fires when this much of the aim is left.
constexpr int kGunmanFirstShotWait = 0x40;
constexpr int kGunmanBounce = -0x200; // Knocked down, it hops
constexpr int kGunmanHeavy = 0x28;
constexpr int kGunmanDown = 0xA0; // and lies this long, in pairs of frames.
constexpr int kGunmanLowestTop = 0x10;
constexpr int kGunmanTop = 0x18;
constexpr int kSwooperType = 0x0D; // Comes in over the screen, turns in an arc and goes back.
constexpr int kSwoopMiddle = 0x80; // and in the middle if it would not fit.
constexpr int kSwoopLeft = 0x40;   // It starts to arc when it is this far in,
constexpr int kSwoopRight = 0xC0;
constexpr int kSwoopSpeed = 0x200;
constexpr int kSwoopRise = 0x100;
constexpr int kSwoopGravity = 0x10;
constexpr int kSwoopLimit = 0x70;
constexpr int kFloaterType = 0x03; // Types 3 and 14 hang in the air and bob up and down.
constexpr int kBobberType = 0x0E;
constexpr int kFloaterGravity = 0x1C;
constexpr int kBobberGravity = 0x0E;
constexpr int kBobLimit = 2;
constexpr int kStillHopperType = 0x1B; // Hops like type 12, but not towards the player.
constexpr int kLeaperType = 0x19;      // Walks, leaps, and makes more of itself where it began.
constexpr int kLeaperShift = 6;
constexpr int kLeaperSpeed = -0x400;
constexpr int kLeaperGravity = 0x28;
constexpr int kLeaperLimit = 4;
constexpr int kStalkerType = 0x12; // Keeps its distance from the player, and jumps walls;
constexpr int kKeeperType = 0x1C;  // so does this one.
constexpr int kStalkerNear = 0x28; // It backs away from a player this near,
constexpr int kStalkerFar = 0x40;  // and goes for one this far.
constexpr int kStalkerEdgeNear = 0x30;
constexpr int kStalkerEdgeFar = 0x38;
constexpr int kStalkerJump = -0x300;
constexpr int kStalkerJumpGravity = 0x28;
constexpr int kStalkerJumpLimit = 3;
constexpr int kStalkerRest = 0x30;
constexpr int kStalkerMarkWait = 0x40;
constexpr int kStalkerMinWait = 0x30;
constexpr int kStalkerRush = 0x28; // Frames of a dash at double speed.
constexpr int kRiderType = 0x24;   // A stalker that holds out a lance (type 42) while it dashes.
constexpr int kLanceType = 0x2A;
constexpr int kLanceTime = 0x20; // The lance comes out when this much of the dash is left.
constexpr int kLanceReach = 12;
constexpr std::size_t kLanceFirstSlot = 8;
constexpr int kLurkerType = 0x18; // Lies unseen; only an explosion moves it.
constexpr std::array<int, 4> kLurkerColumns{0x20, 0x58, 0x90, 0xC8}; // 0:ACC8.
constexpr int kThiefType = 0x1A;
constexpr int kThiefFrames = 0xC0; // Type 26 follows the player this long, in fours,
constexpr int kThiefPull = 0x10;   // gaining this much speed a frame
constexpr int kThiefTop = 0x100;   // up to this,
constexpr int kThiefFlees = 0x40;
constexpr int kThiefGravity = 0x28; // and leaves.
constexpr int kLickerType = 0x20;
constexpr int kTongueType = 0x2D;
constexpr int kTongueFrames = 0x60; // Type 32 keeps its tongue out below this
constexpr int kTongueShows = 0x40;
constexpr int kTongueRise = 6;
constexpr int kTongueReach = 0x1C;
constexpr int kPickupType = 0x37;
constexpr int kPickupFrames = 0x60; // In fours of frames: how long a pick-up lies.
constexpr int kPickupGravity = 0x28;
constexpr int kPickupLimit = 3;
constexpr int kRareAnimation = 0x47;
constexpr int kAmmo1Animation = 0x19;
constexpr int kAmmo2Animation = 0x35;
constexpr int kHeartAnimation = 0x32;
constexpr int kKeyAnimation = 0x37;
constexpr int kRarePeriod = 30;
constexpr int kHeartPeriod = 6;

// What a cell is, in the original's numbers.
enum Cell : int { kEmpty, kLadder, kSolid, kAlternate };

[[nodiscard]] const assets::EnemyKind &kind_of(const Object &enemy, const Surroundings &world) {
    return world.pack.enemies[static_cast<std::size_t>(enemy.type)];
}

[[nodiscard]] int column_of(const Object &enemy) {
    return enemy.x >> 8;
}

// The column as the original keeps it, in a byte, where it says on which side of the screen
// something off it is. The original drops what goes 64 pixels beyond; in a wide view things are
// further out than that, and are taken as at that distance.
[[nodiscard]] int byte_column(const Object &enemy) {
    constexpr int kFarthest = 64;
    return std::clamp(column_of(enemy), -kFarthest, kScreenWidth + kFarthest - 1) & 0xFF;
}

[[nodiscard]] int player_column(const Surroundings &world) {
    return world.player_x & 0xFF;
}

// The original keeps one byte of flags for being off the screen, or at its edge. In a wide view
// the screen is all that is in sight.
[[nodiscard]] bool outside(const Object &enemy, View view) {
    return column_of(enemy) < -view.before || column_of(enemy) >= kScreenWidth + view.after ||
           enemy.hidden;
}
[[nodiscard]] bool outside(const Object &enemy, const Surroundings &world) {
    return outside(enemy, world.view);
}

// The column to reckon with: the original's byte, or in a wide view the column itself, which may
// be left of the screen or beyond its 256.
[[nodiscard]] int seen_column(const Object &enemy, View view) {
    return view.wide() ? column_of(enemy) : byte_column(enemy);
}
[[nodiscard]] int seen_column(const Object &enemy, const Surroundings &world) {
    return seen_column(enemy, world.view);
}

// Which half of the screen it is in; off it, as the original's byte says.
[[nodiscard]] bool right_half(const Object &enemy, const Surroundings &world) {
    return outside(enemy, world) ? byte_column(enemy) >= 0x80 : seen_column(enemy, world) >= 0x80;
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
       outside(enemy, world) ? byte_column(enemy) >= 0x80 : player_column(world) >= seen_column(enemy, world));
}

// 98DA.
void go_to_far_side(Object &enemy, const Surroundings &world) {
    go(enemy, world, right_half(enemy, world));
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
    const bool was_off = column_of(enemy) < 0 || column_of(enemy) >= kScreenWidth;
    enemy.x += enemy.speed_x;
    // 98E8: coming back from off the screen clears the flag at once, without waiting for the
    // end of the frame.
    if (was_off && column_of(enemy) >= 0 && column_of(enemy) < kScreenWidth) {
        enemy.hidden = false;
    }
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
    enemy.y_fraction = 0; // Only here: elsewhere the fraction stays.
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
        if (outside(enemy, world)) {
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
void set_walk_timer(Object &enemy, const Surroundings &world, bool charger) {
    if (charger) {
        enemy.timer = 0;
    }
    int frames = world.clock.random >> 1;
    if (frames < kTurnShort) {
        frames = ((frames + world.clock.random) & 0xFF) | kTurnShort;
    }
    enemy.aux = frames;
}

// 92D2: a charge, which makes it fast, and its end.
void charge(Object &enemy, const Surroundings &world) {
    const int player = player_column(world);
    const int here = seen_column(enemy, world);
    if (enemy.timer != 0) {
        if (enemy.animation.delay != 0) {
            --enemy.animation.delay;
        }
        bool over = true;
        if (!outside(enemy, world)) {
            if (world.view.wide()) {
                over = enemy.direction != 0 ? here <= player - kChargeStop
                                            : here > player + kChargeStop;
            } else if (enemy.direction != 0) {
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
    if (outside(enemy, world) || (world.slot & 7) != static_cast<std::size_t>(world.clock.frame & 7)) {
        return;
    }
    if (std::abs(world.player_y - enemy.y) >= kChargeRows) {
        return;
    }
    const int left_of = world.view.wide() ? here - player - 1 : (here - player - 1) & 0xFF;
    const bool player_is_left = here > player;
    const int distance = player_is_left        ? left_of
                         : world.view.wide() ? -left_of
                                             : (-left_of) & 0xFF;
    if (distance >= kChargeColumns || enemy.direction != (player_is_left ? 1 : 0)) {
        return;
    }
    enemy.speed_x = wrap16(enemy.speed_x << kChargeFactor);
    enemy.aux = kChargeFrames;
    enemy.timer = kChargeFrames;
}

// 916B and 927F: looks for a wall or an edge and turns, runs or falls. `before` is where it stood
// before it moved.
void look_and_turn(Object &enemy, const Surroundings &world, int before, bool turn, bool charger) {
    if (!turn) {
        const Probe probe = look_ahead(enemy, world);
        if (!probe.no_ground_ahead && !probe.wall) {
            return;
        }
        if (probe.no_ground_ahead || !charger) {
            const assets::EnemyKind &kind = kind_of(enemy, world);
            const bool left_open = lets_through(cell_at(enemy, world, -kind.reach.x, kind.reach.y));
            const bool right_open = lets_through(cell_at(enemy, world, kind.reach.x, kind.reach.y));
            if (left_open && right_open) {
                enemy.state = 4; // No ground anywhere around: it falls.
                enemy.speed_x = 0;
                return;
            }
            // A charger runs from an edge; the other turns round at a wall or an edge.
            if (charger) {
                enemy.x = before;
                go(enemy, world, left_open);
                set_walk_timer(enemy, world, charger);
                return;
            }
        }
    }
    enemy.x = before;
    turn_round(enemy, world);
    set_walk_timer(enemy, world, charger);
}

// 9264 and 915A: walks to and fro; a charger also charges at the player.
void walk(Object &enemy, const Surroundings &world, bool charger) {
    const int before = enemy.x;
    move_x(enemy);
    if (charger) {
        charge(enemy, world);
    }
    bool turn = false;
    if ((world.clock.frame & 1) == 0) {
        if (count_down(enemy.aux)) {
            turn = true;
        } else if (charger &&
                   ((world.slot ^ static_cast<std::size_t>(world.clock.frame)) & 1) == 0) {
            return; // A charger looks around on alternate frames.
        }
    }
    look_and_turn(enemy, world, before, turn, charger);
}

// 9193: a fall begins.
void begin_fall(Object &enemy) {
    enemy.speed_y = 0;
    enemy.timer = 0;
    enemy.gravity = kWalkerFallGravity;
    enemy.fall_limit = kWalkerFallLimit;
    next_state(enemy);
}

// 923C: after a landing, it stands for a while.
void wait_to_stand(Object &enemy) {
    if (count_down(enemy.timer)) {
        enemy.state = 2;
    }
}

// Types 4, 33 and 34: walk about and fall off edges; type 4 also charges at the player.
void walker(Object &enemy, const Surroundings &world) {
    switch (enemy.state) {
    case 2:
        animate(enemy, world, 0);
        if (static_cast<int>(enemy.type) != kCharger) {
            enemy.aux = world.clock.frame & 0x7F;
        }
        go_towards_player(enemy, world);
        next_state(enemy);
        break;
    case 3:
        walk(enemy, world, static_cast<int>(enemy.type) == kCharger);
        break;
    case 4:
        begin_fall(enemy);
        break;
    case 5:
        fall(enemy, world);
        break;
    default:
        wait_to_stand(enemy);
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
    const int distance = std::abs(player_column(world) - seen_column(enemy, world));
    if (distance >= kDiveNear && distance < kDiveFar) {
        enemy.aux = kDiveWait;
        next_state(enemy);
    } else if (outside(enemy, world)) {
        go_to_far_side(enemy, world);
    } else if (seen_column(enemy, world) < kLeftThird) {
        go(enemy, world, true);
    } else if (seen_column(enemy, world) >= kRightThird) {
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

// How far from the player, in rows, without looking at what is above or below.
[[nodiscard]] int rows_from_player(const Object &enemy, const Surroundings &world) {
    return std::abs(world.player_y - enemy.y);
}

[[nodiscard]] int columns_from_player(const Object &enemy, const Surroundings &world) {
    return std::abs(player_column(world) - seen_column(enemy, world));
}

// 0:866F and 0:963F: a shot, which flies in the way the enemy looks.
[[nodiscard]] Object make_shot(const Object &enemy, const Surroundings &world) {
    const assets::EnemyKind &kind = world.pack.enemies[kShotType];
    Object shot;
    shot.type = static_cast<ObjectType>(kShotType);
    shot.state = 2; // Nothing of the states of the others.
    shot.flags = kind.flags;
    shot.hit_points = kind.hit_points;
    shot.aux = kShotFrames;
    shot.x = enemy.x;
    shot.y = enemy.y;
    shot.direction = enemy.direction;
    start_animation(shot.animation, static_cast<AnimationId>(kind.animations.front()));
    go(shot, world, enemy.direction == 0);
    return shot;
}

// 9626: a shot flies and goes out.
void shot_flight(Object &shot, const Surroundings &world) {
    if (outside(shot, world)) {
        shot.type = ObjectType::Removed;
        return;
    }
    move_x(shot);
    if ((world.clock.frame & 1) != 0 && count_down(shot.aux)) {
        shot.type = ObjectType::Removed;
    }
}

// 9581: walks about and, when the player is near, a shooter draws near.
void patrol(Object &enemy, const Surroundings &world) {
    const int before = enemy.x;
    move_x(enemy);
    if (enemy.aux >= kPatrolMax + 4) {
        enemy.aux = kPatrolMax;
    }
    bool turn_now = false;
    if ((world.clock.frame & 1) == 0 && count_down(enemy.aux)) {
        go_towards_player(enemy, world);
        set_walk_timer(enemy, world, false);
        turn_now = true;
    }
    if (!turn_now) {
        look_and_turn(enemy, world, before, false, false);
    }
    // Type 6 only: lines up a shot.
    if (enemy.state != 3 || outside(enemy, world) || rows_from_player(enemy, world) >= kShotRows) {
        return;
    }
    const int columns = columns_from_player(enemy, world);
    if (columns >= kShotFar || columns < kShotNear || !count_down(enemy.shot)) {
        return;
    }
    animate(enemy, world, 1);
    enemy.shot = kShotAim;
    enemy.state = 7;
}

// 95E6: a shooter aims and fires, then goes back to walking.
std::optional<Made> shoot(Object &enemy, const Surroundings &world) {
    go_towards_player(enemy, world);
    if (count_down(enemy.shot)) {
        const int random = world.clock.random;
        enemy.shot = random < kShotPause ? random + kShotAim : random;
        enemy.state = 3;
        animate(enemy, world, 0);
        return std::nullopt;
    }
    if (enemy.shot == kShotFire && !outside(enemy, world)) {
        return Made{make_shot(enemy, world), kAnySlot};
    }
    return std::nullopt;
}

// Type 6: a walker that shoots.
std::optional<Made> shooter(Object &enemy, const Surroundings &world) {
    switch (enemy.state) {
    case 2:
        enemy.shot = kShotFirst;
        animate(enemy, world, 0);
        enemy.aux = world.clock.frame & 0x7F;
        go_towards_player(enemy, world);
        next_state(enemy);
        break;
    case 3:
        patrol(enemy, world);
        break;
    case 7:
        return shoot(enemy, world);
    case 4:
        begin_fall(enemy);
        break;
    case 5:
        fall(enemy, world);
        break;
    default:
        wait_to_stand(enemy);
        break;
    }
    return std::nullopt;
}

// 8680: what its kind gives it.
void start_chaser_flags(Object &enemy, const Surroundings &world) {
    const assets::EnemyKind &kind = kind_of(enemy, world);
    enemy.flags = kind.flags;
    enemy.hit_points = kind.hit_points;
}

// A9AA: type 19 begins without a puff.
void start_chaser(Object &enemy, const Surroundings &world) {
    start_chaser_flags(enemy, world);
    animate(enemy, world, 0);
    enemy.aux = world.clock.random & 0x7F;
    go_towards_player(enemy, world);
    next_state(enemy);
}

// Type 19: a walker that, near the player's height, goes for him.
void chaser(Object &enemy, const Surroundings &world) {
    switch (enemy.state) {
    case 0:
    case 2:
        start_chaser(enemy, world);
        break;
    case 1:
        next_state(enemy);
        break;
    case 3:
        walk(enemy, world, false);
        if (enemy.state != 3 || rows_from_player(enemy, world) < kChaseStart) {
            enemy.aux = kChaseWait;
            next_state(enemy);
        }
        break;
    case 4:
        if (rows_from_player(enemy, world) >= kChaseStop) {
            enemy.state = 3;
        } else {
            patrol(enemy, world);
        }
        break;
    case 5:
        begin_fall(enemy);
        break;
    case 6:
        fall(enemy, world);
        break;
    default:
        wait_to_stand(enemy);
        break;
    }
}

// 0:A55E: where an enemy is in the area, in steps of eight pixels, in a byte.
[[nodiscard]] int area_column(const Object &enemy, const Surroundings &world) {
    int camera = (world.camera >> 3) & 0xFF;
    if (world.view.wide()) {
        return std::clamp(camera + (column_of(enemy) >> 3), 0, 0xFF);
    }
    if (outside(enemy, world)) {
        // On the other page, a screen away.
        camera =
            byte_column(enemy) < 0x80 ? std::min(camera + 0x20, 0xFF) : std::max(camera - 0x20, 0);
    }
    return std::min(camera + (seen_column(enemy, world) >> 3), 0xFF);
}

// A594: it looks where it goes,
void face_movement(Object &enemy) {
    enemy.direction = enemy.speed_x < 0 ? 1 : 0;
}

// A5A3: or at the player.
void face_player(Object &enemy, const Surroundings &world) {
    if (outside(enemy, world)) {
        enemy.direction = byte_column(enemy) < 0x80 ? 1 : 0;
    } else {
        enemy.direction = player_column(world) < seen_column(enemy, world) ? 1 : 0;
    }
}

// A3F3: after a wait, it picks a way: back towards its home, or as it feels.
void homebody_choose(Object &enemy, const Surroundings &world) {
    if (outside(enemy, world)) {
        go(enemy, world, right_half(enemy, world));
    } else {
        const int offset = area_column(enemy, world) - enemy.phase;
        const bool left_of_home = offset < 0;
        if (std::abs(offset) >= kHomeRange) {
            go(enemy, world, left_of_home);
        } else if (seen_column(enemy, world) < player_column(world)) {
            go(enemy, world, true);
        } else {
            switch (world.clock.random & 3) {
            case 0:
                enemy.speed_x = 0;
                break;
            case 1:
                go(enemy, world, false);
                break;
            case 2:
                go(enemy, world, true);
                break;
            default:
                go(enemy, world, !left_of_home);
                break;
            }
        }
    }
    face_player(enemy, world);
    int wait = world.clock.random & 0x3F;
    if (wait < kHomeWaitMin) {
        wait += kHomeWaitMin;
    }
    enemy.shot = wait;
}

// A3B1: walks, and turns at walls and edges.
void homebody_walk(Object &enemy, const Surroundings &world) {
    if (count_down(enemy.shot)) {
        homebody_choose(enemy, world);
        return;
    }
    const int before = enemy.x;
    move_x(enemy);
    if (((world.slot ^ static_cast<std::size_t>(world.clock.frame)) & 1) == 0) {
        return;
    }
    face_movement(enemy);
    const Probe probe = look_ahead(enemy, world);
    face_player(enemy, world);
    if (!probe.no_ground_ahead && !probe.wall) {
        return;
    }
    face_movement(enemy);
    const assets::EnemyKind &kind = kind_of(enemy, world);
    const bool left_open = lets_through(cell_at(enemy, world, -kind.reach.x, kind.reach.y));
    const bool right_open = lets_through(cell_at(enemy, world, kind.reach.x, kind.reach.y));
    face_player(enemy, world);
    if (left_open && right_open) {
        enemy.speed_x = 0; // No ground anywhere around: it falls.
        enemy.speed_y = 0;
        next_state(enemy);
        return;
    }
    enemy.x = before;
    face_movement(enemy);
    turn_round(enemy, world);
    face_player(enemy, world);
    enemy.shot = kHomeWait;
}

// A3A1-A46E: types 15 and 30 keep to where they were first (`phase`), as the area scrolls.
void homebody(Object &enemy, const Surroundings &world) {
    switch (enemy.state) {
    case 0:
        enemy.phase = area_column(enemy, world);
        start_chaser_flags(enemy, world);
        animate(enemy, world, 0);
        go_towards_player(enemy, world);
        enemy.speed_x = 0;
        enemy.speed_y = 0;
        enemy.state = 3;
        break;
    case 3:
        begin_fall(enemy);
        break;
    case 4:
        fall(enemy, world);
        break;
    case 5:
        enemy.shot = kHomeWait;
        enemy.state = 2;
        break;
    default:
        homebody_walk(enemy, world);
        break;
    }
}

// Moves an enemy to a column of its page, or to the page beyond, where it cannot be seen.
void set_column(Object &enemy, int column, bool beyond) {
    // Beyond the page, a byte from the right half is left of the screen, the others right of it.
    const int whole = !beyond          ? column
                      : column >= 0x80 ? column - kScreenWidth
                                       : column + kScreenWidth;
    enemy.x = whole * 256 + (enemy.x & 0xFF);
}

// 9697: a ghost goes where it waits, out of sight.
void ghost_hide(Object &enemy, View view) {
    if (view.wide()) {
        // A page away could still be in sight: just past the side it would be on.
        constexpr int kPast = 0x10;
        const int column = kGhostStartColumn >= 0x80 ? -view.before - kPast
                                                     : kScreenWidth + view.after + kPast;
        enemy.x = column * 256 + (enemy.x & 0xFF);
        enemy.hidden = true;
    } else {
        set_column(enemy, kGhostStartColumn, true);
    }
    enemy.y = kGhostStartRow;
}

// 9716: it faces the player's side.
void ghost_face(Object &enemy, const Surroundings &world) {
    enemy.direction = seen_column(enemy, world) > player_column(world) ? 0 : 1;
}

// 9738: it shows at the place it picked.
void ghost_show(Object &enemy, const Surroundings &world) {
    ghost_face(enemy, world);
    set_column(enemy, enemy.timer, false);
    enemy.y = enemy.shot;
}

// 96CA: it shows around the place, closer and closer.
void ghost_close_in(Object &enemy, const Surroundings &world) {
    if (!world.view.wide()) {
        set_column(enemy, byte_column(enemy), false);
    } else if (outside(enemy, world)) {
        set_column(enemy, kGhostStartColumn, false);
    }
    if (count_down(enemy.fall_limit)) {
        start_chaser_flags(enemy, world);
        enemy.fall_limit = kGhostStay;
        next_state(enemy);
        return;
    }
    const int ring = enemy.fall_limit;
    const int across = (world.clock.frame & 1) != 0 ? ring + enemy.timer : enemy.timer - ring - 1;
    if (across < 0 || across > 0xFF) {
        ghost_hide(enemy, world.view);
        return;
    }
    set_column(enemy, across, false);
    const int down = (world.clock.frame & 2) != 0 ? ring + enemy.shot : enemy.shot - ring;
    if (down < 0 || down > 0xFF || down >= kGhostBottom || down < kGhostTop) {
        ghost_hide(enemy, world.view);
        return;
    }
    enemy.y = down;
    enemy.direction = across > player_column(world) ? 0 : 1;
}

// Type 7: a ghost that comes to where the player was, a few times.
void ghost(Object &enemy, const Surroundings &world) {
    switch (enemy.state) {
    case 0:
        next_state(enemy);
        start_chaser_flags(enemy, world);
        animate(enemy, world, 0);
        enemy.flags = 0;
        enemy.phase = kGhostTimes;
        ghost_hide(enemy, world.view);
        break;
    case 1:
        enemy.flags = 0;
        if (--enemy.phase < 0) {
            enemy.type = ObjectType::Removed;
            break;
        }
        enemy.timer = player_column(world);
        enemy.shot = world.player_y;
        enemy.fall_limit = kGhostRing;
        next_state(enemy);
        break;
    case 2:
        ghost_close_in(enemy, world);
        break;
    case 3:
        if (count_down(enemy.fall_limit)) {
            enemy.fall_limit = kGhostStay;
            next_state(enemy);
        } else {
            ghost_show(enemy, world);
        }
        break;
    default:
        if (count_down(enemy.fall_limit)) {
            enemy.state = 1;
        } else if (enemy.fall_limit >= kGhostFlicker && (world.clock.frame & 1) == 0) {
            ghost_show(enemy, world);
        } else {
            ghost_hide(enemy, world.view);
        }
        break;
    }
}

// Type 8: flies in from the other side of the area and hovers; near the player it speeds up.
void swooper(Object &enemy, const Surroundings &world) {
    switch (enemy.state) {
    case 0: {
        start_chaser_flags(enemy, world);
        animate(enemy, world, 0);
        if (world.view.wide()) {
            // To the other side of what is in sight, as far from it.
            const int across =
                kScreenWidth + world.view.after - world.view.before - column_of(enemy);
            enemy.x = across * 256 + (enemy.x & 0xFF);
        } else {
            const int column = byte_column(enemy);
            const int mirrored = column == 0 ? 0xFF : column == 0xFF ? 0 : (0x100 - column) & 0xFF;
            set_column(enemy, mirrored, column_of(enemy) < 0 || column_of(enemy) >= kScreenWidth);
        }
        go_towards_player(enemy, world);
        enemy.y = world.player_y >= kSwooperLowerHalf ? kSwooperLow : kSwooperHigh;
        enemy.gravity = kSwooperGravity;
        enemy.fall_limit = kHoverLimitSwooper;
        enemy.timer = 0;
        enemy.aux = 0;
        enemy.speed_y = world.clock.random;
        next_state(enemy);
        break;
    }
    case 1:
        hover(enemy);
        if (columns_from_player(enemy, world) < kSwooperRush) {
            enemy.speed_x = wrap16(enemy.speed_x << 1);
            next_state(enemy);
        }
        break;
    default:
        move_x(enemy);
        break;
    }
}

// 98E1 after A594 and A5A3: it looks where it goes, turns, and looks at the player again.
void turn_and_face(Object &enemy, const Surroundings &world) {
    face_movement(enemy);
    turn_round(enemy, world);
    face_player(enemy, world);
}

// A7BE...: after a pause it goes at the player, or from him.
void brute_choose(Object &enemy, const Surroundings &world) {
    go_towards_player(enemy, world);
    int wait = world.clock.random & 0x7F;
    if (wait < kBruteWaitMin) {
        wait += kBruteWaitAdd;
    }
    enemy.state = 2;
    enemy.timer = wait;
    enemy.mark = 0;
}

// A68C: it keeps a distance from the player.
void brute_keep_distance(Object &enemy, const Surroundings &world) {
    if (outside(enemy, world)) {
        go_towards_player(enemy, world);
        face_player(enemy, world);
        return;
    }
    if (enemy.mark != 0) {
        enemy.mark = (enemy.mark - 1) & 0xFF;
        return;
    }
    const int offset = player_column(world) - seen_column(enemy, world);
    const bool player_is_left = offset < 0;
    const int distance = std::abs(offset);
    if (distance >= kBruteFar) {
        go(enemy, world, !player_is_left);
    } else if (distance >= kBruteNear) {
        return;
    } else {
        go(enemy, world, player_is_left);
    }
    face_player(enemy, world);
}

// A65E: it walks about; at a wall it jumps, at an edge it falls or turns.
void brute_walk(Object &enemy, const Surroundings &world) {
    const int before = enemy.x;
    move_x(enemy);
    if (((world.slot ^ static_cast<std::size_t>(world.clock.frame)) & 1) == 0) {
        return;
    }
    face_movement(enemy);
    const Probe probe = look_ahead(enemy, world);
    face_player(enemy, world);
    if (probe.wall) {
        enemy.mark = ((world.camera & 0xFF) + seen_column(enemy, world)) & 0xFF;
        enemy.x = before;
        enemy.state = 4;
        enemy.gravity = kWalkerFallGravity;
        enemy.fall_limit = kWalkerFallLimit;
        enemy.timer = 0;
        enemy.speed_y = -kBruteJump;
        return;
    }
    if (probe.no_ground_ahead) {
        face_movement(enemy);
        const assets::EnemyKind &kind = kind_of(enemy, world);
        const bool left_open = lets_through(cell_at(enemy, world, -kind.reach.x, kind.reach.y));
        const bool right_open = lets_through(cell_at(enemy, world, kind.reach.x, kind.reach.y));
        face_player(enemy, world);
        if (left_open && right_open) {
            next_state(enemy);
            return;
        }
        const int distance = columns_from_player(enemy, world);
        if (distance >= kBruteEdgeFar) {
            go_towards_player(enemy, world);
        } else if (distance < kBruteEdgeNear) {
            go_towards_player(enemy, world);
            go(enemy, world, enemy.direction == 0 ? false : true);
        }
        return;
    }
    if (count_down(enemy.timer)) {
        enemy.state = 6;
        enemy.phase = 0;
        return;
    }
    brute_keep_distance(enemy, world);
}

// A7A3: it rushes for a while.
void brute_rush(Object &enemy, const Surroundings &world) {
    if (enemy.phase == 0) {
        go_towards_player(enemy, world);
        enemy.speed_x = wrap16(enemy.speed_x << 1);
        animate(enemy, world, 0);
        enemy.timer = kBruteRush;
        ++enemy.phase;
        return;
    }
    if (count_down(enemy.timer)) {
        brute_choose(enemy, world);
        return;
    }
    const int before = enemy.x;
    move_x(enemy);
    const Probe probe = look_ahead(enemy, world);
    if (probe.no_ground_ahead || probe.wall) {
        enemy.x = before;
    }
}

// A645-A7C1: type 35.
void brute(Object &enemy, const Surroundings &world) {
    switch (enemy.state) {
    case 0:
        enemy.flags = 0;
        enemy.mark = 0;
        animate(enemy, world, 0);
        next_state(enemy);
        break;
    case 1:
        start_chaser_flags(enemy, world);
        animate(enemy, world, 0);
        enemy.state = 2;
        enemy.phase = 0;
        break;
    case 2:
        brute_walk(enemy, world);
        break;
    case 3:
        begin_fall(enemy);
        break;
    case 4:
        face_movement(enemy);
        fall(enemy, world);
        face_player(enemy, world);
        break;
    case 5:
        if (std::abs((((world.camera & 0xFF) + seen_column(enemy, world)) & 0xFF) - enemy.mark) <
            kBruteSame) {
            turn_and_face(enemy, world);
            enemy.state = 2;
            enemy.timer = kBruteBack;
            enemy.mark = kBruteCooldown;
        } else {
            brute_choose(enemy, world);
        }
        break;
    default:
        brute_rush(enemy, world);
        break;
    }
}

// AC06: a random nudge to a speed.
void nudge_speed_y(Object &enemy, const Surroundings &world) {
    const int nudge = (world.clock.random & 0x80) != 0 ? 1 : 0;
    enemy.speed_y = wrap16(enemy.speed_y - nudge * 0x101);
}

// ABFC: thrown up.
void throw_up(Object &enemy, const Surroundings &world) {
    enemy.speed_y = -kThrowSpeed;
    nudge_speed_y(enemy, world);
}

// AC27: and pulled down by a gravity of its own.
void roll_gravity(Object &enemy, const Surroundings &world) {
    enemy.gravity = (world.clock.random & 0x0F) + kGravityBase;
}

// ABC5: a speed in both ways, going left in the odd slots and right in the even ones.
void scatter(Object &enemy, const Surroundings &world, std::size_t slot) {
    enemy.speed_y = kScatterSpeed;
    nudge_speed_y(enemy, world);
    enemy.direction = static_cast<int>(slot & 1);
    enemy.speed_x = enemy.direction != 0 ? wrap16(-enemy.speed_y) : enemy.speed_y;
}

// AA9F: after a wait it flies and falls.
void projectile_physics(Object &enemy) {
    if (enemy.aux != 0) {
        enemy.aux = (enemy.aux - 1) & 0xFF;
        return;
    }
    enemy.speed_y = wrap16(enemy.speed_y + enemy.gravity);
    move_x(enemy);
    move_y(enemy);
}

// AA7B: type 20 is thrown up after a wait.
void debris(Object &enemy, const Surroundings &world) {
    if (enemy.state == 0) {
        start_chaser_flags(enemy, world);
        enemy.speed_x = 0;
        const int wait = world.clock.random & 0x3F;
        enemy.aux = wait == 0 ? kDebrisMinWait : wait;
        animate(enemy, world, 0);
        throw_up(enemy, world);
        roll_gravity(enemy, world);
        next_state(enemy);
    } else {
        projectile_physics(enemy);
    }
}

// AAC2: types 21 and 22 start where they are, which they remember.
void start_faller(Object &enemy, const Surroundings &world) {
    start_chaser_flags(enemy, world);
    enemy.phase = area_column(enemy, world);
    enemy.shot = enemy.y;
    scatter(enemy, world, world.slot);
    enemy.aux = 0;
    animate(enemy, world, 0);
    throw_up(enemy, world);
    roll_gravity(enemy, world);
    next_state(enemy);
}

// AAE4 to AB7F: a faller makes another like itself in one of four slots, at the place where the
// first one began, if that is on the screen.
std::optional<Made> make_faller(const Object &parent, const Surroundings &world, int shift = 3,
                                int state = 1) {
    const std::size_t slot =
        static_cast<std::size_t>(((world.clock.frame >> shift) & 3) + kFirstFallerSlot);
    if (world.slots[slot].type != ObjectType::None) {
        return std::nullopt;
    }
    // What the slot held before stays where nothing sets it.
    Object child = world.slots[slot];
    child.type = parent.type;
    child.state = static_cast<std::uint8_t>(state);
    child.hidden = false;
    child.aux = 0; // It does not wait before it flies.
    animate(child, world, 0);
    start_chaser_flags(child, world);
    child.y = parent.shot;
    child.direction = parent.direction;
    scatter(child, world, slot);
    throw_up(child, world);
    roll_gravity(child, world);
    const int across = parent.phase * 8 - world.camera;
    if (across < -world.view.before || across > 0xFF + world.view.after) {
        // 0:AB7F: it is given up only now, and the slot keeps the rest: its hit points go to
        // whoever takes it next without setting them.
        child.type = ObjectType::None;
        child.animation.sprite = 0;
    } else {
        child.x = across * 256 + (parent.x & 0xFF);
        if (static_cast<int>(parent.type) == 0x15) {
            world.sounds.play(Sound::Burst);
        } else if (static_cast<int>(parent.type) == 0x16) {
            world.sounds.play(Sound::Drip);
        }
    }
    return Made{child, slot};
}

// Type 21 makes more, in slot 8 only.
std::optional<Made> burster(Object &enemy, const Surroundings &world) {
    if (enemy.state == 0) {
        start_faller(enemy, world);
        return std::nullopt;
    }
    projectile_physics(enemy);
    return world.slot == kFirstDwellerSlot ? make_faller(enemy, world) : std::nullopt;
}

// Type 22 falls like type 21, lands, and stays a while.
std::optional<Made> dripper(Object &enemy, const Surroundings &world) {
    switch (enemy.state) {
    case 0:
        start_faller(enemy, world);
        return std::nullopt;
    case 1:
        projectile_physics(enemy);
        if (enemy.speed_y >= 0 && !look_ahead(enemy, world).no_ground_ahead) {
            enemy.gravity = kDripGravity;
            settle(enemy, world);
            start_animation(enemy.animation, static_cast<AnimationId>(kDripLanded));
            next_state(enemy);
            return std::nullopt;
        }
        if (enemy.speed_y >= 0 && world.slot == kFirstDwellerSlot) {
            return std::nullopt;
        }
        return make_faller(enemy, world);
    default:
        if (count_down(enemy.aux)) {
            enemy.type = ObjectType::Removed;
            return std::nullopt;
        }
        return make_faller(enemy, world);
    }
}

// 0:A55E for the player.
[[nodiscard]] int player_area_column(const Surroundings &world) {
    return std::min(((world.camera >> 3) & 0xFF) + (player_column(world) >> 3), 0xFF);
}

// A52A: a bomb, thrown up and to the side the lobber looks.
std::optional<Made> make_bomb(const Object &parent, const Surroundings &world) {
    for (std::size_t slot = kSlots; slot-- > kFirstDwellerSlot;) {
        if (world.slots[slot].type != ObjectType::None) {
            continue;
        }
        const assets::EnemyKind &kind = world.pack.enemies[kBombType];
        Object bomb = world.slots[slot];
        bomb.type = static_cast<ObjectType>(kBombType);
        bomb.state = 0;
        bomb.hidden = parent.hidden;
        bomb.flags = kind.flags;
        bomb.hit_points = kind.hit_points;
        bomb.gravity = kBombGravity;
        bomb.fall_limit = kBombLimit;
        bomb.timer = 0;
        bomb.speed_y = -kBombThrow;
        bomb.x = parent.x;
        bomb.y = parent.y;
        bomb.direction = parent.direction;
        start_animation(bomb.animation, static_cast<AnimationId>(kind.animations.front()));
        go(bomb, world, parent.direction == 0);
        return Made{bomb, slot};
    }
    return std::nullopt;
}

// A483: type 16 begins like the others that keep to a place, then notes on which side the
// player is.
void start_lobber(Object &enemy, const Surroundings &world) {
    enemy.phase = area_column(enemy, world);
    start_chaser_flags(enemy, world);
    animate(enemy, world, 0);
    go_towards_player(enemy, world);
    enemy.speed_x = 0;
    enemy.speed_y = 0;
    next_state(enemy);
    enemy.aux = player_area_column(world) >= enemy.phase ? 1 : 0;
}

// A4A1: its place drifts, a little at a time, as the player comes near or goes away.
void drift_home(Object &enemy, const Surroundings &world) {
    const int offset = player_area_column(world) - enemy.phase;
    bool forwards;
    if (offset >= 0) {
        if (enemy.aux != 0 && offset >= kDriftNear) {
            return;
        }
        forwards = enemy.aux == 0;
    } else {
        if (enemy.aux == 0 && -offset >= kDriftNear) {
            return;
        }
        forwards = enemy.aux == 0;
    }
    enemy.phase =
        forwards ? std::min(enemy.phase + kDriftStep, 0xFF) : std::max(enemy.phase - kDriftStep, 0);
}

// Type 16: keeps to a place like types 15 and 30, and lobs bombs.
std::optional<Made> lobber(Object &enemy, const Surroundings &world) {
    switch (enemy.state) {
    case 0:
        start_lobber(enemy, world);
        break;
    case 1:
        if (!outside(enemy, world)) {
            enemy.shot = 1;
            next_state(enemy);
        }
        break;
    case 2:
        if ((world.clock.frame & 0x1F) == 0 && (world.clock.random & 0x80) != 0) {
            animate(enemy, world, 1);
            enemy.state = 6;
            enemy.shot = kHomeWait;
            return make_bomb(enemy, world);
        }
        if ((world.clock.frame & 7) == 0) {
            drift_home(enemy, world);
        }
        homebody_walk(enemy, world);
        break;
    case 3:
        begin_fall(enemy);
        break;
    case 4:
        fall(enemy, world);
        break;
    case 5:
        enemy.shot = kHomeWait;
        enemy.state = 2;
        break;
    default:
        if (count_down(enemy.shot)) {
            animate(enemy, world, 0);
            enemy.shot = kHomeWait;
            enemy.state = 2;
        }
        break;
    }
    return std::nullopt;
}

// A555: a bomb flies and falls.
void bomb(Object &enemy) {
    enemy.speed_y = wrap16(enemy.speed_y + enemy.gravity);
    move_x(enemy);
    move_y(enemy);
}

// A5F9: a speed drops by a little each frame, towards nothing and beyond.
void slow_down(Object &enemy) {
    enemy.speed_x =
        wrap16(enemy.speed_x >= 0 ? enemy.speed_x - kSlowStep : enemy.speed_x + kSlowStep);
}

// Type 17: walks and slows down, or falls.
void sluggard(Object &enemy, const Surroundings &world) {
    switch (enemy.state) {
    case 0:
        start_chaser_flags(enemy, world);
        go_towards_player(enemy, world);
        animate(enemy, world, 0);
        enemy.aux = kSluggardWait;
        next_state(enemy);
        break;
    case 1: {
        const int before = enemy.state;
        walk(enemy, world, false);
        if (enemy.state == before) {
            slow_down(enemy);
        }
        break;
    }
    case 2:
        begin_fall(enemy);
        break;
    case 3:
        fall(enemy, world);
        break;
    default:
        // The carry that the original adds to the wait is not known: unverified.
        enemy.state = 3;
        enemy.aux = (world.clock.random & 0x0F) + 2;
        break;
    }
}

// Type 23: waits for the player to come near, then drops.
void trap(Object &enemy, const Surroundings &world) {
    switch (enemy.state) {
    case 0:
        start_chaser_flags(enemy, world);
        animate(enemy, world, 0);
        enemy.gravity = kTrapGravity;
        enemy.fall_limit = kTrapLimit;
        enemy.timer = 0;
        enemy.speed_y = kTrapSpeed;
        next_state(enemy);
        break;
    case 1:
        enemy.concealed = true;
        if (!outside(enemy, world) && columns_from_player(enemy, world) < kTrapNear) {
            enemy.concealed = false;
            next_state(enemy);
        }
        break;
    case 2:
        move_y(enemy);
        break;
    default:
        enemy.speed_y = wrap16(enemy.speed_y + enemy.gravity);
        move_x(enemy);
        move_y(enemy);
        break;
    }
}

// A9F4 and AC53: type 24 lies unseen. An explosion would make copies of it; there are no weapons
// that explode yet.
// 9844: what it does as it is set up, and as a copy of it appears.
void start_lurker(Object &enemy, const Surroundings &world) {
    start_chaser_flags(enemy, world);
    animate(enemy, world, 0);
    enemy.gravity = kTrapGravity;
    enemy.fall_limit = kTrapLimit;
    enemy.timer = 0;
    enemy.speed_y = kTrapSpeed;
}

// AC53: an explosion brings down another like it, somewhere across the screen.
std::optional<Made> lurker(Object &enemy, const Surroundings &world) {
    if (enemy.state == 0) {
        start_lurker(enemy, world);
        next_state(enemy);
        return std::nullopt;
    }
    if (enemy.state != 1) {
        trap(enemy, world); // The copies fall as type 23 does.
        return std::nullopt;
    }
    enemy.flags = 0;
    enemy.concealed = true;
    const std::size_t turn = (world.clock.frame >> 3) & 3;
    const std::size_t slot = turn + kFirstFallerSlot;
    if (!world.blast || world.slot != kFirstDwellerSlot || world.slots[slot].type != ObjectType::None) {
        return std::nullopt;
    }
    // What the slot held before stays where nothing sets it.
    Object child = world.slots[slot];
    child.type = enemy.type;
    child.state = 2;
    child.hidden = false;
    child.concealed = false;
    child.y = enemy.y;
    go(child, world, enemy.direction == 0);
    const int across = kLurkerColumns[turn] + ((world.clock.random >> 2) & 0x1F);
    child.x = across * 256 + (enemy.x & 0xFF);
    start_lurker(child, world);
    return Made{child, slot};
}

// A speed pulled one way, held at the top one.
[[nodiscard]] int pull(int speed, bool forwards) {
    speed = wrap16(speed + (forwards ? kThiefPull : -kThiefPull));
    if (forwards) {
        return (speed >> 8) == 1 ? kThiefTop : speed;
    }
    return (speed >> 8) == -2 ? -kThiefTop : speed;
}

// ADC5: it drifts after the player until it tires of it.
void thief_follow(Object &enemy, const Surroundings &world) {
    face_player(enemy, world);
    if (enemy.shot != 0) {
        --enemy.shot;
    }
    if ((world.clock.frame & 3) == 0 && count_down(enemy.aux)) {
        send_off(enemy, world.pack, player_column(world), world.view);
        enemy.fall_limit = 0; // It gives up: it goes upwards.
        return;
    }
    enemy.speed_y = pull(enemy.speed_y, world.player_y >= enemy.y);
    enemy.speed_x =
        pull(enemy.speed_x, outside(enemy, world) ? byte_column(enemy) >= 0x80
                                           : player_column(world) >= seen_column(enemy, world));
    move_y(enemy);
    move_x(enemy);
}

// Type 26. Touching the player is dealt with in game/damage.
void thief(Object &enemy, const Surroundings &world) {
    switch (enemy.state) {
    case 0:
        animate(enemy, world, 0);
        enemy.aux = kThiefFrames;
        enemy.speed_y = 0;
        enemy.phase = 0;
        enemy.shot = 0;
        go_towards_player(enemy, world);
        start_chaser_flags(enemy, world);
        next_state(enemy);
        break;
    case 1:
        thief_follow(enemy, world);
        break;
    case 2:
        next_state(enemy);
        break;
    case 3:
    case 4: // With what it took, for a while.
        if (enemy.animation.delay != 0) {
            --enemy.animation.delay;
        }
        enemy.gravity = (enemy.gravity - 1) & 0xFF;
        if (enemy.gravity == 0) {
            send_off(enemy, world.pack, player_column(world), world.view);
        }
        break;
    default:
        if (outside(enemy, world)) {
            enemy.type = ObjectType::Removed;
            break;
        }
        enemy.shot = kThiefFlees;
        enemy.speed_y =
            wrap16(enemy.speed_y + (enemy.fall_limit != 0 ? enemy.gravity : -kThiefGravity));
        move_x(enemy);
        move_y(enemy);
        break;
    }
}

// AFBA: the tongue waits, unseen, where its owner is.
std::optional<Made> make_tongue(Object &parent, const Surroundings &world) {
    for (std::size_t slot = kSlots; slot-- > kFirstDwellerSlot;) {
        if (world.slots[slot].type != ObjectType::None) {
            continue;
        }
        parent.state = 7;
        parent.shot = kTongueFrames;
        parent.phase = static_cast<int>(slot);
        Object tongue = world.slots[slot];
        tongue.type = static_cast<ObjectType>(kTongueType);
        tongue.phase = static_cast<int>(world.slot);
        tongue.hit_points = world.pack.enemies[kTongueType].hit_points;
        tongue.flags = 0;
        tongue.hidden = false;
        tongue.concealed = true;
        tongue.x = parent.x;
        tongue.y = parent.y;
        go(tongue, world, parent.direction == 0);
        return Made{tongue, slot};
    }
    return std::nullopt;
}

// B002: the tongue comes out ahead of its owner and stays with it.
std::optional<Made> stick_out(Object &enemy, const Surroundings &world) {
    const auto slot = static_cast<std::size_t>(enemy.phase) % kSlots;
    Object tongue = world.slots[slot];
    enemy.shot = (enemy.shot - 1) & 0xFF;
    if (enemy.shot == 0) {
        tongue.type = ObjectType::Removed;
        enemy.state = 3;
        animate(enemy, world, 0);
        return Made{tongue, slot};
    }
    if (enemy.shot > kTongueShows) {
        return std::nullopt;
    }
    if (enemy.shot == kTongueShows) {
        animate(enemy, world, 1);
        world.sounds.play(Sound::Tongue);
        tongue.direction = enemy.direction;
        start_chaser_flags(tongue, world);
        animate(tongue, world, 0);
    }
    tongue.concealed = false;
    tongue.hidden = enemy.hidden;
    tongue.y = (enemy.y - kTongueRise) & 0xFF;
    const int column = column_of(enemy) + (enemy.direction != 0 ? -kTongueReach : kTongueReach);
    tongue.x = column * 256 + (tongue.x & 0xFF);
    return Made{tongue, slot};
}

// Type 32: a walker that now and then, facing the player, puts out its tongue.
std::optional<Made> licker(Object &enemy, const Surroundings &world) {
    switch (enemy.state) {
    case 2:
        animate(enemy, world, 0);
        enemy.aux = world.clock.frame & 0x7F;
        go_towards_player(enemy, world);
        next_state(enemy);
        break;
    case 3:
        if (!outside(enemy, world) &&
            enemy.direction == (player_column(world) < seen_column(enemy, world) ? 1 : 0) &&
            (world.clock.random & 0x7F) == 0) {
            return make_tongue(enemy, world);
        }
        walk(enemy, world, false);
        break;
    case 4:
        begin_fall(enemy);
        break;
    case 5:
        fall(enemy, world);
        break;
    case 7:
        return stick_out(enemy, world);
    default:
        wait_to_stand(enemy);
        break;
    }
    return std::nullopt;
}

// B076: a tongue flickers, and goes when its owner does.
void tongue(Object &enemy, const Surroundings &world) {
    enemy.blink = (world.clock.frame >> 1) & 1;
    const Object &owner = world.slots[static_cast<std::size_t>(enemy.phase) % kSlots];
    if (static_cast<int>(owner.type) != kLickerType) {
        enemy.type = ObjectType::Removed;
    }
}

struct Prize {
    Gift gift;
    int animation;
};

// A8B6: what a new pick-up holds. A kind the player has no room for gives a heart.
[[nodiscard]] std::optional<Prize> choose_prize(const Surroundings &world) {
    Progress &progress = world.progress;
    const Inventory &inventory = world.inventory;
    const Prize heart{Gift::Energy, kHeartAnimation};
    if (--progress.prize_countdown < 0) {
        if (world.water) {
            ++progress.prize_countdown;
            return std::nullopt;
        }
        progress.prize_countdown = kRarePeriod;
        return Prize{Gift::Slingshot, kRareAnimation};
    }
    if (++progress.prize_cycle < kHeartPeriod) {
        switch ((world.clock.random >> 2) & 3) {
        case 0:
            if (inventory.max_ammo_1 != 0) {
                return Prize{Gift::Ammo1, kAmmo1Animation};
            }
            break;
        case 1:
            if (inventory.max_ammo_2 != 0) {
                return world.water ? std::nullopt
                                   : std::optional(Prize{Gift::Ammo2, kAmmo2Animation});
            }
            break;
        case 3:
            if (inventory.max_keys != 0) {
                return Prize{Gift::Keys, kKeyAnimation};
            }
            break;
        default:
            break;
        }
    }
    progress.prize_cycle = 0;
    return heart;
}

// Type 55: a pick-up falls to the ground, lies there a while and goes. Taking it is dealt with in
// game/damage.
void pickup(Object &object, const Surroundings &world) {
    switch (object.state) {
    case 0: {
        start_chaser_flags(object, world);
        const auto prize = choose_prize(world);
        if (!prize) {
            object.type = ObjectType::Removed;
            break;
        }
        object.shot = static_cast<int>(prize->gift);
        start_animation(object.animation, static_cast<AnimationId>(prize->animation));
        object.speed_x = 0;
        object.speed_y = 0;
        object.direction = 0;
        object.fall_limit = kPickupLimit;
        object.timer = 0;
        object.gravity = kPickupGravity;
        object.phase = kPickupFrames;
        next_state(object);
        break;
    }
    case 1:
        if (!world.water && look_ahead(object, world).no_ground_ahead) {
            object.speed_y = 0;
            next_state(object);
            break;
        }
        ++object.animation.delay; // It stands still.
        if ((world.clock.frame & 3) == 0 && count_down(object.phase)) {
            object.type = ObjectType::Removed;
        }
        break;
    default:
        fall(object, world);
        if (object.state != 2) {
            object.state = 1;
        }
        break;
    }
}

} // namespace

// AF46: it falls or, if it gave up, goes upwards.
void send_off(Object &thief, const assets::AssetPack &pack, int player_column, View view) {
    const assets::EnemyKind &kind = pack.enemies[kThiefType];
    thief.shot = kThiefFlees;
    if (!kind.animations.empty()) {
        start_animation(thief.animation, static_cast<AnimationId>(kind.animations.front()));
    }
    thief.flags = 0;
    thief.speed_y = 0;
    thief.gravity = kThiefGravity;
    thief.fall_limit = kThiefGravity;
    const bool rightwards = outside(thief, view)
                                ? byte_column(thief) >= 0x80
                                : (player_column & 0xFF) >= seen_column(thief, view);
    thief.direction = rightwards ? 0 : 1;
    thief.speed_x = rightwards ? kind.speed : wrap16(-kind.speed);
    thief.state = 5;
}

// The pictures of type 39, by what it does.
constexpr auto kGunmanWalks = static_cast<AnimationId>(38);
constexpr auto kGunmanShoots = static_cast<AnimationId>(41);
constexpr auto kGunmanLies = static_cast<AnimationId>(78);
constexpr auto kClimberClimbs = static_cast<AnimationId>(81);
constexpr auto kClimberDescends = static_cast<AnimationId>(88);
constexpr auto kClimberThrows = static_cast<AnimationId>(90);
constexpr auto kClimberLies = static_cast<AnimationId>(92);

// The top of the walker's wait: 0:9E01 reads a byte at $0F + slot, which is not the random number
// but whatever the program keeps there. For all but two slots it is zero.
[[nodiscard]] int gunman_wait(const Surroundings &world) {
    const int held = world.slot == 13 ? 3 : world.slot == 14 ? world.clock.random : 0;
    return (held & 0x3F) + kGunmanWait;
}

void gunman_set_off(Object &enemy, const Surroundings &world) {
    go_towards_player(enemy, world);
    start_animation(enemy.animation, kGunmanWalks);
    enemy.timer = gunman_wait(world);
    enemy.phase = 1;
    if (static_cast<int>(enemy.type) != kClimberType) {
        return;
    }
    // A0F7: far above or below, it walks long and looks for a ladder.
    const int rows = world.player_y - enemy.y;
    if (std::abs(rows) >= kClimberFar) {
        enemy.timer = (world.clock.random & 0x7F) + kClimberLongWalk;
        enemy.shot = (enemy.shot & ~(kWantsUp | kWantsDown)) | (rows < 0 ? kWantsUp : kWantsDown);
    }
}

// 9956: ways up and down where it stands.
[[nodiscard]] int ladders(const Object &enemy, const Surroundings &world) {
    const int beyond = kind_of(enemy, world).reach.y + kLadderBeyond;
    return (cell_at(enemy, world, 0, beyond) == kLadder ? kWantsDown : 0) |
           (cell_at(enemy, world, 0, -beyond) == kLadder ? kWantsUp : 0);
}

[[nodiscard]] int scrolled_column(const Object &enemy, const Surroundings &world) {
    return (world.camera + seen_column(enemy, world)) & 0xFF;
}

// 9EE2: up and forward.
void gunman_take_off(Object &enemy, const Surroundings &world) {
    enemy.mark = scrolled_column(enemy, world);
    enemy.gravity = kGunmanGravity;
    enemy.fall_limit = kGunmanFallLimit;
    enemy.timer = 0;
    enemy.speed_y = kGunmanJump;
    enemy.phase = 1;
}

// 9E12: a step, and what to do about what is there.
void gunman_step(Object &enemy, const Surroundings &world) {
    const int before = enemy.x;
    move_x(enemy);
    const Probe probe = look_ahead(enemy, world);
    const bool towards = (player_column(world) >= seen_column(enemy, world)) == (enemy.direction == 0);
    const auto jump = [&] {
        enemy.x = before;
        enemy.state = 2;
        enemy.phase = 0;
    };
    if (probe.no_ground_ahead) {
        if ((enemy.shot & kWantsDown) != 0) { // Off the edge.
            gunman_take_off(enemy, world);
            enemy.speed_y = 0;
            enemy.state = 2;
            return;
        }
        if (!outside(enemy, world) && towards) {
            jump();
            return;
        }
        // Ground on one side only: that way. On neither: down.
        const int side = kind_of(enemy, world).reach.x;
        const int down = kind_of(enemy, world).reach.y;
        const bool left_open = lets_through(cell_at(enemy, world, -side, down));
        const bool right_open = lets_through(cell_at(enemy, world, side, down));
        if (left_open && right_open) {
            gunman_take_off(enemy, world);
            enemy.speed_y = 0;
            enemy.state = 2;
        } else {
            enemy.x = before;
            go(enemy, world, left_open);
        }
    } else if (probe.wall) {
        if (!outside(enemy, world) && towards) {
            jump();
        } else {
            enemy.x = before;
            turn_round(enemy, world);
        }
    } else if ((enemy.shot & ladders(enemy, world)) != 0) {
        enemy.state = 3;
        enemy.phase = 0;
    } else if (--enemy.timer == 0) {
        enemy.phase = 0;
    } else if ((world.clock.frame & 1) == 0 && count_down(enemy.aux)) {
        enemy.state = 5;
        enemy.phase = 0;
    }
}

// 9ED8: the jump, and what follows the landing.
void gunman_jump(Object &enemy, const Surroundings &world) {
    if (enemy.phase == 0) {
        gunman_take_off(enemy, world);
        return;
    }
    fall(enemy, world);
    if (enemy.y >= kGunmanLowestTop && enemy.y < kGunmanTop) {
        enemy.y = kGunmanTop;
    }
    if (enemy.state == 2) {
        return;
    }
    const bool back = std::abs(scrolled_column(enemy, world) - enemy.mark) < kGunmanSameColumn;
    enemy.state = 1;
    enemy.phase = 0;
    if (back) {
        // It got nowhere: it walks the other way for a while.
        const int looked = enemy.direction;
        gunman_set_off(enemy, world);
        enemy.direction = looked;
        enemy.timer = kGunmanLanded;
        turn_round(enemy, world);
    }
}

// 9F53: up or down a ladder.
void climber_ladder(Object &enemy, const Surroundings &world) {
    const auto walk_again = [&] {
        gunman_set_off(enemy, world);
        enemy.shot &= ~(kWantsUp | kWantsDown);
        enemy.state = 1;
        start_animation(enemy.animation, kGunmanWalks);
    };
    switch (enemy.phase) {
    case 0:
        enemy.x += (enemy.direction == 0 ? kLadderAside : -kLadderAside) * 256;
        turn_round(enemy, world);
        enemy.speed_x = 0;
        if ((enemy.shot & kWantsUp) != 0) {
            start_animation(enemy.animation, kClimberClimbs);
            enemy.speed_y = -kClimbSpeed;
            enemy.phase = 1;
        } else {
            start_animation(enemy.animation, kClimberDescends);
            enemy.gravity = kClimbPause;
            enemy.y = (enemy.y + kClimbSink) & 0xFF;
            enemy.speed_y = kClimbSpeed;
            enemy.phase = 3;
        }
        break;
    case 1:
        move_y(enemy);
        if (!look_ahead(enemy, world).no_ground_ahead) {
            enemy.gravity = kClimbPause;
            start_animation(enemy.animation, kClimberDescends);
            enemy.phase = 2;
        }
        break;
    case 2:
        if (count_down(enemy.gravity)) {
            enemy.y = (enemy.y - kClimbOver) & 0xFF;
            settle(enemy, world);
            walk_again();
        }
        break;
    case 3:
        if (enemy.gravity != 0) {
            if (--enemy.gravity == 0) {
                start_animation(enemy.animation, kClimberClimbs);
            }
            break;
        }
        move_y(enemy);
        if (!look_ahead(enemy, world).no_ground_ahead) {
            enemy.y = (enemy.y + kLadderAside) & 0xFF;
            settle(enemy, world);
            enemy.phase = 4;
        }
        break;
    default:
        walk_again();
        break;
    }
}

// A032: a hop, a long lie, and up again.
void gunman_down(Object &enemy, const Surroundings &world) {
    switch (enemy.phase) {
    case 0:
        enemy.flags = 0;
        enemy.gravity = kGunmanHeavy;
        enemy.speed_y = kGunmanBounce;
        enemy.phase = 1;
        break;
    case 1:
        enemy.speed_y = wrap16(enemy.speed_y + enemy.gravity);
        move_y(enemy);
        if (!look_ahead(enemy, world).no_ground_ahead) {
            settle(enemy, world);
            start_animation(enemy.animation, static_cast<int>(enemy.type) == kClimberType
                                                 ? kClimberLies
                                                 : kGunmanLies);
            enemy.timer = kGunmanDown;
            enemy.phase = 2;
        }
        break;
    default:
        if ((world.clock.frame & 1) == 0 && --enemy.timer == 0) {
            enemy.flags = kind_of(enemy, world).flags;
            enemy.hit_points = kind_of(enemy, world).hit_points;
            enemy.state = 1;
            enemy.phase = 0;
        }
        break;
    }
}

[[nodiscard]] std::optional<Made> make_bullet(const Object &parent, const Surroundings &world) {
    for (std::size_t slot = kSlots; slot-- > kFirstDwellerSlot;) {
        if (world.slots[slot].type != ObjectType::None) {
            continue;
        }
        const assets::EnemyKind &kind = world.pack.enemies[kBulletType];
        Object bullet;
        bullet.type = static_cast<ObjectType>(kBulletType);
        bullet.state = 2;
        bullet.flags = kind.flags;
        bullet.hit_points = kind.hit_points;
        bullet.aux = kBulletFrames;
        bullet.x = parent.x;
        bullet.y = (parent.y - kBulletAbove) & 0xFF;
        start_animation(bullet.animation, static_cast<AnimationId>(kind.animations.front()));
        go(bullet, world, parent.direction == 0);
        world.sounds.play(Sound::Bullet);
        return Made{bullet, slot};
    }
    return std::nullopt;
}

// A0D0, A245 and A2D2: what each throws, from where it stands and the way it looks.
[[nodiscard]] std::optional<Made> make_thrown(const Object &parent, const Surroundings &world,
                                              int type) {
    for (std::size_t slot = kSlots; slot-- > kFirstDwellerSlot;) {
        if (world.slots[slot].type != ObjectType::None) {
            continue;
        }
        const assets::EnemyKind &kind = world.pack.enemies[static_cast<std::size_t>(type)];
        Object thrown;
        thrown.type = static_cast<ObjectType>(type);
        thrown.flags = kind.flags;
        thrown.hit_points = kind.hit_points;
        thrown.x = parent.x;
        thrown.y = parent.y;
        start_animation(thrown.animation, static_cast<AnimationId>(kind.animations.front()));
        go(thrown, world, parent.direction == 0);
        if (type == kBouncerType) {
            thrown.shot = (world.clock.random & 7) + 2; // Bounces.
            thrown.gravity = kBouncerGravity;
            thrown.fall_limit = kBouncerLimit;
            thrown.speed_y = kBouncerThrow;
        } else {
            // It splits sooner the nearer the player is.
            const int away = std::abs(player_column(world) - seen_column(parent, world));
            const int wait = away < kSplitterNear ? 0 : (away - kSplitterNear) >> 2;
            thrown.timer = wait != 0 ? wait : kSplitterShortest;
        }
        if (type == kSplitterType) {
            world.sounds.play(Sound::Shot);
        }
        return Made{thrown, slot};
    }
    return std::nullopt;
}

// A088: type 37 stops, then throws once it is on screen.
std::optional<Made> climber_throw(Object &enemy, const Surroundings &world) {
    switch (enemy.phase) {
    case 0:
        enemy.aux = kGunmanAim;
        start_animation(enemy.animation, kClimberThrows);
        enemy.phase = 1;
        break;
    case 1:
        if (count_down(enemy.aux) && !outside(enemy, world)) {
            enemy.phase = 2;
            return make_thrown(enemy, world, kBouncerType);
        }
        break;
    default: {
        const int random = world.clock.random;
        enemy.aux = random >= 0x40 ? random : random + 0x60;
        enemy.state = 1;
        enemy.phase = 0;
        break;
    }
    }
    return std::nullopt;
}

// A171: it bounces a few times, then bursts.
void bouncer(Object &enemy, const Surroundings &world) {
    switch (enemy.state) {
    case 0:
        fall(enemy, world);
        if (enemy.state != 0) {
            enemy.shot = (enemy.shot - 1) & 0xFF;
            if (enemy.shot < 0x80) {
                enemy.state = 0;
                enemy.speed_y = wrap16(-enemy.speed_y);
            }
        }
        if (enemy.shot < 2) {
            enemy.blink = enemy.shot + 2; // It flashes before it bursts.
        }
        break;
    case 1:
        enemy.flags = kind_of(enemy, world).flags;
        enemy.timer = kBouncerBurst;
        animate(enemy, world, 1);
        next_state(enemy);
        world.sounds.play(Sound::Explosion);
        break;
    default:
        if (--enemy.timer == 0) {
            enemy.type = ObjectType::Removed;
        }
        break;
    }
}

// A2F1: it flies, then becomes three, one going on and the others up and down.
std::optional<Made> splitter(Object &enemy, const Surroundings &world) {
    if (enemy.state == 0 && --enemy.timer == 0) {
        next_state(enemy);
        return std::nullopt;
    }
    if (enemy.state != 1) {
        move_x(enemy);
        move_y(enemy);
        return std::nullopt;
    }
    next_state(enemy);
    std::optional<Made> made;
    for (std::size_t slot = kSlots; slot-- > kFirstDwellerSlot;) {
        if (world.slots[slot].type != ObjectType::None) {
            continue;
        }
        Object piece = enemy;
        piece.speed_y = made ? -kSplitterSpread : kSplitterSpread;
        if (!made) {
            made = Made{piece, slot};
        } else {
            made->second = piece;
            made->second_slot = slot;
            break;
        }
    }
    return made;
}

// A29F: it stops, aims and shoots.
std::optional<Made> gunman_shoot(Object &enemy, const Surroundings &world) {
    switch (enemy.phase) {
    case 0:
        start_animation(enemy.animation, kGunmanShoots);
        enemy.timer = kGunmanAim;
        go_towards_player(enemy, world);
        enemy.phase = 1;
        break;
    case 1:
        if (--enemy.timer == 0) {
            enemy.phase = 2;
        } else if (enemy.timer == kGunmanFire && !outside(enemy, world)) {
            return static_cast<int>(enemy.type) == kGunmanType
                       ? make_bullet(enemy, world)
                       : make_thrown(enemy, world, kSplitterType);
        }
        break;
    default: {
        const int random = world.clock.random;
        enemy.aux = random >= 0x40 ? random : random + 0x60;
        enemy.state = 1;
        enemy.phase = 0;
        break;
    }
    }
    return std::nullopt;
}

std::optional<Made> gunman(Object &enemy, const Surroundings &world) {
    switch (enemy.state) {
    case 0:
        enemy.flags = kind_of(enemy, world).flags;
        enemy.hit_points = kind_of(enemy, world).hit_points;
        enemy.phase = 0;
        enemy.timer = kGunmanWait;
        enemy.aux = kGunmanFirstShotWait;
        next_state(enemy);
        break;
    case 1:
        if (enemy.phase == 0) {
            gunman_set_off(enemy, world);
        } else {
            gunman_step(enemy, world);
        }
        // Only type 37 keeps looking for ladders.
        if (static_cast<int>(enemy.type) != kClimberType) {
            enemy.shot &= ~(kWantsUp | kWantsDown);
        }
        break;
    case 2:
        gunman_jump(enemy, world);
        break;
    case 3:
        climber_ladder(enemy, world);
        break;
    case 4:
        gunman_down(enemy, world);
        break;
    case 5:
        return static_cast<int>(enemy.type) == kClimberType ? climber_throw(enemy, world)
                                                            : gunman_shoot(enemy, world);
    default:
        break;
    }
    return std::nullopt;
}

// 9BEF: sideways speed goes towards zero.
void hopper_drag(Object &enemy) {
    enemy.speed_x += enemy.speed_x >= 0 ? -kHopperDrag : kHopperDrag;
}

// 91AB and 9C18: a fall that lands with an upward speed does not count as landing.
void hopper_fall(Object &enemy, const Surroundings &world) {
    const int before = enemy.state;
    fall(enemy, world);
    if (enemy.state != before && enemy.speed_y < 0) {
        enemy.speed_y = wrap16(-enemy.speed_y);
        --enemy.state;
    }
}

// 9BBD: down on the ground it hops again; high up it waits.
void hopper_decide(Object &enemy) {
    enemy.state = enemy.y < kHopperLow ? 3 : 1;
}

// Type 12.
void hopper(Object &enemy, const Surroundings &world) {
    switch (enemy.state) {
    case 0:
        start_chaser_flags(enemy, world);
        animate(enemy, world, 0);
        go_towards_player(enemy, world);
        next_state(enemy);
        break;
    case 1:
        if (static_cast<int>(enemy.type) != kStillHopperType) {
            go_towards_player(enemy, world);
        }
        enemy.gravity = kHopperGravity;
        enemy.aux = 0;
        enemy.timer = 0;
        enemy.fall_limit = kHopperLimit;
        enemy.speed_y = kHopperJump;
        enemy.shot = kHopperAirBase + static_cast<int>(world.slot);
        next_state(enemy);
        break;
    case 2:
        hopper_drag(enemy);
        hopper_fall(enemy, world);
        if (!count_down(enemy.shot)) {
            break;
        }
        if ((world.clock.random & 2) != 0) {
            enemy.state = 3;
        } else if (world.player_y >= enemy.y && world.player_y - enemy.y >= kHopperFar) {
            enemy.state = 3;
        } else {
            hopper_decide(enemy);
        }
        break;
    case 3:
        hopper_drag(enemy);
        hopper_fall(enemy, world);
        if ((world.clock.frame & kHopperPick) == static_cast<int>(world.slot) &&
            ((world.clock.random & 2) == 0 || (world.clock.frame & 0x40) == 0)) {
            hopper_decide(enemy);
        }
        break;
    default:
        hopper_decide(enemy);
        break;
    }
}

// 9C44: it begins in the middle. The original looks for a row above or below the player, but with
// a register it does not set: every run measured ended in the middle (not understood further).
void swoop_start(Object &enemy, const Surroundings &world) {
    start_chaser_flags(enemy, world);
    animate(enemy, world, 0);
    go_towards_player(enemy, world);
    enemy.y = kSwoopMiddle;
    next_state(enemy);
}

// 9C8F: it flies in until it is well on the screen, then takes off after the player.
void swoop_enter(Object &enemy, const Surroundings &world) {
    move_x(enemy);
    if (outside(enemy, world)) {
        return;
    }
    const int column = seen_column(enemy, world);
    if (enemy.direction == 0 ? column < kSwoopRight : column >= kSwoopLeft) {
        return;
    }
    enemy.aux = enemy.direction ^ 1;
    enemy.speed_x = enemy.direction == 0 ? kSwoopSpeed : -kSwoopSpeed;
    enemy.gravity = kSwoopGravity;
    enemy.fall_limit = kSwoopLimit;
    enemy.timer = 0;
    enemy.speed_y = world.player_y >= enemy.y ? kSwoopRise : -kSwoopRise;
    next_state(enemy);
}

// 9D59 and 9CEF: the sideways speed changes by steps, which makes an arc.
void swoop_arc(Object &enemy, const Surroundings &world) {
    const bool was_negative = enemy.speed_x < 0;
    if (enemy.aux != 0) {
        enemy.speed_x = wrap16(enemy.speed_x - enemy.gravity);
        if (enemy.speed_x < 0 && (wrap16(-enemy.speed_x) >> 8) >= enemy.fall_limit) {
            enemy.aux ^= 0xFF;
        }
    } else {
        enemy.speed_x = wrap16(enemy.speed_x + enemy.gravity);
        if (enemy.speed_x >= 0 && (enemy.speed_x >> 8) >= enemy.fall_limit) {
            enemy.aux ^= 0xFF;
        }
    }
    move_x(enemy);
    move_y(enemy);
    if ((enemy.speed_x < 0) != was_negative) {
        turn_round(enemy, world);
    }
    const bool done = enemy.aux != 0 ? enemy.speed_x < -kSwoopSpeed : enemy.speed_x >= kSwoopSpeed;
    if (done) {
        next_state(enemy);
        go(enemy, world, enemy.direction == 0);
    }
}

// Type 13.
void swooper_arc(Object &enemy, const Surroundings &world) {
    switch (enemy.state) {
    case 0:
        swoop_start(enemy, world);
        break;
    case 1:
        swoop_enter(enemy, world);
        break;
    case 2:
        swoop_arc(enemy, world);
        break;
    default:
        move_x(enemy);
        break;
    }
}

// 93F7 and 9D35: the setting of a bob; type 14 starts straight away, with its own flags.
void floater_start(Object &enemy, const Surroundings &world, int gravity) {
    if (static_cast<int>(enemy.type) == kBobberType) {
        start_chaser_flags(enemy, world);
    }
    animate(enemy, world, 0);
    go_towards_player(enemy, world);
    enemy.gravity = gravity;
    enemy.aux = 0;
    enemy.speed_y = 0;
    enemy.fall_limit = kBobLimit;
    enemy.timer = 0;
    next_state(enemy);
}

// Types 3 and 14.
void floater(Object &enemy, const Surroundings &world) {
    const bool bobber = static_cast<int>(enemy.type) == kBobberType;
    if (enemy.state == (bobber ? 0 : 2)) {
        floater_start(enemy, world, bobber ? kBobberGravity : kFloaterGravity);
    } else {
        hover(enemy);
    }
}

// ACFA to AD33: walks to and fro; at an edge or a wall it leaps, or falls if there is nothing on
// either side; now and then it leaps for no reason.
void leaper_walk(Object &enemy, const Surroundings &world) {
    const int before = enemy.x;
    move_x(enemy);
    const Probe probe = look_ahead(enemy, world);
    bool leap = false;
    if (!probe.no_ground_ahead && !probe.wall) {
        const int frame = world.clock.frame;
        const int slot = static_cast<int>(world.slot);
        if ((frame & 0x0F) != (slot & 0x0F) || (world.clock.random & 7) != (slot & 7)) {
            return;
        }
        leap = true;
    } else {
        enemy.x = before;
        const assets::EnemyKind &kind = kind_of(enemy, world);
        const bool left_open = lets_through(cell_at(enemy, world, -kind.reach.x, kind.reach.y));
        const bool right_open = lets_through(cell_at(enemy, world, kind.reach.x, kind.reach.y));
        if (left_open && right_open) {
            next_state(enemy);
            return;
        }
        leap = true;
    }
    if (leap) {
        enemy.speed_y = kLeaperSpeed;
        enemy.fall_limit = kLeaperLimit;
        enemy.timer = 0;
        enemy.gravity = kLeaperGravity;
        enemy.state += 2;
    }
}

// Type 25.
std::optional<Made> leaper(Object &enemy, const Surroundings &world) {
    if (enemy.state == 0) {
        start_chaser_flags(enemy, world);
        enemy.phase = area_column(enemy, world);
        enemy.shot = enemy.y;
        go_towards_player(enemy, world);
        enemy.aux = enemy.direction;
        animate(enemy, world, 0);
        next_state(enemy);
        return std::nullopt;
    }
    std::optional<Made> made;
    if (world.slot == kFirstDwellerSlot) {
        made = make_faller(enemy, world, kLeaperShift, 0);
    }
    switch (enemy.state) {
    case 1:
        leaper_walk(enemy, world);
        break;
    case 2:
        begin_fall(enemy);
        break;
    case 3:
        fall(enemy, world);
        break;
    default:
        enemy.state = 1;
        go(enemy, world, enemy.aux == 0);
        break;
    }
    return made;
}

// A788: it goes for the player, and for a while it will not stop.
void stalker_resume(Object &enemy, const Surroundings &world) {
    go_towards_player(enemy, world);
    enemy.state = 2;
    const int wait = world.clock.random & 0x7F;
    enemy.timer = wait < kStalkerMinWait ? wait + 0x20 : wait;
    enemy.mark = 0;
}

// A6C4 to A709: it keeps to a distance of the player.
void stalker_keep_distance(Object &enemy, const Surroundings &world) {
    const int offset = player_column(world) - seen_column(enemy, world);
    const int distance = std::abs(offset);
    if (distance >= kStalkerFar) {
        go(enemy, world, offset >= 0);
    } else if (distance < kStalkerNear) {
        go(enemy, world, offset < 0);
    } else {
        return;
    }
    face_player(enemy, world);
}

// A6D7 to A71B: an edge ahead.
void stalker_at_edge(Object &enemy, const Surroundings &world) {
    face_movement(enemy);
    const assets::EnemyKind &kind = kind_of(enemy, world);
    const bool left_open = lets_through(cell_at(enemy, world, -kind.reach.x, kind.reach.y));
    const bool right_open = lets_through(cell_at(enemy, world, kind.reach.x, kind.reach.y));
    face_player(enemy, world);
    if (left_open && right_open) {
        next_state(enemy); // Nothing on either side: it falls.
        return;
    }
    const int distance = std::abs(player_column(world) - seen_column(enemy, world));
    if (distance >= kStalkerEdgeFar) {
        go_towards_player(enemy, world);
    } else if (distance < kStalkerEdgeNear) {
        go_towards_player(enemy, world);
        turn_round(enemy, world); // Away from it.
    }
}

// A65E to A71E: walks, and jumps at a wall.
void stalker_walk(Object &enemy, const Surroundings &world) {
    const int before = enemy.x;
    move_x(enemy);
    if (((static_cast<int>(world.slot) ^ world.clock.frame) & 1) == 0) {
        return;
    }
    face_movement(enemy);
    const Probe probe = look_ahead(enemy, world);
    face_player(enemy, world);
    if (probe.wall) {
        enemy.mark = (world.camera + column_of(enemy)) & 0xFF;
        enemy.x = before;
        enemy.state = 4;
        enemy.gravity = kStalkerJumpGravity;
        enemy.fall_limit = kStalkerJumpLimit;
        enemy.speed_y = kStalkerJump;
        enemy.timer = 0;
    } else if (probe.no_ground_ahead) {
        stalker_at_edge(enemy, world);
    } else if (count_down(enemy.timer)) {
        enemy.state = 6;
        enemy.phase = 0;
    } else if (outside(enemy, world)) {
        go_towards_player(enemy, world);
        face_player(enemy, world);
    } else if (enemy.mark != 0) {
        --enemy.mark;
    } else {
        stalker_keep_distance(enemy, world);
    }
}

// A751: after a jump over a wall, either it got over or it turns back.
void stalker_land(Object &enemy, const Surroundings &world) {
    const int here = (world.camera + column_of(enemy)) & 0xFF;
    if (std::abs(here - enemy.mark) >= 5) {
        stalker_resume(enemy, world);
        return;
    }
    enemy.direction = enemy.speed_x < 0 ? 1 : 0;
    turn_round(enemy, world);
    face_player(enemy, world);
    enemy.state = 2;
    enemy.timer = kStalkerRest;
    enemy.mark = kStalkerMarkWait;
}

// A803 to A846: the lance is where the rider is, a little ahead of it.
Object lance_held(Object lance, const Object &rider, const Surroundings &world) {
    start_chaser_flags(lance, world);
    lance.hidden = rider.hidden;
    lance.y = rider.y;
    lance.x = rider.x + (rider.direction == 0 ? kLanceReach : -kLanceReach) * 256;
    go(lance, world, rider.direction == 0);
    return lance;
}

// A81B: the lance comes out in the last of the slots that are free.
std::optional<Made> bring_out_lance(Object &rider, const Surroundings &world) {
    for (std::size_t slot = kSlots; slot-- > kLanceFirstSlot;) {
        if (world.slots[slot].type != ObjectType::None) {
            continue;
        }
        Object lance = world.slots[slot];
        lance.type = static_cast<ObjectType>(kLanceType);
        lance.shot = static_cast<int>(world.slot);
        animate(lance, world, 0);
        rider.shot = static_cast<int>(slot);
        return Made{lance_held(lance, rider, world), slot};
    }
    return std::nullopt;
}

// A7EA: the stalkers that carry one.
[[nodiscard]] bool holds_lance(int type) {
    return type == kRiderType || type == kKeeperType;
}

// A7A3: a dash at double speed.
std::optional<Made> stalker_dash(Object &enemy, const Surroundings &world) {
    if (enemy.phase == 0) {
        go_towards_player(enemy, world);
        enemy.speed_x = wrap16(enemy.speed_x * 2);
        animate(enemy, world, 0);
        enemy.timer = kStalkerRush;
        ++enemy.phase;
        return std::nullopt;
    }
    const bool has_lance = enemy.shot > 0 && static_cast<std::size_t>(enemy.shot) < kSlots &&
                           world.slots[static_cast<std::size_t>(enemy.shot)].type ==
                               static_cast<ObjectType>(kLanceType);
    if (count_down(enemy.timer)) {
        std::optional<Made> made;
        if (has_lance) {
            Object lance = world.slots[static_cast<std::size_t>(enemy.shot)];
            lance.type = ObjectType::Removed;
            made = Made{lance, static_cast<std::size_t>(enemy.shot)};
        }
        stalker_resume(enemy, world);
        return made;
    }
    const int before = enemy.x;
    move_x(enemy);
    const Probe probe = look_ahead(enemy, world);
    if (probe.no_ground_ahead || probe.wall) {
        enemy.x = before;
    }
    if (!holds_lance(static_cast<int>(enemy.type))) {
        return std::nullopt;
    }
    if (enemy.timer > kLanceTime) {
        return std::nullopt;
    }
    if (enemy.timer == kLanceTime) {
        return bring_out_lance(enemy, world);
    }
    if (has_lance) {
        return Made{lance_held(world.slots[static_cast<std::size_t>(enemy.shot)], enemy, world),
                    static_cast<std::size_t>(enemy.shot)};
    }
    return std::nullopt;
}

// Type 42: held by a rider, it goes when the rider does.
void lance(Object &enemy, const Surroundings &world) {
    start_chaser_flags(enemy, world);
    const ObjectType holder = world.slots[static_cast<std::size_t>(enemy.shot) % kSlots].type;
    if (!holds_lance(static_cast<int>(holder))) {
        enemy.type = ObjectType::Removed;
    }
}

// Types 18 and 36.
std::optional<Made> stalker(Object &enemy, const Surroundings &world) {
    switch (enemy.state) {
    case 0:
        enemy.flags = 0;
        enemy.mark = 0;
        animate(enemy, world, 0);
        next_state(enemy);
        break;
    case 1:
        start_chaser_flags(enemy, world);
        animate(enemy, world, 0);
        enemy.state = 2;
        enemy.phase = 0;
        break;
    case 2:
        stalker_walk(enemy, world);
        break;
    case 3:
        begin_fall(enemy);
        break;
    case 4:
        face_movement(enemy);
        fall(enemy, world);
        face_player(enemy, world);
        break;
    case 5:
        stalker_land(enemy, world);
        break;
    default:
        return stalker_dash(enemy, world);
    }
    return std::nullopt;
}

bool has_behaviour(ObjectType type) {
    switch (static_cast<int>(type)) {
    case 1:
    case 2:
    case kFloaterType:
    case kBobberType:
    case 4:
    case 5:
    case 6:
    case 7:
    case 8:
    case 0x0C:
    case kStalkerType:
    case kKeeperType:
    case kRiderType:
    case kLanceType:
    case kStillHopperType:
    case kLeaperType:
    case kSwooperType:
    case 0x0F:
    case 0x13:
    case 0x10:
    case 0x11:
    case 0x17:
    case 0x14:
    case 0x15:
    case 0x16:
    case kBombType:
    case 0x1E:
    case 0x23:
    case 0x21:
    case 0x22:
    case kShotType:
    case kLurkerType:
    case kThiefType:
    case kLickerType:
    case kTongueType:
    case kPickupType:
    case kClimberType:
    case kBomberType:
    case kGunmanType:
    case kBouncerType:
    case kSplitterType:
    case kBulletType:
        return true;
    default:
        return false;
    }
}

std::optional<Made> step_enemy(Object &enemy, const Surroundings &world) {
    const int type = static_cast<int>(enemy.type);
    if (static_cast<std::size_t>(type) >= world.pack.enemies.size()) {
        return std::nullopt; // A pack without that type.
    }
    // Most begin with a puff of smoke.
    if (enemy.state < 2 && type != 0x10 && type != 0x11 && type != 0x17 && type != kBombType &&
        type != 0x13 && type != 0x14 && type != 0x15 && type != 0x16 && type != 0x23 && type != 7 &&
        type != 8 && type != kBobberType && type != 0x0C && type != kStalkerType &&
        type != kKeeperType &&
        type != kRiderType && type != kLanceType && type != kStillHopperType &&
        type != kLeaperType && type != kSwooperType && type != 0x0F && type != 0x1E &&
        type != kShotType && type != kLurkerType && type != kThiefType && type != kTongueType &&
        type != kPickupType && type != kGunmanType && type != kBulletType && type != kClimberType &&
        type != kBomberType && type != kBouncerType && type != kSplitterType) {
        appear(enemy, world);
        return std::nullopt;
    }
    switch (type) {
    case 1:
    case 2:
        jumper(enemy, world);
        break;
    case kFloaterType:
    case kBobberType:
        floater(enemy, world);
        break;
    case 4:
    case 0x21:
    case 0x22:
        walker(enemy, world);
        break;
    case 5:
        bat(enemy, world);
        break;
    case 6:
        return shooter(enemy, world);
    case 0x13:
        chaser(enemy, world);
        break;
    case 0x23:
        brute(enemy, world);
        break;
    case 0x14:
        debris(enemy, world);
        break;
    case 0x10:
        return lobber(enemy, world);
    case 0x11:
        sluggard(enemy, world);
        break;
    case 0x17:
        trap(enemy, world);
        break;
    case kBombType:
        bomb(enemy);
        break;
    case 0x15:
        return burster(enemy, world);
    case 0x16:
        return dripper(enemy, world);
    case 7:
        ghost(enemy, world);
        break;
    case 0x0C:
    case kStillHopperType:
        hopper(enemy, world);
        break;
    case kSwooperType:
        swooper_arc(enemy, world);
        break;
    case kLeaperType:
        return leaper(enemy, world);
    case kStalkerType:
    case kKeeperType:
    case kRiderType:
        return stalker(enemy, world);
    case kLanceType:
        lance(enemy, world);
        break;
    case 8:
        swooper(enemy, world);
        break;
    case 0x0F:
    case 0x1E:
        homebody(enemy, world);
        break;
    case kShotType:
    case kBulletType: // The same flight.
        shot_flight(enemy, world);
        break;
    case kClimberType:
    case kBomberType:
    case kGunmanType:
        return gunman(enemy, world);
    case kBouncerType:
        bouncer(enemy, world);
        break;
    case kSplitterType:
        return splitter(enemy, world);
    case kLurkerType:
        return lurker(enemy, world);
    case kThiefType:
        thief(enemy, world);
        break;
    case kLickerType:
        return licker(enemy, world);
    case kTongueType:
        tongue(enemy, world);
        break;
    case kPickupType:
        pickup(enemy, world);
        break;
    default:
        break;
    }
    return std::nullopt;
}

} // namespace gd::game
