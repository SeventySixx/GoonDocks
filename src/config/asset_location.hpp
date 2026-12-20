#pragma once

#include <filesystem>
#include <optional>
#include <string>

namespace gd {

// Where the game reads assets: the explicit choice if given, else the first of the two standard
// directories holding the file.
[[nodiscard]] std::optional<std::filesystem::path>
find_asset_file(const std::optional<std::filesystem::path> &requested,
                const std::filesystem::path &executable_directory,
                const std::filesystem::path &user_directory, const std::string &file_name);

[[nodiscard]] bool is_writable_directory(const std::filesystem::path &directory);

// Where the importer writes assets: the explicit choice if given, else next to the executable
// (portable), else the per-user data directory (read-only installs such as an AppImage).
[[nodiscard]] std::filesystem::path
choose_output_directory(const std::optional<std::filesystem::path> &requested,
                        const std::filesystem::path &executable_directory,
                        const std::filesystem::path &user_directory);

} // namespace gd
