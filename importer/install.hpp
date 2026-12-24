#pragma once

#include "convert.hpp"

#include <filesystem>
#include <string>

// The whole import, from a ROM file to the asset pack on disk: what both importers do.
namespace gd::import {

struct InstallResult {
    std::filesystem::path pack; // What was written.
    std::string summary;        // What it holds.
    std::string error;          // Empty when all went well; then nothing was written otherwise.
    bool rom_refused = false;   // The error is with the file given: another one may do.
};

[[nodiscard]] InstallResult install(const std::filesystem::path &rom_path,
                                    const std::filesystem::path &directory,
                                    const Progress &progress = {});

// SDL provides arguments and paths as UTF-8 on every platform.
[[nodiscard]] std::filesystem::path from_utf8(std::string_view text);
[[nodiscard]] std::string to_utf8(const std::filesystem::path &path);

} // namespace gd::import
