#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

// Internal resource format: what the importer writes and the game reads. Layout (little-endian):
//   "GDAP", u32 version, 20-byte source hash, u32 section count,
//   section table of {4-byte tag, u32 offset, u32 size}, then the sections.
//   GFXS: u16 sets; per set u16 patches; per patch u16 first tile, u16 tiles, 64 bytes per tile.
//   PALS: u16 palettes; per palette u8 id, u8 colour count, colours.
//   THEM: u16 themes; per theme u8 graphics set, 4 palette ids, 3 collision limits,
//         u16 blocks, then per block u8 attribute and 16 tiles.
//   AREA: u16 areas; per area u8 layer, u8 index, u8 first screen, u16 screens, then per screen
//         u8 theme and 48 block ids. Then the platforms, two lists of enemies, and u8 restarts,
//         per restart u8 page, u16 column, u8 row.
//   SPRT: u16 sprites; per sprite u8 id, u8 pieces, per piece i8 x, i8 y, u16 tile,
//         u8 attributes. Then u16 animations; per animation u8 id, u8 duration, u8 holds,
//         u8 poses, sprite ids.
//   ROOM: the first-person rooms. u16 screen bytes, the screen. u16 blocks, as in THEM. u16
//         views; per view u8 character, u8 dark, u8 has item, u8 item, u8 item sprite,
//         u8 occupant sprite, u8 greeting, u8 greeting once taken, u8 flags, u8 target x,
//         u8 target y, u8 ladder, u8 unlocked item, u8 unlock message, 16 block ids, u8 exits, per exit u8 direction,
//         u8 kind, u8 character or layer, u8 area, u8 column, u8 row. u16 rooms; per room u8
//         graphics set, u8 palette id, u8 character, u8 faces viewer. u16 doors; per door u8 layer,
//         u8 area, u16 x, u8 y, u8 room, u8 lock, u8 flag. u16 messages; per message u16 bytes,
//         then the bytes. Per room, at its entry: u8 hint message. u8 patches; 2 block ids each.
//         u8 labels; per label u8 column, u8 row, u8 length, tiles. u8 length, digit tiles.
//   PICT: still screens (title, menu). u16 pictures; per picture u8 id, u8 sets, the set ids in
//         the order they are loaded, 32 colours (background, then sprites), 1024 bytes of screen,
//         u8 rows of pixels it is shifted down by.
//   STRY: 8 rows of 17 password marks. u8 pages; per page a stamp that clears it, u8 lines, per
//         line u16 cell, u8 flags (1 password, 2 clears), u8 length, tiles. Then two lists of
//         talk stamps, each u8 stamps. A stamp is u16 cells; per cell u16 offset, u8 value. u8 door
//         steps, 2 block ids each; u8 twinkles, per twinkle u8 delay, twice u8 sprite, x, y.
//   CEIL: u8 blocks, per block 16 tiles and u8 attribute; u8 steps, per step u8 block, u8 row.
//   DEMO: u8 demos, per demo 16 setup bytes, u16 presses, per press u8 buttons, u8 frames.
//   SOUN: u16 base address, u16 bytes, the bytes, 12 u16 note periods, then the tunes of
//         themes, the views of the second room tune and the hit sounds, each u8 count and bytes.
namespace gd::assets {

inline constexpr std::uint32_t kFormatVersion = 26;
inline constexpr const char *kPackFileName = "goondocks.assets";
inline constexpr int kTilePixels = 8 * 8;
inline constexpr int kTileCount = 512;    // Two pattern tables of 256 tiles.
inline constexpr int kColorValues = 4;    // A tile pixel selects one of four colours.
inline constexpr int kMasterColors = 64;  // Size of the NES master palette.
inline constexpr int kLayers = 4;         // Independent sets of areas in the world.
inline constexpr int kBlockTiles = 4;     // A block is 4x4 tiles.
inline constexpr int kScreenColumns = 8;  // Blocks across a screen.
inline constexpr int kScreenRows = 6;     // Block rows of the playfield.
inline constexpr int kViewBlocks = 4 * 4; // A first-person view is this many blocks, row by row.
inline constexpr int kDirections = 4;
// A whole screen of tile ids, followed by its attribute table.
inline constexpr std::size_t kStaticScreenBytes = 1024;
inline constexpr std::size_t kPictureColors = 32;

using Tile = std::array<std::uint8_t, kTilePixels>; // Row by row, values below kColorValues.
using SourceHash = std::array<std::uint8_t, 20>;

// Consecutive tiles replaced when a graphics set is loaded.
struct TilePatch {
    std::uint16_t first_tile = 0;
    std::vector<Tile> tiles;

