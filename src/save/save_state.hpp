#pragma once

#include "assets/asset_pack.hpp"
#include "game/state.hpp"

#include <cstddef>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

// A game saved at any frame (decision 24). The text names every value, so that a save made by one
// build is read by another: what is missing keeps its default, what is not known is passed over.
namespace gd::save {

inline constexpr int kFormatVersion = 1;

// All that a game under way is made of.
struct Snapshot {
    game::GameState game;
    std::size_t start_area = 0; // Where a new start would be: index in the pack,
    std::size_t screen = 0;     // and screen of that area.
    std::optional<game::Visit> leaving; // The view of a room as it was, still on screen.
};

[[nodiscard]] std::string write(const Snapshot &snapshot, const assets::AssetPack &pack);

struct ReadResult {
    std::optional<Snapshot> snapshot;
    std::string error; // Why there is none, in words for the player.
};

// The pack must be valid. A damaged text, or one of another cartridge, is refused.
[[nodiscard]] ReadResult read(std::string_view text, const assets::AssetPack &pack);

// Writes through a temporary file and keeps what was there as FILE.bak.
[[nodiscard]] bool write_file(const std::filesystem::path &path, std::string_view text);
// Nothing if there is no such file, or it is far too large to be a save.
[[nodiscard]] std::optional<std::string> read_file(const std::filesystem::path &path);

} // namespace gd::save
