#pragma once

#include "assets/asset_pack.hpp"
#include "game/animation.hpp"
#include "game/inventory.hpp"
#include "game/sounds.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

// The things that move in an area, in fixed slots updated in order, as in the original
// (decision 18). The platforms move; the enemies appear, leave, hurt and die, but do not act yet.
namespace gd::game {

inline constexpr std::size_t kSlots = 16; // Slot 0 stands for the player and stays empty in 4:3.
inline constexpr std::size_t kFirstPlatformSlot = 5;
inline constexpr std::size_t kPlatformSlots = 3;
// A wide view can have a fourth platform in sight, which takes slot 0.
inline constexpr std::array<std::size_t, kPlatformSlots + 1> kPlatformSlotsWide{5, 6, 7, 0};
inline constexpr std::size_t kFirstDwellerSlot = 8;
inline constexpr std::size_t kFirstIntruderSlot = 12;

// The original's numbers. Those below Bobbing are enemies.
enum class ObjectType : std::uint8_t {
    None = 0,
    Bobbing = 0x38, // A platform swinging up and down.
    Shuttle = 0x39, // Goes to and fro between walls or the edges of the screen.
    Timed = 0x3A,   // Goes to and fro for a fixed time, with pauses.
    Burster = 0x15, // An enemy with its own delay before coming back.
    Dying = 0x40,   // An enemy with no hit points left.
    Removed = 0x41, // Frees its slot on the next update.
    Thief = 0x1A,   // Takes something from the player instead of hurting.
    Lance = 0x2A,   // Held by an enemy of type 28 or 36.
    Trap = 0x17,    // Drops on the player.
    Lurker = 0x18,  // Lies unseen.
    Tongue = 0x2D,  // Of an enemy of type 32.
    Pickup = 0x37,  // What a dead enemy may leave.
};

// Positions and speeds are 8.8 fixed point pixels.
struct Object {
    ObjectType type = ObjectType::None;
    std::uint8_t state = 0; // Of its behaviour.
    std::uint8_t entry = 0; // Which record of the area's list it is, counted from 1.
    int x = 0;              // On screen; may be outside it.
    int y = 0;              // Row on screen, whole pixels.
    int base_y = 0;         // The row it will take on the next update, with its fraction.
    int center_y = 0;       // Around which it swings.
    int speed_x = 0;        // Positive to the right.
    int speed_y = 0;        // Positive downwards.
    int timer = 0;
    int direction = 0; // 0 right, 1 left.
    int cooldown = 0;  // Frames during which it cannot be landed on.
    bool ridden = false;
    bool hidden = false;    // At the edge of the screen or beyond: cannot be stood on.
    bool concealed = false; // Not drawn, though it is there.
    bool unwritten = false; // Of a type whose behaviour is missing: drawn as a marker.
    std::uint8_t flags = 0; // Of an enemy, as in its type's table.
    int hit_points = 0;
    int y_fraction = 0;  // Of the row, 0-255.
    int gravity = 0;     // Added to the vertical speed each frame.
    int fall_limit = 0;  // The most it can fall, in rows: the fraction is `timer`.
    int aux = 0;         // What a behaviour keeps for itself,
    int shot = 0;        // and another thing,
    int phase = 0;       // and a third,
    int mark = 0;        // and a fourth.
    int stun = 0;        // Frames left of the flash of an enemy that was hit.
    int blink = 0;       // Changes the colours of its sprite.
    std::uint8_t struck = 0; // Weapon slots 1-3 (bits 0-2) still on it since they last hurt.
    int delay = 0;       // Checks of the list left before an enemy comes back to this slot.
    AnimationState animation{};

    friend bool operator==(const Object &, const Object &) = default;
};

// Something the player has thrown: a slingshot's shot or the boomerang (the original's slots 1
// and 2; the yo-yo uses slot 1 too), a bomb or a flame (slots 3 and 4). A slot keeps the fractions
// of its position and its speed from one use to the next.
struct Arm {
    static constexpr std::uint8_t kShot = 2;
    static constexpr std::uint8_t kBoomerang = 3;
    static constexpr std::uint8_t kBomb = 5;
    static constexpr std::uint8_t kFire = 6;
    std::uint8_t type = 0; // 0: the slot is free.
    bool removed = false;  // Freed on the next update.
    std::uint8_t state = 0;
    int x = 0;       // 8.8, on screen.
    int y = 0;       // 8.8.
    int speed_x = 0; // 8.8, to the right of where it faces.
    int speed_y = 0; // 8.8, positive upwards.
    int timer = 0;
    bool left = false;
    bool up = false; // Of the boomerang, which way speed_y takes it,
    int drag = 0;    // and what its speeds lose on each frame.
    int lift = 0;
    std::uint8_t flags = 0;
    AnimationState animation{};

