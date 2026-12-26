#pragma once

#include "app/program.hpp"
#include "assets/asset_pack.hpp"
#include "render/room_image.hpp"

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

// The slots of the quick saves, and the one the game writes by itself (kAutoSlot).
namespace gd {

[[nodiscard]] std::string slot_name(int slot);
[[nodiscard]] std::filesystem::path slot_file(const std::filesystem::path &directory, int slot);

// Both return what to tell the player; `loaded` says whether the game has changed.
[[nodiscard]] std::string save_game(const std::filesystem::path &path, const Program &session,
                                    const assets::AssetPack &pack, int slot);
[[nodiscard]] std::string load_game(const std::filesystem::path &path, Program &session,
                                    const assets::AssetPack &pack, int slot, bool &loaded);

// What a save shows of itself: the screen it was made on, and where that is.
struct SavePreview {
    IndexedImage image;
    std::string place;
};

// Nothing if the text is not a save that can be loaded.
[[nodiscard]] std::optional<SavePreview> preview_save(std::string_view text,
                                                      const assets::AssetPack &pack);

// When a file was last written, in local time; empty if there is no telling.
[[nodiscard]] std::string written_at(const std::filesystem::path &path);

} // namespace gd
