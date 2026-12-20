#include "config/asset_location.hpp"

#include <fstream>
#include <system_error>
#include <vector>

namespace gd {

bool is_writable_directory(const std::filesystem::path &directory) {
    std::error_code error;
    if (!std::filesystem::is_directory(directory, error)) {
        return false;
    }
    // Permission bits are unreliable across platforms: try to create a file.
    const std::filesystem::path probe = directory / ".goondocks-write-test";
    const bool created = std::ofstream(probe).good();
    if (created) {
        std::filesystem::remove(probe, error);
    }
    return created;
}

std::optional<std::filesystem::path>
find_asset_file(const std::optional<std::filesystem::path> &requested,
                const std::filesystem::path &executable_directory,
                const std::filesystem::path &user_directory, const std::string &file_name) {
    const auto candidates =
        requested ? std::vector{*requested} : std::vector{executable_directory, user_directory};
    for (const std::filesystem::path &directory : candidates) {
        std::error_code error;
        if (std::filesystem::is_regular_file(directory / file_name, error)) {
            return directory / file_name;
        }
    }
    return std::nullopt;
}

std::filesystem::path choose_output_directory(const std::optional<std::filesystem::path> &requested,
                                              const std::filesystem::path &executable_directory,
                                              const std::filesystem::path &user_directory) {
    if (requested) {
        return *requested;
    }
    return is_writable_directory(executable_directory) ? executable_directory : user_directory;
}

} // namespace gd
