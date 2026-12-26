#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <vector>

// A ROM packed in an archive: zip, rar, 7z, tar (also gzip, bzip2 or xz compressed) or a single
// file compressed by one of those three. It is read into memory; nothing is written to disk.
namespace gd::import {

// Whether a file that starts like this is one of the above; the first 512 bytes are enough.
[[nodiscard]] bool is_archive(std::span<const std::uint8_t> start);

// Why a file is not the one looked for, or nothing if it is.
using Judge = std::function<std::string(std::span<const std::uint8_t>)>;

struct Unpacked {
    std::optional<std::vector<std::uint8_t>> file;
    std::string error; // Why there is none.
};

// The first file in the archive the judge takes, whatever its name. Files of more than `largest`
// bytes are passed over.
[[nodiscard]] Unpacked find_in_archive(const std::filesystem::path &path, std::size_t largest,
                                       const Judge &judge);

} // namespace gd::import
