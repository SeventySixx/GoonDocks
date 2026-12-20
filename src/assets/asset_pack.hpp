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
//         u8 theme and 48 block ids.
namespace gd::assets {

inline constexpr std::uint32_t kFormatVersion = 3;
inline constexpr const char *kPackFileName = "goondocks.assets";
inline constexpr int kTilePixels = 8 * 8;
inline constexpr int kTileCount = 512;   // Two pattern tables of 256 tiles.
inline constexpr int kColorValues = 4;   // A tile pixel selects one of four colours.
inline constexpr int kMasterColors = 64; // Size of the NES master palette.
inline constexpr int kLayers = 4;        // Independent sets of areas in the world.
inline constexpr int kBlockTiles = 4;    // A block is 4x4 tiles.
inline constexpr int kScreenColumns = 8; // Blocks across a screen.
inline constexpr int kScreenRows = 6;    // Block rows of the playfield.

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

// A horizontal strip of screens.
struct Area {
    std::uint8_t layer = 0;
    std::uint8_t index = 0;
    std::uint8_t first_screen = 0; // Position of the first screen in the world.
    std::vector<Screen> screens;

    friend bool operator==(const Area &, const Area &) = default;
};

struct AssetPack {
    SourceHash source_hash{};
    std::vector<GraphicsSet> graphics_sets;
    std::vector<Palette> palettes;
    std::vector<Theme> themes;
    std::vector<Area> areas;

    friend bool operator==(const AssetPack &, const AssetPack &) = default;
};

struct LoadResult {
    std::optional<AssetPack> pack; // Empty when the data is rejected.
    std::string error;
};

[[nodiscard]] std::vector<std::uint8_t> serialize(const AssetPack &pack);
[[nodiscard]] LoadResult deserialize(std::span<const std::uint8_t> data);

} // namespace gd::assets
