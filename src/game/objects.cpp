#include "game/objects.hpp"

#include "core/screen.hpp"

#include "game/collision.hpp"
#include "game/player.hpp"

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
[[nodiscard]] bool gone_too_far(const Object &object) {
    const int column = column_of(object) & 0xFF;
    if (!object.hidden) {
        return false;
    }
    return object.direction == 0 ? column >= 0x38 && column < 0x41
                                 : column >= 0xC0 && column < 0xC8;
}

void shuttle(Object &object, const assets::AssetPack &pack, const assets::Area &area, int camera) {
    switch (object.state) {
    case 0:
        prepare(object);
        set_off(object, 0);
        break;
    case 1:
        object.x += object.speed_x;
        if (gone_too_far(object) || wall_ahead(object, pack, area, camera)) {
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

// Follows the camera, which moved `shift` pixels to the left, and drops what went too far.
void scroll(Object &object, int shift) {
    bool gone = object.y < kTopRow || object.y >= kBottomRow;
    if (!gone) {
        object.x += shift * kSubpixels;
        const int column = column_of(object);
        object.hidden = column < kEdge || column >= kScreenWidth - kEdge;
        gone = column < -kMargin || column >= kScreenWidth + kMargin;
    }
    // A shuttle waiting to turn back stays.
    if (gone && !(object.type == ObjectType::Shuttle && object.state == 2)) {
        object.type = ObjectType::Removed;
    }
}

void update(Object &object, const assets::AssetPack &pack, const assets::Area &area, int camera,
            int shift) {
    if (object.cooldown > 0) {
        --object.cooldown;
    }
    switch (object.type) {
    case ObjectType::Bobbing:
        bob(object);
        break;
    case ObjectType::Shuttle:
        shuttle(object, pack, area, camera);
        break;
    case ObjectType::Timed:
        timed(object);
        break;
    case ObjectType::Removed:
        object.type = ObjectType::None;
        object.entry = 0;
        object.ridden = false;
        return;
    case ObjectType::None:
        return;
    }
    scroll(object, shift);
    advance_animation(object.animation, pack);
}

// Puts a record of the list in a free slot, unless it is in one already.
void appear(Objects &objects, const assets::Area &area, int index, int camera_column) {
    const assets::PlatformSpawn &spawn = area.platforms[static_cast<std::size_t>(index)];
    Object *free = nullptr;
    for (std::size_t i = kFirstPlatformSlot; i < kFirstPlatformSlot + kPlatformSlots; ++i) {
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
    free->x = ((spawn.x - camera_column) & 0xFF) * kSubpixels + (free->x & 0xFF);
    free->y = spawn.y;
    free->state = 0;
    free->hidden = false;
    start_animation(free->animation, AnimationId::Platform);
}

// Moves the window over the list along with the camera, one record a frame.
void follow_camera(Objects &objects, const assets::Area &area, int camera_column) {
    const int count = static_cast<int>(area.platforms.size());
    const auto column = [&area](int index) {
        return static_cast<int>(area.platforms[static_cast<std::size_t>(index)].x);
    };
    const int left = camera_column + kWindowLeft;
    const int right = camera_column + kWindowRight;
    if (camera_column > objects.camera) {
        if (objects.first < count && column(objects.first) < left) {
            ++objects.first;
        }
        if (objects.last < count && column(objects.last) <= right) {
            appear(objects, area, objects.last++, camera_column);
        }
    } else if (camera_column < objects.camera) {
        if (objects.last > 0 && column(objects.last - 1) > right) {
            --objects.last;
        }
        if (objects.first > 0 && column(objects.first - 1) >= left) {
            appear(objects, area, --objects.first, camera_column);
        }
    }
}

} // namespace

Objects load_objects(const assets::Area &area, int camera) {
    Objects objects;
    objects.camera = camera / kSubpixels;
    const int count = static_cast<int>(area.platforms.size());
    const auto before = [&](int index, int column) {
        return index < count && area.platforms[static_cast<std::size_t>(index)].x < column;
    };
    while (before(objects.first, objects.camera + kWindowLeft)) {
        ++objects.first;
    }
    objects.last = objects.first;
    while (before(objects.last, objects.camera + kWindowRight)) {
        appear(objects, area, objects.last++, objects.camera);
    }
    return objects;
}

void step_objects(Objects &objects, const assets::AssetPack &pack, const assets::Area &area,
                  int camera) {
    const int column = camera / kSubpixels;
    follow_camera(objects, area, column);
    // Like the original, what has just appeared is scrolled with the rest, though it was placed
    // by the camera of this frame.
    const int shift = objects.camera - column;
    for (Object &object : objects.slots) {
        update(object, pack, area, camera, shift);
    }
    objects.camera = column;
}

} // namespace gd::game
