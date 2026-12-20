#include "rom.hpp"

#include "sha1.hpp"

#include <algorithm>
#include <array>

namespace gd::import {
namespace {

// The Goonies II (USA), program data only.
constexpr assets::SourceHash kSupportedHash{0x63, 0x7d, 0x89, 0x4a, 0x37, 0x04, 0x09,
                                            0x9f, 0x85, 0x19, 0xd1, 0xb0, 0x48, 0x21,
                                            0x93, 0x95, 0xf1, 0x4c, 0x6b, 0xb7};
constexpr std::array<std::uint8_t, 4> kMagic{'N', 'E', 'S', 0x1A};
constexpr std::uint8_t kTrainerFlag = 0x04;
constexpr int kUnromMapper = 2;

RomResult reject(std::string message) {
    return {std::nullopt, std::move(message)};
}

std::string to_hex(const assets::SourceHash &hash) {
    constexpr const char *kDigits = "0123456789abcdef";
    std::string text;
    for (const std::uint8_t byte : hash) {
        text += kDigits[byte >> 4];
        text += kDigits[byte & 0x0F];
    }
    return text;
}

} // namespace

RomResult parse_ines(std::span<const std::uint8_t> file) {
    if (file.size() < kHeaderSize || !std::equal(kMagic.begin(), kMagic.end(), file.begin())) {
        return reject("not an NES ROM in iNES format (.nes)");
    }
    const int mapper = file[6] >> 4 | (file[7] & 0xF0);
    // Some old dumps carry text in bytes 7-15, which corrupts the mapper's high nibble.
    if ((mapper & 0x0F) != kUnromMapper || file[4] * kBankSize != kPrgSize || file[5] != 0 ||
        (file[6] & kTrainerFlag) != 0) {
        return reject("this is a different game: the cartridge layout does not match");
    }
    if (file.size() != kHeaderSize + kPrgSize) {
        return reject("the file is truncated or has extra data");
    }
    Rom rom;
    rom.prg.assign(file.begin() + kHeaderSize, file.end());
    rom.hash = sha1(rom.prg);
    return {std::move(rom), {}};
}

RomResult identify_rom(std::span<const std::uint8_t> file) {
    RomResult result = parse_ines(file);
    if (result.rom && result.rom->hash != kSupportedHash) {
        return reject("unsupported game, region or modified dump (program SHA-1 " +
                      to_hex(result.rom->hash) + "). Only The Goonies II (USA) is supported.");
    }
    return result;
}

} // namespace gd::import