    friend bool operator==(const TilePatch &, const TilePatch &) = default;
};

// Sets accumulate: each one overwrites part of the tiles left by those loaded before it.
struct GraphicsSet {
    std::vector<TilePatch> patches;

    friend bool operator==(const GraphicsSet &, const GraphicsSet &) = default;
};

struct Palette {
    std::uint8_t id = 0;              // Identifier used by the original game.
    std::vector<std::uint8_t> colors; // 16 (background) or 32 (background and sprites) indices.

    friend bool operator==(const Palette &, const Palette &) = default;
};

// The building unit of rooms.
struct Block {
    std::uint8_t attribute = 0; // Two bits of palette number per 2x2 quadrant: TL, TR, BL, BR.
    std::array<std::uint8_t, kBlockTiles * kBlockTiles> tiles{}; // Row by row.

    friend bool operator==(const Block &, const Block &) = default;
};

struct Theme {
    std::uint8_t graphics_set = 0;
    std::array<std::uint8_t, kLayers> palette_ids{}; // One per layer.
    // First tile number of the ladder, solid and second solid ranges; lower tiles are empty.
    std::array<std::uint8_t, 3> collision_limits{};
    std::vector<Block> blocks;

    friend bool operator==(const Theme &, const Theme &) = default;
};

struct Screen {
    std::uint8_t theme = 0;
    std::array<std::uint8_t, kScreenColumns * kScreenRows> blocks{}; // Ids in the theme.

    friend bool operator==(const Screen &, const Screen &) = default;
};

// The kinds of moving platform, by the original's numbers.
inline constexpr std::uint8_t kFirstPlatformType = 0x38;
inline constexpr std::uint8_t kLastPlatformType = 0x3A;

// A moving platform that appears when its place comes into view.
struct PlatformSpawn {
    std::uint16_t x = 0;   // World column.
    std::uint8_t y = 0;    // Screen row.
    std::uint8_t type = 0; // kFirstPlatformType to kLastPlatformType.

    friend bool operator==(const PlatformSpawn &, const PlatformSpawn &) = default;
};

inline constexpr std::uint8_t kLastEnemyType = 0x37;
inline constexpr std::uint8_t kEnemySlots = 4; // Per list.

// A record of one of an area's two enemy lists.
struct EnemySpawn {
    std::uint16_t x = 0;   // World column.
    std::uint8_t y = 0;    // Screen row.
    std::uint8_t type = 0; // 0 in the records that only pad a list.
    std::uint8_t slot = 0; // Which of the list's slots it takes.
    std::uint8_t parameter = 0;

    friend bool operator==(const EnemySpawn &, const EnemySpawn &) = default;
};

// Half the width and height of what can be touched, in pixels.
struct HitBox {
    std::uint8_t x = 0;
    std::uint8_t y = 0;

    friend bool operator==(const HitBox &, const HitBox &) = default;
};

inline constexpr std::uint8_t kHarmful = 0x10; // Flag of an enemy that hurts on contact.

// What a type of enemy starts with.
struct EnemyKind {
    std::vector<std::uint8_t> animations; // Of its states, by index.
    std::uint8_t flags = 0;
    std::uint8_t damage = 0; // Energy taken from the player.
    std::uint8_t hit_points = 0;
    std::uint8_t fire_damage = 0; // Taken from a burning flame,
    std::uint8_t bomb_damage = 0; // and from a bomb that goes off.
    HitBox box{};
    HitBox reach{};          // How far from its position it looks for ground and walls.
    std::uint16_t speed = 0; // 8.8, of the walking or flying it does.

    friend bool operator==(const EnemyKind &, const EnemyKind &) = default;
};

// Where the yo-yo is from the player, ahead of them and down, on each pose.
struct Offset {
    std::uint8_t x = 0;
    std::uint8_t y = 0;

