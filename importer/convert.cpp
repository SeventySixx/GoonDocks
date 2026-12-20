#include "convert.hpp"

namespace gd::import {
namespace {

constexpr int kFixedBank = 7;
constexpr std::uint16_t kSetTable = 0xC2AD;
constexpr int kSetCount = 20;
constexpr std::uint16_t kScriptTable = 0xC48A;
constexpr int kScriptCount = 77;
constexpr std::uint16_t kPaletteAddress = 0x3F00;
constexpr std::size_t kPatternBytes = 0x2000;
constexpr std::size_t kTileBytes = 16;
constexpr std::uint8_t kEndOfList = 0xFF;

// PRG offset of a CPU address inside a bank; bank 7 is mapped at $C000, the others at $8000.
constexpr std::size_t prg_offset(int bank, std::uint16_t address) {
    return static_cast<std::size_t>(bank) * kBankSize + (address & (kBankSize - 1));
}

class Prg {
public:
    explicit Prg(std::span<const std::uint8_t> data) : data_(data) {}

    // Reads past the end yield nothing.
    [[nodiscard]] std::optional<std::uint8_t> byte(std::size_t offset) const {
        if (offset >= data_.size()) {
            return std::nullopt;
        }
        return data_[offset];
    }

    [[nodiscard]] std::optional<std::uint16_t> word(std::size_t offset) const {
        const auto low = byte(offset);
        const auto high = byte(offset + 1);
        if (!low || !high) {
            return std::nullopt;
        }
        return static_cast<std::uint16_t>(*low | *high << 8);
    }

private:
    std::span<const std::uint8_t> data_;
};

std::optional<assets::GraphicsSet> convert_set(std::span<const std::uint8_t> data, int index) {
    const Prg prg(data);
    const auto list =
        prg.word(prg_offset(kFixedBank, kSetTable) + static_cast<std::size_t>(index) * 2);
    if (!list) {
        return std::nullopt;
    }
    assets::GraphicsSet set;
    for (std::size_t record = prg_offset(kFixedBank, *list);; record += 3) {
        const auto bank = prg.byte(record);
        if (bank == kEndOfList) {
            return set;
        }
        const auto address = prg.word(record + 1);
        if (!bank || *bank > kFixedBank || !address) {
            return std::nullopt;
        }
        const auto upload = decode_stream(data, prg_offset(*bank, *address));
        if (!upload || upload->destination % kTileBytes != 0 ||
            upload->data.size() % kTileBytes != 0 ||
            upload->destination + upload->data.size() > kPatternBytes) {
            return std::nullopt;
        }
        assets::TilePatch patch;
        patch.first_tile = static_cast<std::uint16_t>(upload->destination / kTileBytes);
        for (std::size_t at = 0; at < upload->data.size(); at += kTileBytes) {
            patch.tiles.push_back(decode_tile(
                std::span<const std::uint8_t, kTileBytes>(upload->data.data() + at, kTileBytes)));
        }
        set.patches.push_back(std::move(patch));
    }
}

// Video scripts are "address high, address low, data..." ended by $FD, $FE or $FF. Those aimed at
// palette memory are the palettes; the others (text, screen elements) are not converted yet.
bool convert_palettes(std::span<const std::uint8_t> data, std::vector<assets::Palette> &out) {
    const Prg prg(data);
    for (int id = 0; id < kScriptCount; ++id) {
        const auto script =
            prg.word(prg_offset(kFixedBank, kScriptTable) + static_cast<std::size_t>(id) * 2);
        if (!script) {
            return false;
        }
        std::size_t offset = prg_offset(kFixedBank, *script);
        const auto high = prg.byte(offset);
        const auto low = prg.byte(offset + 1);
        if (!high || !low) {
            return false;
        }
        if ((*high << 8 | *low) != kPaletteAddress) {
            continue;
        }
        assets::Palette palette;
        palette.id = static_cast<std::uint8_t>(id);
        for (offset += 2;; ++offset) {
            const auto value = prg.byte(offset);
            if (!value) {
                return false;
            }
            if (*value >= 0xFD) {
                break;
            }
            if (*value >= assets::kMasterColors) {
                return false;
            }
            palette.colors.push_back(*value);
        }
        if (palette.colors.size() != 16 && palette.colors.size() != 32) {
            return false;
        }
        out.push_back(std::move(palette));
    }
    return true;
}

ConvertResult fail(std::string message) {
    return {std::nullopt, std::move(message)};
}

} // namespace

std::optional<Upload> decode_stream(std::span<const std::uint8_t> data, std::size_t offset) {
    const Prg prg(data);
    const auto high = prg.byte(offset);
    const auto low = prg.byte(offset + 1);
    if (!high || !low) {
        return std::nullopt;
    }
    Upload upload;
    upload.destination = static_cast<std::uint16_t>(*high << 8 | *low);
    offset += 2;
    while (true) {
        const auto control = prg.byte(offset++);
        if (!control) {
            return std::nullopt;
        }
        if (*control == kEndOfList) {
            return upload;
        }
        const bool literal = (*control & 0x80) != 0;
        int count = *control & 0x7F;
        if (count == 0) {
            count = literal ? 128 : 256; // The original counts down an 8-bit register.
        }
        for (int i = 0; i < count; ++i) {
            const auto value = prg.byte(literal ? offset + static_cast<std::size_t>(i) : offset);
            if (!value || upload.data.size() >= kPatternBytes) {
                return std::nullopt;
            }
            upload.data.push_back(*value);
        }
        offset += literal ? static_cast<std::size_t>(count) : 1;
    }
}

assets::Tile decode_tile(std::span<const std::uint8_t, 16> planes) {
    assets::Tile tile{};
    for (std::size_t y = 0; y < 8; ++y) {
        for (std::size_t x = 0; x < 8; ++x) {
            const auto bit = 7 - x;
            tile[y * 8 + x] =
                static_cast<std::uint8_t>((planes[y] >> bit & 1) | (planes[y + 8] >> bit & 1) << 1);
        }
    }
    return tile;
}

ConvertResult convert(const Rom &rom) {
    assets::AssetPack pack;
    pack.source_hash = rom.hash;
    for (int index = 0; index < kSetCount; ++index) {
        auto set = convert_set(rom.prg, index);
        if (!set) {
            return fail("invalid data in graphics set " + std::to_string(index));
        }
        pack.graphics_sets.push_back(std::move(*set));
    }
    if (!convert_palettes(rom.prg, pack.palettes)) {
        return fail("invalid palette data");
    }
    return {std::move(pack), {}};
}

} // namespace gd::import
