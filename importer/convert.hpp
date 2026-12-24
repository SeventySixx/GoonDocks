#pragma once

#include "assets/asset_pack.hpp"
#include "rom.hpp"

#include <functional>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

// Turns the data of the supported ROM into the internal format. Addresses and encodings are
// described in docs/ROM_NOTES.md.
namespace gd::import {

struct Upload {
    std::uint16_t destination = 0; // Video memory address.
    std::vector<std::uint8_t> data;
};

// Decompresses one graphics stream starting at a PRG offset. Empty if it runs out of bounds.
[[nodiscard]] std::optional<Upload> decode_stream(std::span<const std::uint8_t> prg,
                                                  std::size_t offset);

// Converts the NES two-bitplane tile encoding to one value per pixel.
[[nodiscard]] assets::Tile decode_tile(std::span<const std::uint8_t, 16> planes);

struct ConvertResult {
    std::optional<assets::AssetPack> pack;
    std::string error;
};

// Told what is about to be done, in words for the user.
using Progress = std::function<void(std::string_view)>;

[[nodiscard]] ConvertResult convert(const Rom &rom, const Progress &progress = {});

} // namespace gd::import
