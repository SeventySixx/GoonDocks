#pragma once

#include <filesystem>
#include <optional>

namespace gd {

[[nodiscard]] bool is_writable_directory(const std::filesystem::path &directory);

// Where the importer writes assets: the explicit choice if given, else next to the executable
// (portable), else the per-user data directory (read-only installs such as an AppImage).
[[nodiscard]] std::filesystem::path
choose_output_directory(const std::optional<std::filesystem::path> &requested,
                        const std::filesystem::path &executable_directory,
                        const std::filesystem::path &user_directory);

} // namespace gd