    friend bool operator==(const Offset &, const Offset &) = default;
};

inline constexpr std::size_t kYoyoPoses = 6;
// Going out and coming back, standing; then the same two while crouching.
using YoyoPaths = std::array<std::array<Offset, kYoyoPoses>, 4>;

// Where a player who lost a life in an area comes back, from the pages of the world before this
// one.
struct Restart {
    std::uint8_t page = 0;    // World column / 256.
    std::uint16_t column = 0; // World column.
    std::uint8_t row = 0;

    friend bool operator==(const Restart &, const Restart &) = default;
};

// A horizontal strip of screens.
struct Area {
    std::uint8_t layer = 0;
    std::uint8_t index = 0;
    std::uint8_t first_screen = 0; // Position of the first screen in the world.
    std::vector<Screen> screens;
    std::vector<PlatformSpawn> platforms{}; // In order of column.
    std::vector<EnemySpawn> dwellers{};     // Enemies that come back while their place is in view,
    std::vector<EnemySpawn> intruders{};    // and those that enter as the screen scrolls.
    std::vector<Restart> restarts{};        // In order of page.

    friend bool operator==(const Area &, const Area &) = default;
};

// One 8x16 piece of a sprite: the tile and the one that follows it, top and bottom.
struct SpritePiece {
    std::int8_t x = 0; // Offset from the reference point of a sprite facing right.
    std::int8_t y = 0;
    std::uint16_t tile = 0;
    std::uint8_t attributes = 0; // Bits 0-1 sprite palette, 6 and 7 mirror across and down.

    friend bool operator==(const SpritePiece &, const SpritePiece &) = default;
};

struct Sprite {
    std::uint8_t id = 0; // Identifier used by the original game.
    std::vector<SpritePiece> pieces;

    friend bool operator==(const Sprite &, const Sprite &) = default;
};

struct Animation {
    std::uint8_t id = 0;       // Identifier used by the original game.
    std::uint8_t duration = 0; // Each pose lasts this many frames, plus one.
    bool holds = false;        // Stays on the first pose.
    std::vector<std::uint8_t> sprites;

    friend bool operator==(const Animation &, const Animation &) = default;
};

inline constexpr std::uint8_t kOpenDoor = 0;
inline constexpr std::uint8_t kBombDoor = 2; // Opened by a bomb going off next to it,
inline constexpr std::uint8_t kFireDoor = 3; // or by a flame: no door of the game asks for one.
inline constexpr int kDoorFlags = 4;

// Where a door stands in an area, and the first-person room behind it.
struct Door {
    std::uint8_t layer = 0;
    std::uint8_t area = 0; // Area number in the layer.
    std::uint16_t x = 0;   // Left edge, in world pixels.
    std::uint8_t y = 0;    // Top, in screen pixels.
    std::uint8_t room = 0;
    std::uint8_t lock = 0; // kOpenDoor, or what has to open it first,
    std::uint8_t flag = 0; // and which of the area's flags remembers that it did.

    friend bool operator==(const Door &, const Door &) = default;
};

enum class Direction : std::uint8_t { Right, Left, Down, Up };

// What the original asks for before a way can be taken. The game asks for nothing yet.
enum class Opening : std::uint8_t {
    Always,
    Hidden, // A way up that has to be uncovered.
    Pool,   // Water in the floor, entered with the diving suit.
};

// A way out of a first-person view: to another view of the same room, or back to the world.
struct Exit {
    Direction direction = Direction::Right;
    bool inner = false;
    std::uint8_t target = 0; // The character of the next view, or the layer.
    std::uint8_t area = 0;   // The rest is for the world only: area number in the layer,
    std::uint8_t column = 0; // world column in steps of 16 pixels,
    std::uint8_t row = 0;    // and screen row of the player.
    Opening opening = Opening::Always;

