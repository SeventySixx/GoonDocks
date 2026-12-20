#pragma once

#include "assets/asset_pack.hpp"

#include <optional>
#include <span>
#include <string>
#include <vector>

namespace gd::import {

inline constexpr std::size_t kHeaderSize = 16;
inline constexpr std::size_t kBankSize = 0x4000;
inline constexpr std::size_t kPrgSize = 8 * kBankSize;

struct Rom {
    std::vector<std::uint8_t> prg;
    assets::SourceHash hash{}; // SHA-1 of the program data, without the header.
};

struct RomResult {
    std::optional<Rom> rom; // Empty when the file is rejected.
    std::string error;
};

// Checks the iNES container only, not which game it holds.
[[nodiscard]] RomResult parse_ines(std::span<const std::uint8_t> file);

// Accepts only the supported release, whatever its header's unused bytes contain.
[[nodiscard]] RomResult identify_rom(std::span<const std::uint8_t> file);

} // namespace gd::import
