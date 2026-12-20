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
namespace gd::assets {

inline constexpr std::uint32_t kFormatVersion = 1;
inline constexpr const char *kPackFileName = "goondocks.assets";
inline constexpr int kTilePixels = 8 * 8;
inline constexpr int kTileCount = 512;   // Two pattern tables of 256 tiles.
inline constexpr int kColorValues = 4;   // A tile pixel selects one of four colours.
inline constexpr int kMasterColors = 64; // Size of the NES master palette.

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

struct AssetPack {
    SourceHash source_hash{};
    std::vector<GraphicsSet> graphics_sets;
    std::vector<Palette> palettes;

    friend bool operator==(const AssetPack &, const AssetPack &) = default;
};

struct LoadResult {
    std::optional<AssetPack> pack; // Empty when the data is rejected.
    std::string error;
};

[[nodiscard]] std::vector<std::uint8_t> serialize(const AssetPack &pack);
[[nodiscard]] LoadResult deserialize(std::span<const std::uint8_t> data);

} // namespace gd::assets