    friend bool operator==(const Exit &, const Exit &) = default;
};

inline constexpr std::uint8_t kNoMessage = 0xFF;
inline constexpr std::uint8_t kNoItem = 0xFF;
// RoomView::flags.
inline constexpr std::uint8_t kFlagHidden = 0x40;   // Hitting shows something,
inline constexpr std::uint8_t kFlagHammer = 0x20;   // only with the hammer.
inline constexpr std::uint8_t kFlagSecret = 0x08;   // A secret not yet found,
inline constexpr std::uint8_t kFlagGlasses = 0x04;  // that the glasses see.
inline constexpr std::uint8_t kSecretKind = 0x03;   // 0 something locked, else a way up.
inline constexpr std::uint8_t kLadderNone = 0;
inline constexpr std::uint8_t kLadderHigh = 1;
inline constexpr std::uint8_t kLadderLow = 2;

// What a room contains, named after its occupant in the original.
struct RoomView {
    std::uint8_t character = 0;
    bool dark = false;
    bool has_item = false; // Something is here to be taken,
    std::uint8_t item = 0; // by the original's number,
    std::uint8_t item_sprite = 0; // and how it looks (0: not to be seen).
    std::uint8_t occupant_sprite = 0;      // Who is here (0: nobody).
    std::uint8_t greeting = kNoMessage;    // What they say as the player comes in,
    std::uint8_t farewell = kNoMessage;    // or once their gift has been taken.
    std::uint8_t flags = 0;                // What hitting and the tools find here (kFlag...).
    std::uint8_t target_x = 0;             // Where to hit, the corner of a 16 pixel square.
    std::uint8_t target_y = 0;
    std::uint8_t ladder = 0;                    // Where a ladder can go (kLadder...).
    std::uint8_t unlocked_item = kNoItem;       // Behind a lock, for a key.
    std::uint8_t unlock_message = kNoMessage;   // Said on using the key here.
    std::array<std::uint8_t, kViewBlocks> blocks{};
    std::vector<Exit> exits{};

    friend bool operator==(const RoomView &, const RoomView &) = default;
};

struct Room {
    std::uint8_t graphics_set = 0;
    std::uint8_t palette_id = 0;
    std::uint8_t character = 0;
    bool faces_viewer = false; // The player is seen from the front there, not from behind.
    std::uint8_t hint = kNoMessage; // What the transceiver hears there.

    friend bool operator==(const Room &, const Room &) = default;
};

inline constexpr std::uint8_t kNewLine = 0xFE;
inline constexpr std::uint8_t kNewPage = 0xFD;

// Words written on the room screen, in tiles.
struct Label {
    std::uint8_t column = 0;
    std::uint8_t row = 0;
    std::vector<std::uint8_t> tiles;

    friend bool operator==(const Label &, const Label &) = default;
};

inline constexpr std::size_t kToolLabels = 7; // Candle, hammer, ladder, key, glasses,
                                              // transceiver, diving suit.

struct Interiors {
    std::vector<std::uint8_t> screen; // What surrounds the view: kStaticScreenBytes, or none.
    std::vector<Block> blocks;
    std::vector<RoomView> views;
    std::vector<Room> rooms;
    std::vector<Door> doors;
    // Of the rooms: tiles of the room's graphics, with kNewLine and kNewPage among them.
    std::vector<std::vector<std::uint8_t>> messages;
    std::vector<std::array<std::uint8_t, 2>> patches; // Two blocks drawn over a view.
    std::vector<Label> labels;                        // Names of the tools, or none.
    std::vector<std::uint8_t> digits;                 // Tiles for a count of keys.

    friend bool operator==(const Interiors &, const Interiors &) = default;
};

// The still screens of the original's title, copyright page and menu.
inline constexpr std::uint8_t kTitlePicture = 0;
inline constexpr std::uint8_t kCopyrightPicture = 1;
inline constexpr std::uint8_t kStartPicture = 11; // "GAME START", on black.
inline constexpr std::uint8_t kMenuPicture = 2;
inline constexpr std::uint8_t kMenuBlinkPicture = 3; // The menu while START is blanked.

struct Picture {
    std::uint8_t id = 0;
    std::vector<std::uint8_t> sets;   // Graphics sets, loaded in this order over empty tiles.
    std::vector<std::uint8_t> colors; // 32 indices: background palettes, then sprite palettes.
    std::vector<std::uint8_t> screen; // kStaticScreenBytes: tile ids, then attributes.
    std::uint8_t drop = 0;            // Rows of pixels it is scrolled down by.

