#include "game/objects.hpp"

#include "core/screen.hpp"

#include "game/collision.hpp"
#include "game/enemies.hpp"
#include "game/player.hpp"

#include <algorithm>
#include <cstdlib>
#include <optional>

namespace gd::game {
namespace {

// A record appears while it is between these columns of the screen.
constexpr int kWindowLeft = 0x10;
constexpr int kWindowRight = 0xF0;

// Objects are dropped this far beyond the sides of the screen, or past these rows.
constexpr int kMargin = 64;
constexpr int kTopRow = 0x10;
constexpr int kBottomRow = 0xF0;
// Nearer to a side than this, they cannot be stood on.
constexpr int kEdge = 8;

constexpr int kPlatformSpeed = 0xC0;
constexpr int kSwing = 0x38;      // Rows from where a bobbing platform starts to its middle.
constexpr int kSwingDivisor = 3;  // Its acceleration is the distance from the middle over 2^3.
constexpr int kWallAhead = 0x10;  // Where a shuttle looks for a wall,
constexpr int kWallRows = -4;     // relative to its position.
constexpr int kTurnFrames = 0x10; // A shuttle stops this long before going back.
constexpr int kRunFrames = 0x40;  // A timed platform moves this long
constexpr int kRestFrames = 0x20; // and rests this long.

// Dwellers are looked for every this many frames, this far right of the camera's column,
constexpr int kDwellerPeriod = 0x20;
constexpr int kDwellerReach = 0x20 * 8;
constexpr int kPersonalSpace = 0x18; // and never appear this close to the player.
constexpr int kRetryDelay = 2;
// Intruders are looked for once the camera has gone this far one way.
constexpr int kScrollStep = 0x18;
constexpr int kListColumn = 8; // Enemy lists place things in steps of this width.
constexpr int kDeathFrames = 0x20;
constexpr int kLastDroppingType = 0x26; // Later types leave nothing.

[[nodiscard]] int column_of(const Object &object) {
    return object.x >> 8;
}

void set_off(Object &object, int direction) {
    object.direction = direction;
    object.speed_x = direction == 0 ? kPlatformSpeed : -kPlatformSpeed;
}

// What the behaviours do when they first run.
void prepare(Object &object) {
    object.base_y = object.y * kSubpixels + object.base_y % kSubpixels;
    object.speed_x = 0;
    object.speed_y = 0;
    object.cooldown = 0;
    object.ridden = false;
    object.unwritten = false;
    object.state = 1;
}

void bob(Object &object) {
    if (object.state == 0) {
        object.center_y = (object.y + kSwing) & 0xFF;
        prepare(object);
        return;
    }
    object.y = object.base_y / kSubpixels;
    object.base_y = (object.base_y + object.speed_y) & 0xFFFF;
    // Rounded towards minus infinity.
    object.speed_y -= (object.base_y / kSubpixels - object.center_y) >> kSwingDivisor;
}

[[nodiscard]] bool wall_ahead(const Object &object, const assets::AssetPack &pack,
                              const assets::Area &area, int camera) {
    const int ahead = object.direction == 0 ? kWallAhead : -kWallAhead;
    const int world = camera / kSubpixels + column_of(object) + ahead;
    return is_solid(cell_kind(pack, area, world, (object.y + kWallRows) & 0xFF));
}

// Off screen, a shuttle also turns a little beyond the side it is leaving.
[[nodiscard]] bool gone_too_far(const Object &object, View view) {
    const int at = column_of(object);
    const int column = at & 0xFF;
    // By the original's screen whatever is in sight, so that its way is the original's.
    if (at >= kEdge && at < kScreenWidth - kEdge) {
        return false;
    }
    // In a wide view it can appear beyond where the original turns it round: there it does at
    // once, instead of going off for good.
    if (view.wide()) {
        return object.direction == 0 ? at >= kScreenWidth + 0x38 : at < -0x38;
    }
    return object.direction == 0 ? column >= 0x38 && column < 0x41
                                 : column >= 0xC0 && column < 0xC8;
}

void shuttle(Object &object, const assets::AssetPack &pack, const assets::Area &area, int camera,
             View view) {
    switch (object.state) {
    case 0:
        prepare(object);
        set_off(object, 0);
        break;
    case 1:
        object.x += object.speed_x;
        if (gone_too_far(object, view) || wall_ahead(object, pack, area, camera)) {
            object.speed_x = 0;
            object.timer = kTurnFrames;
            object.state = 2;
        }
        break;
    default:
        if (--object.timer == 0) {
            set_off(object, object.direction ^ 1);
            object.state = 1;
        }
        break;
    }
}

void timed(Object &object) {
    switch (object.state) {
    case 0:
        prepare(object);
        object.timer = kRunFrames;
        set_off(object, 0);
        break;
    case 1:
        if (--object.timer == 0) {
            object.speed_x = 0;
            object.timer = kRestFrames;
            object.state = 2;
        } else {
            object.x += object.speed_x;
        }
        break;
    default:
        if (--object.timer == 0) {
            object.timer = kRunFrames;
            set_off(object, object.direction ^ 1);
            object.state = 1;
        }
        break;
    }
}

// Checks of the list before an enemy that left can come back.
[[nodiscard]] int return_delay(Clock clock) {
    return 5 + std::min((clock.random >> 2) & 3, 1);
}

// Empties a slot, keeping what the original keeps.
void free_slot(Object &object, int delay) {
    object.type = ObjectType::None;
    object.entry = 0;
    object.ridden = false;
    object.y = kBottomRow + 8;
    object.delay = delay;
    object.animation.sprite = 0;
}

// Follows the camera, which moved `shift` pixels to the left, and drops what went too far.
void scroll(Object &object, int shift, View view) {
    bool gone = object.y < kTopRow || object.y >= kBottomRow;
    if (!gone) {
        object.x += shift * kSubpixels;
        const int column = column_of(object);
        object.hidden = column < kEdge - view.before || column >= kScreenWidth - kEdge + view.after;
        gone = column < -kMargin - view.before ||
               column >= kScreenWidth + kMargin + view.after;
    }
    // A shuttle waiting to turn back stays.
    if (gone && !(object.type == ObjectType::Shuttle && object.state == 2)) {
        object.type = ObjectType::Removed;
    }
}

// A dead enemy leaves: every few deaths, a pick-up stays in its place.
void leave_body(Object &object, int &drop_countdown, Clock clock) {
    if (object.fall_limit <= kLastDroppingType) {
        drop_countdown = (drop_countdown - 1) & 0xFF;
        if (drop_countdown == 0) {
            drop_countdown = std::min(((clock.random >> 1) & 3) + 2, 3);
            object.type = ObjectType::Pickup;
            object.state = 0;
            object.flags = 0;
            return;
        }
    }
    object.type = ObjectType::Removed;
}

// What behaviours go by besides the objects.
struct Holdings {
    const Inventory &inventory;
    Progress &progress;
    int &drop_countdown;
    Sounds &sounds;
    bool blast;
};

// Updates one slot; an enemy may make another object, which is returned.
std::optional<Made> update(Object &object, std::size_t slot, const assets::AssetPack &pack,
                           const assets::Area &area, int camera, int shift, Clock clock,
                           Viewer player, std::span<const Object> everyone, Holdings holdings) {
    const View view = player.view;
    std::optional<Made> made;
    if (object.cooldown > 0) {
        --object.cooldown;
    }
    switch (object.type) {
    case ObjectType::Bobbing:
        bob(object);
        break;
    case ObjectType::Shuttle:
        shuttle(object, pack, area, camera, view);
        break;
    case ObjectType::Timed:
        timed(object);
        break;
    case ObjectType::Removed:
        free_slot(object, return_delay(clock));
        return made;
    case ObjectType::None:
        return made;
    case ObjectType::Dying:
        if (object.state == 0) {
            start_animation(object.animation, AnimationId::Dying);
            object.timer = kDeathFrames;
            object.state = 1;
        } else if (--object.timer == 0) {
            leave_body(object, holdings.drop_countdown, clock);
        }
        advance_animation(object.animation, pack);
        break;
    default: // The enemies.
        object.blink = 0;
        if (object.stun > 0) {
            // Stunned, an enemy does nothing else.
            object.blink = --object.stun == 0 ? 0 : ((object.stun + 1) >> 2) & 3;
            object.y_fraction = object.stun == 0 ? 0 : object.y_fraction;
        } else if (has_behaviour(object.type)) {
            made = step_enemy(object,
                              {slot, everyone, pack, area, camera / kSubpixels, player.x, player.y,
                               clock, holdings.inventory, holdings.progress, player.water, holdings.sounds,
                               holdings.blast, view});
        }
        break;
    }
    const bool burster = object.type == ObjectType::Burster && slot == kFirstDwellerSlot;
    scroll(object, shift, view);
    if (burster && object.type == ObjectType::Removed) {
        free_slot(object, 4 + (clock.random & 7));
        return made;
    }
    // A tongue has no picture until it comes out.
    if (!(object.concealed && object.type == ObjectType::Tongue)) {
        advance_animation(object.animation, pack);
    }
    return made;
}

// Puts a record of the list in a free slot, unless it is in one already.
void appear(Objects &objects, const assets::Area &area, int index, int camera_column, View view) {
    const assets::PlatformSpawn &spawn = area.platforms[static_cast<std::size_t>(index)];
    Object *free = nullptr;
    for (const std::size_t i : kPlatformSlotsWide) {
        if (i == 0 && !view.wide()) {
            continue;
        }
        Object &object = objects.slots[i];
        if (object.type == ObjectType::None) {
            free = free == nullptr ? &object : free;
        } else if (object.entry == index + 1) {
            return;
        }
    }
    if (free == nullptr) {
        return;
    }
    // The fractions and the cooldown of whatever was in the slot stay, as in the original.
    free->type = static_cast<ObjectType>(spawn.type);
    free->entry = static_cast<std::uint8_t>(index + 1);
    const int column = view.wide() ? spawn.x - camera_column : (spawn.x - camera_column) & 0xFF;
    free->x = column * kSubpixels + (free->x & 0xFF);
    free->y = spawn.y;
    free->state = 0;
    free->hidden = false;
    start_animation(free->animation, AnimationId::Platform);
}

// Moves the window over the list along with the camera, one record a frame.
void follow_camera(Objects &objects, const assets::Area &area, int camera, View view) {
    const int camera_column = camera / kSubpixels;
    const int count = static_cast<int>(area.platforms.size());
    const auto column = [&area](int index) {
        return static_cast<int>(area.platforms[static_cast<std::size_t>(index)].x);
    };
    const int left = camera_column + kWindowLeft - view.before;
    const int right = camera_column + kWindowRight + view.after;
    // Any movement counts, even one within a pixel.
    if (camera > objects.scroll) {
        if (objects.first < count && column(objects.first) < left) {
            ++objects.first;
        }
        if (objects.last < count && column(objects.last) <= right) {
            appear(objects, area, objects.last++, camera_column, view);
        }
    } else if (camera < objects.scroll) {
        if (objects.last > 0 && column(objects.last - 1) > right) {
            --objects.last;
        }
        if (objects.first > 0 && column(objects.first - 1) >= left) {
            appear(objects, area, --objects.first, camera_column, view);
        }
    }
}

// Puts an enemy in its slot. Its column on screen may be outside it.
void place_enemy(Object &object, const assets::AssetPack &pack, const assets::EnemySpawn &spawn,
                 int column, int camera) {
    // The fraction of the camera carries over, as in the original.
    const int fraction = -camera & 0xFF;
    // Hit points, speeds and the way it faces are not reset when a slot is reused.
    const Object before = object;
    object = {.type = static_cast<ObjectType>(spawn.type),
              .x = (column - (fraction != 0 ? 1 : 0)) * kSubpixels + fraction,
              .y = spawn.y,
              .speed_x = before.speed_x,
              .speed_y = before.speed_y,
              .direction = before.direction};
    if (spawn.type < pack.enemies.size()) {
        const assets::EnemyKind &kind = pack.enemies[spawn.type];
        if (has_behaviour(object.type)) {
            object.concealed = spawn.type == 0x18;
            // Nothing is set until its own first update.
            object.hit_points = before.hit_points;
            start_animation(object.animation, static_cast<AnimationId>(kind.animations.front()));
        } else {
            // A type whose behaviour is not written yet keeps its slot, marked and untouchable.
            object.concealed = true;
            object.unwritten = true;
            object.hit_points = kind.hit_points;
        }
    }
}

void look_for_dwellers(Objects &objects, const assets::AssetPack &pack, const assets::Area &area,
                       Viewer viewer) {
    const int camera = viewer.camera / kSubpixels;
    const int base = camera / kListColumn * kListColumn;
    // The lists are not quite in order: everything after the first record right of the camera
    // is looked at, up to one out of reach.
    // In a wide view, as far as is in sight on either side.
    const View view = viewer.view;
    const int from = base - view.before;
    const int reach = base + kDwellerReach + view.after;
    const auto first = std::find_if(area.dwellers.begin(), area.dwellers.end(),
                                    [from](const auto &spawn) { return spawn.x > from; });
    for (auto spawn = first; spawn != area.dwellers.end() && spawn->x <= reach; ++spawn) {
        Object &object = objects.slots[kFirstDwellerSlot + spawn->slot];
        if (object.type != ObjectType::None) {
            continue;
        }
        if (--object.delay < 0) {
            if (view.wide()) {
                place_enemy(object, pack, *spawn, spawn->x - camera, viewer.camera);
                object.hidden = column_of(object) < -view.before ||
                                column_of(object) >= kScreenWidth + view.after;
            } else {
                const int column = ((spawn->x & 0xFF) - (camera & 0xFF)) & 0xFF;
                place_enemy(object, pack, *spawn, column, viewer.camera);
                object.x &= 0xFFFF; // Never left of the screen: it wraps to the other side.
            }
        }
        // The original also checks a slot still waiting, where its last enemy was.
        const int column = view.wide() ? column_of(object) : column_of(object) & 0xFF;
        if (std::abs(viewer.x / kSubpixels - column) < kPersonalSpace &&
            std::abs(viewer.y / kSubpixels - object.y) < kPersonalSpace) {
            free_slot(object, kRetryDelay);
        }
    }
}

// The list column of a camera position, as the original computes it.
[[nodiscard]] int list_column(int camera) {
    return camera / kListColumn & 0xFF;
}

[[nodiscard]] int column_at(const assets::Area &area, int index) {
    const auto i = static_cast<std::size_t>(index);
    // Past the end, the original reads the list's terminator.
    return i < area.intruders.size() ? area.intruders[i].x / kListColumn : 0xFF;
}

// Turns the cursor round when the camera changes direction.
void turn_cursor(Objects &objects, const assets::Area &area, bool rightwards, View view) {
    if (objects.rightwards == rightwards) {
        return;
    }
    const int at = list_column(objects.checked_camera);
    const bool aligned = objects.checked_camera % kListColumn == 0;
    int index = objects.cursor;
    if (rightwards) {
        const int reach = 0x26 + view.after / kListColumn;
        const int target = at + reach > 0xFF ? 0xFE : at + reach;
        while (column_at(area, index) < target && index < 0x3F) {
            ++index;
        }
        if (column_at(area, index) == target && target != 0xFF && !aligned) {
            ++index;
        }
    } else {
        const int reach = 6 + view.before / kListColumn;
        const int target = std::max(at - reach, at >= reach ? 0 : 1);
        while (index >= 0 && column_at(area, index) > target) {
            --index;
        }
        if (index < 0) {
            return;
        }
        if (column_at(area, index) == target && target != 0 && !aligned) {
            --index;
        }
    }
    objects.cursor = index;
    objects.rightwards = rightwards;
}

void look_for_intruders(Objects &objects, const assets::AssetPack &pack, const assets::Area &area,
                        int camera_position, int shift, View view) {
    const int camera = camera_position / kSubpixels;
    objects.scrolled += shift;
    // Leftwards it takes a pixel more than rightwards.
    if (objects.scrolled >= -kScrollStep && objects.scrolled < kScrollStep) {
        return;
    }
    objects.scrolled = objects.scrolled > 0 ? kScrollStep : -kScrollStep;
    turn_cursor(objects, area, objects.scrolled < 0, view);
    objects.checked_camera = camera;
    const int index = objects.cursor;
    const int column = column_at(area, index);
    if (index < 0 || column == (objects.rightwards ? 0xFF : 0)) {
        return;
    }
    if (objects.rightwards) {
        // Up to the right edge of what is in sight.
        const int original = list_column(camera) + 0x20;
        const int reach = std::min(original + view.after / kListColumn, 0xFE);
        if (original > 0xFF || reach < column) {
            return;
        }
        ++objects.cursor;
    } else {
        if (list_column(std::max(camera - view.before, 0)) >= column) {
            return;
        }
        --objects.cursor;
    }
    if (static_cast<std::size_t>(index) >= area.intruders.size()) {
        return;
    }
    const assets::EnemySpawn &spawn = area.intruders[static_cast<std::size_t>(index)];
    Object &object = objects.slots[kFirstIntruderSlot + spawn.slot];
    if (object.type == ObjectType::None) {
        place_enemy(object, pack, spawn, spawn.x - camera, camera_position);
        object.hidden = column_of(object) < -view.before ||
                        column_of(object) >= kScreenWidth + view.after;
    }
}

// What an enemy makes goes to the last free one of the slots of intruders.
void place_made(Objects &objects, const Made &made) {
    if (made.slot != kAnySlot) {
        objects.slots[made.slot] = made.object;
        if (made.second) {
            objects.slots[made.second_slot] = *made.second;
        }
        return;
    }
    for (std::size_t slot = kSlots; slot-- > kFirstIntruderSlot;) {
        if (objects.slots[slot].type == ObjectType::None) {
            objects.slots[slot] = made.object;
            return;
        }
    }
}

} // namespace

View view_of(const assets::Area &area, int camera_column, int width) {
    if (width <= kScreenWidth) {
        return {};
    }
    const int first = area.first_screen * kScreenWidth;
    const int length = static_cast<int>(area.screens.size()) * kScreenWidth;
    const int left = length <= width
                         ? first - (width - length) / 2
                         : std::clamp(camera_column - (width - kScreenWidth) / 2, first,
                                      first + length - width);
    const int before = std::clamp(camera_column - left, 0, width - kScreenWidth);
    return {before, width - kScreenWidth - before};
}

void refit_platforms(Objects &objects, const assets::Area &area, int camera, View view) {
    const int column = camera / kSubpixels;
    const int left = column + kWindowLeft - view.before;
    const int right = column + kWindowRight + view.after;
    const int count = static_cast<int>(area.platforms.size());
    const auto left_of = [&](int index, int limit) {
        return index < count && area.platforms[static_cast<std::size_t>(index)].x < limit;
    };
    objects.first = 0;
    while (left_of(objects.first, left)) {
        ++objects.first;
    }
    objects.last = objects.first;
    while (left_of(objects.last, right)) {
        appear(objects, area, objects.last++, column, view);
    }
}

Objects load_objects(const assets::Area &area, int camera, Clock clock, const Objects &before,
                     View view) {
    Objects objects;
    objects.camera = camera / kSubpixels;
    objects.scroll = camera;
    // The slots of the player's weapons are not cleared: they keep their fractions and speeds.
    objects.shots = before.shots;
    objects.arms = before.arms;
    objects.sounds = before.sounds;
    for (auto *slots : {&objects.shots, &objects.arms}) {
        for (Arm &arm : *slots) {
            arm.type = 0;
            arm.removed = false;
        }
    }
    for (const std::size_t i : kPlatformSlotsWide) {
        objects.slots[i].x = before.slots[i].x & 0xFF;
        // So does the fraction of the row a bobbing platform was taking.
        objects.slots[i].base_y = before.slots[i].base_y;
    }
    for (Object &object : objects.slots) {
        object.delay = return_delay(clock);
        object.y = kBottomRow + 8;
    }
    // Where to start reading the intruders: just left of the screen.
    objects.scrolled = 0x41;
    objects.checked_camera = std::max(objects.camera - kScrollStep, 0);
    const int start = std::max(list_column(objects.checked_camera) - 3, 0);
    while (column_at(area, objects.cursor) < start) {
        ++objects.cursor;
    }
    objects.cursor = std::max(objects.cursor - 1, 0);
    refit_platforms(objects, area, camera, view);
    return objects;
}

void step_objects(Objects &objects, const assets::AssetPack &pack, const assets::Area &area,
                  Viewer viewer, Clock clock, const Inventory &inventory, Progress &progress) {
    const int camera = viewer.camera;
    const int column = camera / kSubpixels;
    follow_camera(objects, area, camera, viewer.view);
    // Like the original, what has just appeared is scrolled with the rest, though it was placed
    // by the camera of this frame.
    const int shift = objects.camera - column;
    if (clock.frame % kDwellerPeriod == 0) {
        look_for_dwellers(objects, pack, area, viewer);
    }
    look_for_intruders(objects, pack, area, camera, shift, viewer.view);
    // Read before any enemy acts: they do not move the weapons.
    const bool blast = std::ranges::any_of(objects.arms, [](const Arm &arm) {
        return arm.type == Arm::kBomb && arm.state == 2;
    });
    for (std::size_t slot = 0; slot < objects.slots.size(); ++slot) {
        if (const auto made =
                update(objects.slots[slot], slot, pack, area, camera, shift, clock,
                       {camera, viewer.x / kSubpixels, viewer.y / kSubpixels, viewer.water,
                        viewer.view},
                       objects.slots,
                       {inventory, progress, objects.drop_countdown, objects.sounds, blast})) {
            place_made(objects, *made);
        }
    }
    objects.camera = column;
    objects.scroll = camera;
}

} // namespace gd::game
