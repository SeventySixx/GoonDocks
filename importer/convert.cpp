#include "convert.hpp"

namespace gd::import {
namespace {

constexpr int kFixedBank = 7;
constexpr std::uint16_t kSetTable = 0xC2AD;
constexpr int kSetCount = 20;
constexpr std::uint16_t kScriptTable = 0xC48A;
constexpr int kScriptCount = 77;
constexpr std::uint16_t kPaletteAddress = 0x3F00;
constexpr int kDataBank = 3; // Room maps and block tables.
constexpr std::uint16_t kBlockTableList = 0xF4E0;
constexpr std::uint16_t kThemePaletteTable = 0xF520;
constexpr std::uint16_t kAreaTable = 0xF5B8;
constexpr std::uint16_t kAreaListsEnd = 0xF658;
constexpr std::uint16_t kRangeTable = 0xF564;
constexpr std::uint16_t kThemeListTable = 0xF1DB;
constexpr int kThemeCount = 10;
constexpr int kThemeFirstSet = 2; // The game loads graphics set "theme + 2".
constexpr std::uint8_t kThemeByColumn = 0x80;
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

// Reads a byte of the fixed bank by CPU address; clears ok when out of range.
std::uint8_t fixed_byte(const Prg &prg, std::size_t address, bool &ok) {
    const auto value = prg.byte(prg_offset(kFixedBank, 0) + address - 0xC000);
    ok = ok && value.has_value();
    return value.value_or(0);
}

std::uint16_t fixed_word(const Prg &prg, std::size_t address, bool &ok) {
    const std::uint8_t low = fixed_byte(prg, address, ok);
    return static_cast<std::uint16_t>(low | fixed_byte(prg, address + 1, ok) << 8);
}

// A block table is "offset to the tiles, one attribute per block", then 16 tiles per block.
bool convert_themes(std::span<const std::uint8_t> data, std::vector<assets::Theme> &out) {
    const Prg prg(data);
    bool ok = true;
    for (int index = 0; index < kThemeCount; ++index) {
        const auto i = static_cast<std::size_t>(index);
        assets::Theme theme;
        theme.graphics_set = static_cast<std::uint8_t>(index + kThemeFirstSet);
        for (std::size_t layer = 0; layer < theme.palette_ids.size(); ++layer) {
            theme.palette_ids[layer] = fixed_byte(prg, kThemePaletteTable + i * 4 + layer, ok);
        }
        const std::uint16_t limits = fixed_word(prg, kBlockTableList + i * 4 + 2, ok);
        for (std::size_t n = 0; n < theme.collision_limits.size(); ++n) {
            theme.collision_limits[n] = fixed_byte(prg, limits + n, ok);
        }
        const std::size_t base =
            prg_offset(kDataBank, fixed_word(prg, kBlockTableList + i * 4, ok));
        const auto tiles_at = prg.byte(base);
        if (!ok || !tiles_at || *tiles_at == 0) {
            return false;
        }
        for (std::size_t id = 0; id + 1 < *tiles_at; ++id) {
            assets::Block block;
            const auto attribute = prg.byte(base + 1 + id);
            if (!attribute) {
                return false;
            }
            block.attribute = *attribute;
            for (std::size_t tile = 0; tile < block.tiles.size(); ++tile) {
                const auto value = prg.byte(base + *tiles_at + id * block.tiles.size() + tile);
                if (!value) {
                    return false;
                }
                block.tiles[tile] = *value;
            }
            theme.blocks.push_back(block);
        }
        out.push_back(std::move(theme));
    }
    return true;
}

// A theme list is one theme, or $80 followed by (last block column, theme) pairs.
std::uint8_t theme_of_screen(const Prg &prg, std::size_t list, int screen, bool &ok) {
    if (fixed_byte(prg, list, ok) < kThemeByColumn) {
        return fixed_byte(prg, list, ok);
    }
    std::size_t entry = list + 1;
    while (ok && fixed_byte(prg, entry, ok) < screen * assets::kScreenColumns) {
        entry += 2;
    }
    return fixed_byte(prg, entry + 1, ok);
}

bool convert_areas(std::span<const std::uint8_t> data, std::vector<assets::Area> &out) {
    const Prg prg(data);
    bool ok = true;
    for (int layer = 0; layer < assets::kLayers; ++layer) {
        const auto at = static_cast<std::size_t>(layer) * 2;
        const std::uint16_t first = fixed_word(prg, kAreaTable + at, ok);
        const std::uint16_t last =
            layer + 1 < assets::kLayers ? fixed_word(prg, kAreaTable + at + 2, ok) : kAreaListsEnd;
        const std::uint16_t ranges = fixed_word(prg, kRangeTable + at, ok);
        const std::uint16_t theme_lists = fixed_word(prg, kThemeListTable + at, ok);
        if (!ok || last < first) {
            return false;
        }
        for (int index = 0; index < (last - first) / 4; ++index) {
            const auto i = static_cast<std::size_t>(index);
            const int start = fixed_byte(prg, ranges + 2 * i, ok);
            const int end = fixed_byte(prg, ranges + 2 * i + 1, ok);
            const std::size_t map = prg_offset(kDataBank, fixed_word(prg, first + 4 * i, ok));
            const std::uint16_t themes = fixed_word(prg, theme_lists + 2 * i, ok);
            if (!ok || end <= start) {
                return false;
            }
            assets::Area area;
            area.layer = static_cast<std::uint8_t>(layer);
            area.index = static_cast<std::uint8_t>(index);
            area.first_screen = static_cast<std::uint8_t>(start);
            for (int number = start; number < end; ++number) {
                assets::Screen screen;
                screen.theme = theme_of_screen(prg, themes, number, ok);
                const std::size_t offset =
                    map + static_cast<std::size_t>(number - start) * screen.blocks.size();
                for (std::size_t cell = 0; cell < screen.blocks.size(); ++cell) {
                    const auto value = prg.byte(offset + cell);
                    if (!value) {
                        return false;
                    }
                    screen.blocks[cell] = *value;
                }
                area.screens.push_back(screen);
            }
            out.push_back(std::move(area));
        }
    }
    return ok;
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
    if (!convert_themes(rom.prg, pack.themes) || !convert_areas(rom.prg, pack.areas)) {
        return fail("invalid room data");
    }
    // The loader also checks every reference between themes, areas and graphics.
    if (!assets::deserialize(assets::serialize(pack)).pack) {
        return fail("inconsistent data in the ROM");
    }
    return {std::move(pack), {}};
}

} // namespace gd::import