    friend bool operator==(const Picture &, const Picture &) = default;
};

inline constexpr std::uint8_t kPausePicture = 4;

// A few cells of a still screen written over it: tile ids, or attribute bytes past them.
struct Cell {
    std::uint16_t offset = 0;
    std::uint8_t value = 0;

    friend bool operator==(const Cell &, const Cell &) = default;
};
using Stamp = std::vector<Cell>;

// The stamps of the pause screen, by their first index and number.
inline constexpr std::size_t kStampWeapons = 0;      // 3: yo-yo, slingshot, boomerang.
inline constexpr std::size_t kStampSubWeapons = 3;   // 2: bombs, fire.
inline constexpr std::size_t kStampTools = 5;        // 6: diving suit ... hammer.
inline constexpr std::size_t kStampEquipment = 11;   // 4: three pieces and the candle.
inline constexpr std::size_t kStampShoes = 15;       // 3.
inline constexpr std::size_t kStampGoonies = 18;     // 6 rescued.
inline constexpr std::size_t kStampCurrent = 24;     // 9 in use: weapons, sub-weapons, shoes, suit.
inline constexpr std::size_t kStampFront = 33;       // The map's two sides: their names,
inline constexpr std::size_t kStampBack = 34;
inline constexpr std::size_t kStampFrontMap = 35;    // their squares,
inline constexpr std::size_t kStampBackMap = 36;
inline constexpr std::size_t kStampLocated = 37;     // and 6 Goonies still to be freed.
inline constexpr std::size_t kPauseStamps = 43;
inline constexpr std::size_t kPauseCursors = 8;

struct PauseScreen {
    std::vector<Stamp> stamps;              // kPauseStamps, or none.
    std::vector<std::uint16_t> spots;       // Per area number: where the player is on the map.
    std::vector<std::array<std::uint8_t, 2>> cursors; // x and y of the pointer, by choice.

    friend bool operator==(const PauseScreen &, const PauseScreen &) = default;
};

// Still screens shown after the title and at the end.
inline constexpr std::uint8_t kPasswordPicture = 5; // Entering a password.
inline constexpr std::uint8_t kGameOverPicture = 6;
inline constexpr std::uint8_t kEndingPicture = 7;
inline constexpr std::uint8_t kLastPicture = 8; // The words that stay after the ending.

// A move of Annie's in the finale: two sprites, and how long they stay.
struct TwinkleSprite {
    std::uint8_t id = 0;
    std::uint8_t x = 0;
    std::uint8_t y = 0;

    friend bool operator==(const TwinkleSprite &, const TwinkleSprite &) = default;
};

struct Twinkle {
    std::uint8_t delay = 0;
    std::array<TwinkleSprite, 2> sprites{};

    friend bool operator==(const Twinkle &, const Twinkle &) = default;
};

struct Finale {
    // The pairs of blocks that open the doors, step by step: upper, lower, upper, lower.
    std::vector<std::array<std::uint8_t, 2>> doors;
    std::vector<Twinkle> twinkles;

    friend bool operator==(const Finale &, const Finale &) = default;
};
inline constexpr std::size_t kDoorSteps = 4;
inline constexpr std::uint8_t kFinaleView = 0x50; // The character Annie is seen as.

// A line of a typed page: where on the screen it starts and its tiles.
struct PageLine {
    std::uint16_t cell = 0;
    std::vector<std::uint8_t> text;
    bool password = false; // The password is typed here, instead of a text.
    bool clears = false;   // The text of the page is wiped when the line is done.

    friend bool operator==(const PageLine &, const PageLine &) = default;
};

struct Page {
    std::vector<PageLine> lines;
    Stamp clear; // What wipes the text.

    friend bool operator==(const Page &, const Page &) = default;
};

// The typed pages, by the original's number.
inline constexpr std::size_t kIntroPage = 0; // The threat on the television.
inline constexpr std::size_t kEndingPage = 1;
inline constexpr std::size_t kQuestionPage = 2; // Try it again?
inline constexpr std::size_t kPasswordPage = 3;
inline constexpr std::size_t kLuckPage = 4;
inline constexpr std::size_t kPages = 5;

// Who talks while a page is typed, on two of the screens: the mouth at a letter, the mouth in a
// pause, and four looks of the eyes.
inline constexpr std::size_t kTalkStamps = 6;

// For each of the eight seeds, which of the password's symbols are marked (game/password).
inline constexpr std::size_t kPasswordPlaces = 17;
using PasswordMarks = std::array<std::array<std::uint8_t, kPasswordPlaces>, 8>;

struct Story {
    PasswordMarks password_marks{};
    std::vector<Page> pages;          // kPages, or none.
    std::vector<Stamp> fratelli_talk; // kTalkStamps, or none.
    std::vector<Stamp> narrator_talk;
    Finale finale;