    friend bool operator==(const Arm &, const Arm &) = default;
};

// The yo-yo, thrown and drawn back by itself (see game/yoyo.hpp).
struct Yoyo {
    enum class Stage : std::uint8_t { Gone, Out, Held, Back, Removed };
    Stage stage = Stage::Gone;
    int x = 0; // Column and row on screen, whole pixels.
    int y = 0;
    int timer = 0;
    bool facing_left = false;
    AnimationState animation{};

    [[nodiscard]] bool flying() const { return stage != Stage::Gone && stage != Stage::Removed; }

    friend bool operator==(const Yoyo &, const Yoyo &) = default;
};

// A column of the cave ceiling that comes down by itself (layer 1, areas 5 and 6). Two are kept,
// by the parity of their place in the list; the timer only runs while one is on screen.
struct FallingColumn {
    int entry = 0; // Which of the area's, as an offset in the original's list.
    int timer = 0;

    friend bool operator==(const FallingColumn &, const FallingColumn &) = default;
};

struct Objects {
    Yoyo yoyo{};
    std::array<Arm, 2> shots{}; // Slingshot and boomerang: slot 1 is shared with the yo-yo.
    std::array<Arm, 2> arms{};  // Bombs and flames.
    // Locked doors that have been opened since the area was loaded, by their flag.
    std::array<bool, assets::kDoorFlags> opened{};
    std::array<FallingColumn, 2> falling{};
    // What else the original had to send to its video chip while the columns took their turn.
    int columns_camera = 0; // Camera and player of the last frame the player lived, in
    int columns_x = 0;      // subpixels,
    int columns_speed = 0;  // its speed,
    int columns_scroll = 0; // and the way the view was going then: -1, 0 or 1.
    // The status bar's figures: energy, keys and the ammunition. Unknown at first.
    std::array<int, 5> columns_figures{-1, -1, -1, -1, -1};
    bool crushing = false;         // The player was under one at the end of the last frame.
    int drop_countdown = 3;        // Deaths left before one leaves a pick-up.
    std::array<Object, kSlots> slots{};
    int first = 0;  // Records of the area's list around the camera: from `first`
    int last = 0;   // up to, not including, `last`.
    int camera = 0; // World column of the screen's left edge at the last update, whole pixels,
    int scroll = 0; // and the same in 8.8.
    // Where the list of intruders is being read.
    int scrolled = 0;        // How far the camera has gone, up to a limit either way.
    int cursor = 0;          // Next record,
    bool rightwards = false; // and the way it is being read.
    int checked_camera = 0;  // Camera column when last read.
    Sounds sounds{};         // Made by what goes on in the area, until the game takes them.

    friend bool operator==(const Objects &, const Objects &) = default;
};

// The original's frame counter and random number, which some behaviours use. The random number
// comes from the idle time of its processor, so ours cannot be the same.
struct Clock {
    std::uint8_t frame = 0;
    std::uint8_t random = 0;
};

// What is in sight beyond the sides of the original's screen, in widescreen: columns to the left
// of it and to the right. Nothing of it in 4:3, where the game goes as the original.
struct View {
    int before = 0;
    int after = 0;
    [[nodiscard]] bool wide() const { return before != 0 || after != 0; }
};

// The view of an image of this width, with the camera at this world column: it stays within the
// area, and an area narrower than the image is in its middle.
[[nodiscard]] View view_of(const assets::Area &area, int camera_column, int width);

// The objects of an area just loaded, with the camera (8.8) where it is. Coming from another
// area, the platform slots keep the fractions of their positions, as in the original.
[[nodiscard]] Objects load_objects(const assets::Area &area, int camera, Clock clock = {},
                                   const Objects &before = {}, View view = {});

// After the width of the view has changed: the platforms now in it are brought in.
void refit_platforms(Objects &objects, const assets::Area &area, int camera, View view);

// Advances one frame, after the player: camera is 8.8, the player's position on screen too.
struct Viewer {
    int camera = 0;
    int x = 0;
    int y = 0;
    bool water = false;
    View view{};
};
void step_objects(Objects &objects, const assets::AssetPack &pack, const assets::Area &area,
                  Viewer viewer, Clock clock, const Inventory &inventory, Progress &progress);

} // namespace gd::game