    friend bool operator==(const Story &, const Story &) = default;
};

// What the sound driver plays: a part of the ROM as it is, since its pointers are addresses in
// it, and the periods of the twelve notes.
struct SoundData {
    std::uint16_t base = 0;          // Address of the first byte: the table of sounds.
    std::vector<std::uint8_t> bytes; // The table, three bytes a sound, then their data.
    std::array<std::uint16_t, 12> periods{};
    // What the game chooses by: the tune of each theme, the views with the second of the rooms'
    // two tunes, and what each type of enemy sounds like when hit.
    std::vector<std::uint8_t> theme_music;
    std::vector<std::uint8_t> second_tune_views;
    std::vector<std::uint8_t> hit_sounds;

    friend bool operator==(const SoundData &, const SoundData &) = default;
};

// The cave ceilings that come down: what is painted over the background on each frame of a fall.
inline constexpr std::size_t kFallBlockTiles = 16;

struct FallBlock {
    std::array<std::uint8_t, kFallBlockTiles> tiles{}; // 4x4, row by row.
    std::uint8_t attribute = 0;                        // Palettes of its quarters, as in Block.

    friend bool operator==(const FallBlock &, const FallBlock &) = default;
};

struct FallStep {
    std::uint8_t block = 0;
    std::uint8_t row = 0; // Tile rows below the column's first one.

    friend bool operator==(const FallStep &, const FallStep &) = default;
};

struct CeilingFall {
    std::vector<FallBlock> blocks;
    std::vector<FallStep> steps; // One a frame, from the start of a fall.

    friend bool operator==(const CeilingFall &, const CeilingFall &) = default;
};

// The demo of play: where each one starts and with what, and the buttons it presses.
inline constexpr std::size_t kDemos = 3;
inline constexpr std::size_t kDemoSetup = 16;

struct DemoPress {
    std::uint8_t buttons = 0; // The original's bits: A $80 down to Right 1.
    std::uint8_t frames = 0;  // For which they stay held after the first.

    friend bool operator==(const DemoPress &, const DemoPress &) = default;
};

struct Demo {
    // Layer, area, column, row, then what is carried ($050B, $0507, $0503, $0505, $0501, $0506,
    // $0502, $0504, $0500, $0517, $0518, $050E).
    std::array<std::uint8_t, kDemoSetup> setup{};
    std::vector<DemoPress> presses;

    friend bool operator==(const Demo &, const Demo &) = default;
};

struct AssetPack {
    std::vector<Demo> demos; // kDemos, or none.
    CeilingFall ceiling;
    SoundData sound;
    Story story;
    PauseScreen pause;
    SourceHash source_hash{};
    std::vector<GraphicsSet> graphics_sets;
    std::vector<Palette> palettes;
    std::vector<Theme> themes;
    std::vector<Area> areas;
    std::vector<Sprite> sprites;
    std::vector<EnemyKind> enemies; // By type.
    HitBox player_box{};
    HitBox crouch_box{};
    HitBox yoyo_box{};
    std::array<HitBox, 7> weapon_boxes{}; // By weapon type; 0 is not a weapon.
    YoyoPaths yoyo_paths{};
    // How fast a diving enemy goes up or down, by the distance to the player in steps of 16 rows.
    std::array<std::int16_t, 16> dive_speeds{};
    std::vector<Animation> animations;
    Interiors interiors;
    std::vector<Picture> pictures;

    friend bool operator==(const AssetPack &, const AssetPack &) = default;
};

struct LoadResult {
    std::optional<AssetPack> pack; // Empty when the data is rejected.
    std::string error;
};

[[nodiscard]] std::vector<std::uint8_t> serialize(const AssetPack &pack);
[[nodiscard]] LoadResult deserialize(std::span<const std::uint8_t> data);

} // namespace gd::assets
