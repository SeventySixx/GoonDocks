#include "convert.hpp"

#include <algorithm>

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
constexpr std::uint8_t kListEnd = 0xFF;
constexpr int kEnemyBank = 0;
constexpr std::uint16_t kDwellerTable = 0x87EB;
constexpr std::uint16_t kIntruderTable = 0x8843;
constexpr std::uint16_t kEnemyLayerOffsets = 0x889B; // Into both tables.
constexpr int kEnemyColumnWidth = 8;
// Per type, a list of the animations of its states.
constexpr std::uint16_t kEnemyAnimationTable = 0x872B;
constexpr std::uint16_t kEnemyFlagTable = 0x86BB; // Two bytes a type: flags, hit points.
constexpr std::uint16_t kEnemyDamageTable = 0xB54A;
constexpr std::uint16_t kEnemyBoxTable = 0xB513;
constexpr std::uint16_t kDiveSpeedTable = 0x9543;  // Sixteen words.
constexpr std::uint16_t kEnemyReachTable = 0x9AA7; // Two bytes a type: sideways, down.
constexpr std::uint16_t kEnemySpeedTable = 0x9A27; // Two bytes a type, 8.8.
constexpr std::uint16_t kEnemyListsEnd = 0x87EB;   // Where the lists of animations stop.
constexpr std::size_t kEnemyAnimationStates = 3;   // Animations a type has: by routines 8692-869A.
constexpr std::uint16_t kWeaponDamageTable = 0xB580; // Per enemy type: yo-yo class, fire, bomb.
constexpr std::uint16_t kPlayerBoxTable = 0xB50B;  // Crouching, then standing.
constexpr int kPlayerBank = 6;
constexpr std::uint16_t kYoyoPathTable = 0x94B1; // Pointers to the four paths.
constexpr int kPlatformColumnWidth = 16;
constexpr std::uint16_t kRangeTable = 0xF564;
constexpr std::uint16_t kThemeListTable = 0xF1DB;
constexpr std::uint16_t kAnimationTablePointer = 0xF071;
constexpr int kSpriteBank = 2;
constexpr std::uint16_t kSpriteTable = 0xA4F9;
// The player as shown in first-person rooms: from the front and from behind.
constexpr std::array<std::uint8_t, 2> kFigureSprites{224, 225};
constexpr std::uint16_t kFacingRooms = 0x8ED8; // The rooms that show the front.
constexpr std::size_t kFacingRoomCount = 19;
constexpr int kRoomBank = 1; // First-person rooms.
constexpr int kRoomCount = 76;
constexpr std::uint16_t kObjectTable = 0xF359; // Per layer, the door list of each area.
constexpr std::uint16_t kRoomKindTable = 0xF18F;
constexpr std::uint16_t kViewMapTable = 0xF25B; // Fixed bank, by character; maps are in bank 1.
constexpr std::uint16_t kScreenStrips = 0x8BFF;
constexpr int kStripCount = 4;
constexpr std::uint8_t kRunMarker = 0x34;
constexpr std::uint8_t kStripEnd = 0x39;
constexpr std::uint16_t kViewBlockTable = 0xB058;
constexpr std::uint16_t kViewAttributes = 0xAFA1;
constexpr std::uint16_t kRoomCharacters = 0x9C8F;
constexpr std::uint16_t kCharacterRecords = 0xA381; // Cursor place, sprite, kind, item.
constexpr std::uint8_t kItemKind = 0x80;             // There is something to take.
constexpr std::uint16_t kMessageTable = 0x80B5;
constexpr int kMessageCount = 96;
constexpr std::uint8_t kMessageEnd = 0xFF;
constexpr std::size_t kMaxMessage = 512;
// Items from $80 up to $BF are people. The first ten only speak; two more give something, told by
// tables of sprites and items.
constexpr std::uint8_t kFirstTalker = 0x80;
constexpr std::uint8_t kPastTalkers = 0xC0;
constexpr std::uint8_t kFirstPrisoner = 0xE0;
constexpr std::uint8_t kPastPrisoners = 0xE6; // From here up they are behind something.
constexpr int kSpeakers = 10;
constexpr int kGivers = 2;
constexpr std::uint16_t kGreetings = 0x9EE4;
constexpr std::uint16_t kGiftSprites = 0x9EF0;
constexpr std::uint16_t kGiftItems = 0x9EF2;
constexpr std::array<std::uint8_t, kGivers> kGiftGreetings{0x22, 0x21};
constexpr std::uint8_t kGiftGone = 0x55;
// Secrets, locks and the tools.
constexpr std::uint8_t kFirstLock = 0xE6;
constexpr std::uint8_t kAnnie = 0xEF;
constexpr std::uint16_t kLockedItems = 0x9F5A;     // By item, from the first lock.
constexpr std::uint16_t kLockHintViews = 0x9F78;   // Characters, from the second entry,
constexpr std::uint16_t kLockHintMessages = 0x9F84; // and what the key finds out there.
constexpr std::size_t kLockHints = 11;
constexpr std::uint16_t kThanks = 0x9FE7; // By prisoner.
constexpr std::uint16_t kRoomHints = 0x956D; // By room.
constexpr std::uint16_t kPatchTable = 0xABFC; // Pointers to pairs of view blocks.
constexpr std::size_t kPatchCount = 24;
constexpr std::array<std::uint8_t, assets::kToolLabels> kLabelScripts{0x3E, 0x3F, 0x40, 0x41,
                                                                     0x44, 0x42, 0x43};
constexpr std::uint16_t kDigitTiles = 0x9338;
constexpr std::size_t kDigitCount = 9; // Keys go from none to eight.
constexpr std::array<std::uint8_t, 6> kRoomExtraSprites{0x98, 0x9C, 0xAC, 0xAD, 0xAF, 0xAE};
// Annie's moves in the finale, and who comes to see.
constexpr std::array<std::uint8_t, 8> kFinaleSprites{0xD1, 0xD2, 0xD3, 0xD4,
                                                     0xD5, 0xE5, 0xE6, 0xE7};
constexpr std::uint16_t kExitTable = 0xA67B;
constexpr std::uint8_t kDarkFlag = 0x10;
constexpr std::uint8_t kInnerExit = 0xFF;
// Ways up beyond the mask: hidden ones are told by the mask's high bits or by the low bits of the
// third byte of the character's record; rooms with a pool are listed.
constexpr std::uint8_t kHiddenMaskBits = 0xC0;
constexpr std::uint8_t kHiddenRecordBits = 0x03;
constexpr std::uint16_t kPoolCharacters = 0x9C84;
constexpr std::size_t kPoolCharacterCount = 11;
constexpr int kFirstRoomKind = 0x0C; // The kind of a room is also its graphics set.
constexpr std::array<std::uint8_t, 5> kRoomPalettes{31, 32, 33, 34, 35}; // By kind.
// Of the player: stand, walk, jump, crouch, climb, step on or off a ladder; wade, float and dive
// in water. And the moving platform's.
constexpr std::array<std::uint8_t, 45> kAnimations{0,  1,  2,  3,  4,  5,  6,  7,  9,  10, 11, 12,
                                                   13, 22, 49, 61, 25, 50, 53, 55, 71, 72, 73, 74,
                                                   75, 23, 38, 41, 54, 78, 26, 42, 81, 88, 90, 92,
                                                   59, 60, // A flame in flight and burning.
                                                   27, 65, 66, 67,  // Boomerang and slingshot.
                                                   68, 69,   // The diving suit's spear.
                                                   87};      // Who cheers in the finale.
// Swimming poses beyond the one of the dive; the game cycles them itself.
constexpr std::array<std::uint8_t, 2> kStrokeSprites{29, 30};
constexpr std::array<std::uint8_t, 6> kIconSprites{1, 2, 3, 4, 5, 6}; // The weapons, in the status bar.
constexpr std::uint16_t kRestartTables = 0xD276;       // Per layer, a list per area.
constexpr int kMaxRestarts = 16;
constexpr std::uint8_t kHoldPose = 0x80;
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

// A sprite is a piece count, then per piece "y, tile, attributes, x". The low bit of the y byte
// drops the attributes, repeating those of the previous piece; the other bits are the offset.
// In place of a y, $80 and a pointer go to a shared list of pieces, and $81 comes back from it;
// the count is of pieces alone.
std::optional<assets::Sprite> convert_sprite(std::span<const std::uint8_t> data, std::uint8_t id) {
    const Prg prg(data);
    const auto pointer = prg.word(prg_offset(kSpriteBank, kSpriteTable) + std::size_t{id} * 2);
    if (!pointer) {
        return std::nullopt;
    }
    std::size_t at = prg_offset(kSpriteBank, *pointer);
    const auto count = prg.byte(at++);
    if (!count) {
        return std::nullopt;
    }
    assets::Sprite sprite;
    sprite.id = id;
    std::optional<std::uint8_t> attributes;
    std::optional<std::size_t> back; // Where a shared list returns to.
    for (int i = 0; i < *count; ++i) {
        auto y = prg.byte(at++);
        if (y && *y == 0x80 && !back) {
            const auto shared = prg.word(at);
            if (!shared) {
                return std::nullopt;
            }
            back = at + 2;
            at = prg_offset(kSpriteBank, *shared);
            y = prg.byte(at++);
        }
        if (y && *y == 0x81 && back) {
            at = *back;
            back.reset();
            y = prg.byte(at++);
        }
        const auto tile = prg.byte(at++);
        if (!y || !tile || *y == 0x80 || *y == 0x81) {
            return std::nullopt;
        }
        if ((*y & 1) == 0) {
            attributes = prg.byte(at++);
        }
        const auto x = prg.byte(at++);
        if (!attributes || !x) {
            return std::nullopt;
        }
        assets::SpritePiece piece;
        piece.x = static_cast<std::int8_t>(*x);
        piece.y = static_cast<std::int8_t>(static_cast<std::int8_t>(*y) >> 1);
        // 8x16 sprites: the low bit of the tile number selects the pattern table.
        piece.tile = static_cast<std::uint16_t>((*tile & 0xFE) | (*tile & 1) << 8);
        piece.attributes = *attributes;
        sprite.pieces.push_back(piece);
    }
    return sprite;
}

// The animation table holds "last pose number, first sprite, duration".
// Reads a byte of a switchable bank by CPU address; clears ok when out of range.
std::uint8_t bank_byte(const Prg &prg, int bank, std::size_t address, bool &ok) {
    const auto value = prg.byte(prg_offset(bank, 0) + address - 0x8000);
    ok = ok && value.has_value();
    return value.value_or(0);
}

std::uint16_t bank_word(const Prg &prg, int bank, std::size_t address, bool &ok) {
    const std::uint8_t low = bank_byte(prg, bank, address, ok);
    return static_cast<std::uint16_t>(low | bank_byte(prg, bank, address + 1, ok) << 8);
}

// The demo of play (mode 2, bank 5): three set-ups and the buttons of each.
constexpr int kDemoBank = 5;
constexpr std::size_t kDemoSetups = 0xB585;
constexpr std::size_t kDemoStreams = 0xB60B;
constexpr std::size_t kDemoStreamBytes = 256; // Indexed by a byte.
constexpr std::uint8_t kDemoEnd = 0xFF;

bool convert_demos(std::span<const std::uint8_t> data, std::vector<assets::Demo> &demos) {
    const Prg prg(data);
    bool ok = true;
    demos.resize(assets::kDemos);
    for (std::size_t i = 0; i < demos.size(); ++i) {
        assets::Demo &demo = demos[i];
        for (std::size_t n = 0; n < demo.setup.size(); ++n) {
            demo.setup[n] = bank_byte(prg, kDemoBank, kDemoSetups + i * demo.setup.size() + n, ok);
        }
        // The set-up moves the counter on before the buttons are read: they are the next one's.
        const std::size_t stream =
            bank_word(prg, kDemoBank, kDemoStreams + 2 * ((i + 1) % demos.size()), ok);
        // The first pair is stepped over.
        for (std::size_t at = 2; ok && at < kDemoStreamBytes; at += 2) {
            const std::uint8_t buttons = bank_byte(prg, kDemoBank, stream + at, ok);
            if (buttons == kDemoEnd) {
                break;
            }
            demo.presses.push_back({buttons, bank_byte(prg, kDemoBank, stream + at + 1, ok)});
        }
    }
    return ok;
}

// Half sizes packed in a byte: width in the high nibble.
assets::HitBox hit_box(std::uint8_t packed) {
    return {static_cast<std::uint8_t>(packed >> 4), static_cast<std::uint8_t>(packed & 0x0F)};
}

// What each enemy type starts with, and the player's two boxes.
bool read_enemy_kinds(std::span<const std::uint8_t> data, assets::AssetPack &pack) {
    const Prg prg(data);
    bool ok = true;
    const auto byte = [&](std::size_t address) { return bank_byte(prg, kEnemyBank, address, ok); };
    pack.enemies.assign(1, {}); // Type 0 is nothing.
    for (std::size_t type = 1; type <= assets::kLastEnemyType; ++type) {
        assets::EnemyKind kind{
            .animations = {},
            .flags = byte(kEnemyFlagTable + 2 * type),
            .damage = byte(kEnemyDamageTable + type),
            .hit_points = byte(kEnemyFlagTable + 2 * type + 1),
            .fire_damage = byte(kWeaponDamageTable + 3 * type + 1),
            .bomb_damage = byte(kWeaponDamageTable + 3 * type + 2),
            .box = hit_box(byte(kEnemyBoxTable + type)),
            .reach = {byte(kEnemyReachTable + 2 * type), byte(kEnemyReachTable + 2 * type + 1)},
            .speed = static_cast<std::uint16_t>(byte(kEnemySpeedTable + 2 * type) |
                                                byte(kEnemySpeedTable + 2 * type + 1) << 8)};
        const std::uint16_t list = bank_word(prg, kEnemyBank, kEnemyAnimationTable + 2 * type, ok);
        // The lists overlap and have no end mark: one is as long as the room before the next.
        std::size_t length = std::min<std::size_t>(kEnemyAnimationStates, kEnemyListsEnd - list);
        for (std::size_t other = 1; other <= assets::kLastEnemyType; ++other) {
            const std::uint16_t start =
                bank_word(prg, kEnemyBank, kEnemyAnimationTable + 2 * other, ok);
            if (start > list && static_cast<std::size_t>(start - list) < length) {
                length = static_cast<std::size_t>(start - list);
            }
        }
        for (std::size_t at = 0; at < length; ++at) {
            kind.animations.push_back(byte(list + at));
        }
        pack.enemies.push_back(std::move(kind));
    }
    pack.crouch_box = hit_box(byte(kPlayerBoxTable));
    pack.player_box = hit_box(byte(kPlayerBoxTable + 1U));
    pack.yoyo_box = hit_box(byte(kPlayerBoxTable + 2U)); // Boxes of weapons follow, by type.
    for (std::size_t type = 1; type < pack.weapon_boxes.size(); ++type) {
        pack.weapon_boxes[type] = hit_box(byte(kPlayerBoxTable + 1U + type));
    }
    for (std::size_t step = 0; step < pack.dive_speeds.size(); ++step) {
        pack.dive_speeds[step] = static_cast<std::int16_t>(
            byte(kDiveSpeedTable + 2 * step) | byte(kDiveSpeedTable + 2 * step + 1) << 8);
    }
    for (std::size_t path = 0; path < pack.yoyo_paths.size(); ++path) {
        const std::uint16_t offsets = bank_word(prg, kPlayerBank, kYoyoPathTable + 2 * path, ok);
        for (std::size_t pose = 0; pose < assets::kYoyoPoses; ++pose) {
            pack.yoyo_paths[path][pose] = {bank_byte(prg, kPlayerBank, offsets + 2 * pose, ok),
                                           bank_byte(prg, kPlayerBank, offsets + 2 * pose + 1, ok)};
        }
    }
    return ok;
}

bool convert_animations(std::span<const std::uint8_t> data, assets::AssetPack &pack) {
    const Prg prg(data);
    bool ok = read_enemy_kinds(data, pack);
    const std::uint16_t table = fixed_word(prg, kAnimationTablePointer, ok);
    std::vector<std::uint8_t> ids(kAnimations.begin(), kAnimations.end());
    for (const assets::EnemyKind &kind : pack.enemies) {
        for (const std::uint8_t id : kind.animations) {
            if (std::find(ids.begin(), ids.end(), id) == ids.end()) {
                ids.push_back(id);
            }
        }
    }
    for (const std::uint8_t id : ids) {
        const std::size_t entry = table + std::size_t{id} * 3;
        const int last = fixed_byte(prg, entry, ok);
        const int first = fixed_byte(prg, entry + 1, ok);
        const std::uint8_t duration = fixed_byte(prg, entry + 2, ok);
        assets::Animation animation;
        animation.id = id;
        animation.duration = static_cast<std::uint8_t>(duration & ~kHoldPose);
        animation.holds = (duration & kHoldPose) != 0;
        for (int pose = first; ok && pose <= first + last; ++pose) {
            const auto sprite_id = static_cast<std::uint8_t>(pose);
            animation.sprites.push_back(sprite_id);
            const bool known =
                std::any_of(pack.sprites.begin(), pack.sprites.end(),
                            [sprite_id](const auto &s) { return s.id == sprite_id; });
            if (!known) {
                auto sprite = convert_sprite(data, sprite_id);
                if (!sprite) {
                    return false;
                }
                pack.sprites.push_back(std::move(*sprite));
            }
        }
        pack.animations.push_back(std::move(animation));
    }
    return ok;
}

// The player animations bring their own sprites; these are shown on their own.
bool convert_lone_sprites(std::span<const std::uint8_t> data, assets::AssetPack &pack) {
    std::vector<std::uint8_t> wanted(kFigureSprites.begin(), kFigureSprites.end());
    wanted.insert(wanted.end(), kStrokeSprites.begin(), kStrokeSprites.end());
    wanted.insert(wanted.end(), kIconSprites.begin(), kIconSprites.end());
    // What is in the rooms, or who, and what the commands show there.
    wanted.insert(wanted.end(), kRoomExtraSprites.begin(), kRoomExtraSprites.end());
    wanted.insert(wanted.end(), kFinaleSprites.begin(), kFinaleSprites.end());
    for (const assets::RoomView &view : pack.interiors.views) {
        for (const std::uint8_t id : {view.item_sprite, view.occupant_sprite}) {
            if (id != 0) {
                wanted.push_back(id);
            }
        }
    }
    {
        for (const std::uint8_t id : wanted) {
            if (std::any_of(pack.sprites.begin(), pack.sprites.end(),
                            [id](const auto &s) { return s.id == id; })) {
                continue;
            }
            auto sprite = convert_sprite(data, id);
            if (!sprite) {
                return false;
            }
            pack.sprites.push_back(std::move(*sprite));
        }
    }
    return true;
}

// Four strips of tiles, each compressed with runs, together a screen and its attributes.
bool convert_room_screen(const Prg &prg, std::vector<std::uint8_t> &screen) {
    bool ok = true;
    for (int strip = 0; strip < kStripCount; ++strip) {
        std::size_t at =
            bank_word(prg, kRoomBank, kScreenStrips + 2 * static_cast<std::size_t>(strip), ok);
        while (ok && screen.size() <= assets::kStaticScreenBytes) {
            const std::uint8_t value = bank_byte(prg, kRoomBank, at++, ok);
            if (value == kStripEnd) {
                break;
            }
            if (value == kRunMarker) {
                const int count = bank_byte(prg, kRoomBank, at++, ok);
                const std::uint8_t repeated = bank_byte(prg, kRoomBank, at++, ok);
                screen.insert(screen.end(), static_cast<std::size_t>(count), repeated);
            } else {
                screen.push_back(value);
            }
        }
    }
    return ok && screen.size() == assets::kStaticScreenBytes;
}

// The view of a character, adding the views its inner exits lead to.
bool convert_view(const Prg &prg, std::uint8_t character, assets::Interiors &out) {
    if (std::any_of(out.views.begin(), out.views.end(),
                    [character](const auto &v) { return v.character == character; })) {
        return true;
    }
    bool ok = true;
    assets::RoomView view;
    view.character = character;
    const std::size_t entry = std::size_t{character} * 2;
    const std::uint16_t record = bank_word(prg, kRoomBank, kCharacterRecords + entry, ok);
    const std::uint8_t kind = bank_byte(prg, kRoomBank, record + 2, ok);
    view.dark = (kind & kDarkFlag) != 0;
    view.has_item = (kind & kItemKind) != 0;
    view.item_sprite = bank_byte(prg, kRoomBank, record + 1, ok);
    view.item = bank_byte(prg, kRoomBank, record + 3, ok);
    const bool talker = view.item >= kFirstTalker && view.item < kPastTalkers;
    const bool prisoner = view.item >= kFirstPrisoner && view.item < kPastPrisoners;
    if (!view.has_item && (talker || prisoner)) {
        view.occupant_sprite = view.item_sprite;
        view.item_sprite = 0;
    }
    const int speaker = view.item - kFirstTalker;
    if (!view.has_item && talker && speaker < kSpeakers) {
        view.greeting =
            bank_byte(prg, kRoomBank, kGreetings + static_cast<std::size_t>(speaker), ok);
    } else if (!view.has_item && talker && speaker < kSpeakers + kGivers) {
        const auto giver = static_cast<std::size_t>(speaker - kSpeakers);
        view.has_item = true;
        view.item_sprite = bank_byte(prg, kRoomBank, kGiftSprites + giver, ok);
        view.item = bank_byte(prg, kRoomBank, kGiftItems + giver, ok);
        view.greeting = kGiftGreetings[giver];
        view.farewell = kGiftGone;
    }
    const std::uint16_t map = fixed_word(prg, kViewMapTable + entry, ok);
    for (std::size_t i = 0; i < view.blocks.size(); ++i) {
        view.blocks[i] = bank_byte(prg, kRoomBank, map + i, ok);
    }
    const bool hidden_up = (bank_byte(prg, kRoomBank, record + 2, ok) & kHiddenRecordBits) != 0;
    view.flags = kind;
    const std::uint8_t target = bank_byte(prg, kRoomBank, record, ok);
    view.target_x = static_cast<std::uint8_t>(target & 0xF0);
    view.target_y = static_cast<std::uint8_t>(target << 4);
    if (view.item >= kFirstPrisoner && view.item < kPastPrisoners) {
        view.unlock_message = bank_byte(
            prg, kRoomBank, kThanks + static_cast<std::size_t>(view.item - kFirstPrisoner), ok);
    } else if (view.item == kFirstLock) {
        for (std::size_t i = 1; i <= kLockHints; ++i) {
            if (bank_byte(prg, kRoomBank, kLockHintViews + i, ok) == character) {
                view.unlock_message = bank_byte(prg, kRoomBank, kLockHintMessages + i, ok);
            }
        }
    } else if (view.item > kFirstLock && view.item < kAnnie) {
        view.unlocked_item = bank_byte(
            prg, kRoomBank, kLockedItems + static_cast<std::size_t>(view.item - kFirstLock), ok);
    }
    bool pool = false;
    for (std::size_t i = 0; i < kPoolCharacterCount; ++i) {
        pool = pool || bank_byte(prg, kRoomBank, kPoolCharacters + i, ok) == character;
    }
    // A mask of directions, then one entry for each. A way up that has to be opened, or leads
    // through a pool, has its entry even if its direction bit is clear.
    std::size_t at = bank_word(prg, kRoomBank, kExitTable + entry, ok);
    const std::uint8_t mask = bank_byte(prg, kRoomBank, at++, ok);
    view.ladder = (mask & 0x80) != 0   ? assets::kLadderHigh
                  : (mask & 0x40) != 0 ? assets::kLadderLow
                                       : assets::kLadderNone;
    std::vector<std::uint8_t> inner;
    for (int direction = 0; direction < assets::kDirections; ++direction) {
        const bool up = direction == static_cast<int>(assets::Direction::Up);
        const bool hidden = up && (hidden_up || (mask & kHiddenMaskBits) != 0);
        if ((mask >> direction & 1) == 0 && !hidden && !(up && pool)) {
            continue;
        }
        const std::uint8_t place = bank_byte(prg, kRoomBank, at++, ok);
        const std::uint8_t column = bank_byte(prg, kRoomBank, at++, ok);
        const std::uint8_t row = bank_byte(prg, kRoomBank, at++, ok);
        assets::Exit exit;
        exit.direction = static_cast<assets::Direction>(direction);
        exit.inner = column == kInnerExit;
        if (hidden) {
            exit.opening = assets::Opening::Hidden;
        } else if (up && pool) {
            exit.opening = assets::Opening::Pool;
        }
        if (exit.inner) {
            exit.target = row;
            inner.push_back(row);
        } else {
            exit.target = place & 0x0F;
            exit.area = place >> 4;
            exit.column = column;
            exit.row = row;
        }
        view.exits.push_back(exit);
    }
    if (!ok) {
        return false;
    }
    out.views.push_back(std::move(view));
    return std::all_of(inner.begin(), inner.end(),
                       [&prg, &out](std::uint8_t next) { return convert_view(prg, next, out); });
}

bool convert_messages(const Prg &prg, std::vector<std::vector<std::uint8_t>> &messages) {
    bool ok = true;
    for (int number = 0; ok && number < kMessageCount; ++number) {
        std::size_t at = bank_word(prg, kRoomBank,
                                   kMessageTable + 2 * static_cast<std::size_t>(number), ok);
        std::vector<std::uint8_t> message;
        while (ok && message.size() < kMaxMessage) {
            const std::uint8_t value = bank_byte(prg, kRoomBank, at++, ok);
            if (value == kMessageEnd) {
                break;
            }
            message.push_back(value);
        }
        messages.push_back(std::move(message));
    }
    return ok;
}

// Door records are "room and high bit of x, x and y, lock", in a list per area ended by $FF. A
// lock is the flag it sets and what opens it.
bool convert_doors(const Prg &prg, const std::vector<assets::Area> &areas,
                   std::vector<assets::Door> &doors) {
    bool ok = true;
    for (const assets::Area &area : areas) {
        const std::uint16_t lists = fixed_word(prg, kObjectTable + area.layer * 2, ok);
        std::size_t at = fixed_word(prg, lists + area.index * 2, ok);
        for (; ok && fixed_byte(prg, at, ok) != kEndOfList; at += 3) {
            const std::uint8_t first = fixed_byte(prg, at, ok);
            const std::uint8_t second = fixed_byte(prg, at + 1, ok);
            assets::Door door;
            door.layer = area.layer;
            door.area = area.index;
            door.x = static_cast<std::uint16_t>((first & 1) * 1024 + (second & 0xF8) * 4);
            door.y = static_cast<std::uint8_t>((second & 0x07) * 32);
            door.room = first >> 1;
            const std::uint8_t lock = fixed_byte(prg, at + 2, ok);
            door.lock = static_cast<std::uint8_t>(lock & 0x0F);
            door.flag = static_cast<std::uint8_t>(lock >> 4 & 0x03);
            doors.push_back(door);
        }
    }
    return ok;
}

// The finale's doors are drawn from lists of blocks (1:ABFC), and Annie moves by a table of
// records that ends with $FF.
constexpr std::uint16_t kDrawLists = 0xABFC;
constexpr int kFirstDoorList = 0x14;
constexpr std::uint16_t kTwinkleTable = 0x9B3B;
constexpr std::size_t kTwinkleBytes = 7;
constexpr std::size_t kMostTwinkles = 32;

bool convert_finale(const Prg &prg, assets::Finale &finale) {
    bool ok = true;
    for (std::size_t i = 0; i < assets::kDoorSteps && ok; ++i) {
        const std::uint16_t list =
            bank_word(prg, kRoomBank, kDrawLists + 2 * (kFirstDoorList + i), ok);
        finale.doors.push_back({bank_byte(prg, kRoomBank, list, ok),
                                bank_byte(prg, kRoomBank, list + 1U, ok)});
    }
    for (std::size_t i = 0; i < kMostTwinkles && ok; ++i) {
        std::size_t at = kTwinkleTable + kTwinkleBytes * i;
        assets::Twinkle twinkle;
        twinkle.delay = bank_byte(prg, kRoomBank, at++, ok);
        if (twinkle.delay == kEndOfList) {
            return ok;
        }
        for (assets::TwinkleSprite &sprite : twinkle.sprites) {
            sprite.id = bank_byte(prg, kRoomBank, at++, ok);
            sprite.y = bank_byte(prg, kRoomBank, at++, ok);
            sprite.x = bank_byte(prg, kRoomBank, at++, ok);
        }
        finale.twinkles.push_back(twinkle);
    }
    return false; // No end found.
}

// The sound driver's table and data, in the third bank up to the sprites that follow them, and
// its periods of the twelve notes.
constexpr int kSoundBank = 2;
constexpr std::uint16_t kSoundTablePointer = 0x8000;
constexpr std::uint16_t kSoundEnd = 0xA4F9;
constexpr std::uint16_t kNotePeriods = 0x863E;

constexpr std::uint16_t kThemeMusic = 0xF4D6; // In the fixed bank.
constexpr std::uint16_t kSecondTuneViews = 0x9C6C; // In the rooms' bank.
constexpr std::size_t kSecondTuneViewCount = 24;
constexpr std::uint16_t kHitSounds = 0xB4D3; // In the first bank.
constexpr std::size_t kHitSoundCount = 0x41;

bool convert_sound(std::span<const std::uint8_t> data, assets::SoundData &sound) {
    const Prg prg(data);
    bool ok = true;
    sound.base = bank_word(prg, kSoundBank, kSoundTablePointer, ok);
    if (!ok || sound.base >= kSoundEnd) {
        return false;
    }
    for (std::uint16_t address = sound.base; address < kSoundEnd && ok; ++address) {
        sound.bytes.push_back(bank_byte(prg, kSoundBank, address, ok));
    }
    for (std::size_t i = 0; i < sound.periods.size(); ++i) {
        // Unlike the pointers, the periods are stored with the high byte first.
        const std::uint16_t word = bank_word(prg, kSoundBank, kNotePeriods + 2 * i, ok);
        sound.periods[i] = static_cast<std::uint16_t>(word << 8 | word >> 8);
    }
    for (std::size_t i = 0; i < std::size_t{kThemeCount}; ++i) {
        sound.theme_music.push_back(fixed_byte(prg, kThemeMusic + i, ok));
    }
    for (std::size_t i = 0; i < kSecondTuneViewCount; ++i) {
        sound.second_tune_views.push_back(bank_byte(prg, kRoomBank, kSecondTuneViews + i, ok));
    }
    for (std::size_t i = 0; i < kHitSoundCount; ++i) {
        sound.hit_sounds.push_back(bank_byte(prg, 0, kHitSounds + i, ok));
    }
    return ok;
}

// The falling ceilings (7:F6FC), in the fixed bank: a block and a row for each frame of a fall,
// then the blocks' attributes and tiles.
constexpr std::uint16_t kFallBlockOfStep = 0xF878;
constexpr std::uint16_t kFallRowOfStep = 0xF8E6; // Words: offsets in the name table.
constexpr std::uint16_t kFallAttributes = 0xF9CA;
constexpr std::uint16_t kFallTiles = 0xF94A;
constexpr std::size_t kFallSteps = 0x32;
constexpr std::size_t kFallBlocks = 8;
constexpr int kNameTableWidth = 32;

bool convert_ceiling(std::span<const std::uint8_t> data, assets::CeilingFall &ceiling) {
    const Prg prg(data);
    bool ok = true;
    ceiling.blocks.resize(kFallBlocks);
    for (std::size_t i = 0; i < kFallBlocks; ++i) {
        assets::FallBlock &block = ceiling.blocks[i];
        for (std::size_t tile = 0; tile < block.tiles.size(); ++tile) {
            block.tiles[tile] = fixed_byte(prg, kFallTiles + i * block.tiles.size() + tile, ok);
        }
        block.attribute = fixed_byte(prg, kFallAttributes + i, ok);
    }
    for (std::size_t i = 0; i < kFallSteps; ++i) {
        const int offset = fixed_word(prg, kFallRowOfStep + 2 * i, ok);
        ceiling.steps.push_back({fixed_byte(prg, kFallBlockOfStep + i, ok),
                                 static_cast<std::uint8_t>(offset / kNameTableWidth)});
    }
    return ok;
}

bool convert_interiors(std::span<const std::uint8_t> data, assets::AssetPack &pack) {
    const Prg prg(data);
    assets::Interiors &out = pack.interiors;
    bool ok = convert_room_screen(prg, out.screen);
    for (int number = 0; ok && number < kRoomCount; ++number) {
        const int kind = fixed_byte(prg, kRoomKindTable + static_cast<std::size_t>(number), ok);
        if (kind < kFirstRoomKind ||
            kind - kFirstRoomKind >= static_cast<int>(kRoomPalettes.size())) {
            return false;
        }
        assets::Room room;
        room.graphics_set = static_cast<std::uint8_t>(kind);
        room.palette_id = kRoomPalettes[static_cast<std::size_t>(kind - kFirstRoomKind)];
        room.character =
            bank_byte(prg, kRoomBank, kRoomCharacters + static_cast<std::size_t>(number), ok);
        for (std::size_t i = 0; i < kFacingRoomCount; ++i) {
            room.faces_viewer =
                room.faces_viewer || bank_byte(prg, kRoomBank, kFacingRooms + i, ok) == number;
        }
        room.hint =
            bank_byte(prg, kRoomBank, kRoomHints + static_cast<std::size_t>(number), ok);
        out.rooms.push_back(room);
        ok = ok && convert_view(prg, room.character, out);
    }
    ok = ok && convert_view(prg, assets::kFinaleView, out) && convert_finale(prg, pack.story.finale);
    std::size_t blocks = 0;
    for (const auto &pair : pack.story.finale.doors) {
        for (const std::uint8_t id : pair) {
            blocks = std::max(blocks, std::size_t{id} + 1);
        }
    }
    for (const assets::RoomView &view : out.views) {
        for (const std::uint8_t id : view.blocks) {
            blocks = std::max(blocks, std::size_t{id} + 1);
        }
    }
    for (std::size_t i = 0; ok && i < kPatchCount; ++i) {
        const std::uint16_t pair = bank_word(prg, kRoomBank, kPatchTable + 2 * i, ok);
        out.patches.push_back({bank_byte(prg, kRoomBank, pair, ok),
                               bank_byte(prg, kRoomBank, pair + 1U, ok)});
        for (const std::uint8_t id : out.patches.back()) {
            blocks = std::max(blocks, std::size_t{id} + 1);
        }
    }
    for (std::size_t i = 0; ok && i < kDigitCount; ++i) {
        out.digits.push_back(bank_byte(prg, kRoomBank, kDigitTiles + i, ok));
    }
    // Each tool's name is one video script: an address on screen and the tiles.
    for (const std::uint8_t script : kLabelScripts) {
        std::size_t at = fixed_word(prg, kScriptTable + 2 * std::size_t{script}, ok);
        const int high = fixed_byte(prg, at, ok);
        const int address = (high << 8 | fixed_byte(prg, at + 1, ok)) - 0x2000;
        assets::Label label;
        label.column = static_cast<std::uint8_t>(address % 32);
        label.row = static_cast<std::uint8_t>(address / 32);
        for (at += 2; ok && label.tiles.size() < 32; ++at) {
            const std::uint8_t tile = fixed_byte(prg, at, ok);
            if (tile >= 0xFD) {
                break;
            }
            label.tiles.push_back(tile);
        }
        out.labels.push_back(std::move(label));
    }
    for (std::size_t id = 0; ok && id < blocks; ++id) {
        assets::Block block;
        block.attribute = bank_byte(prg, kRoomBank, kViewAttributes + id, ok);
        for (std::size_t tile = 0; tile < block.tiles.size(); ++tile) {
            block.tiles[tile] =
                bank_byte(prg, kRoomBank, kViewBlockTable + id * block.tiles.size() + tile, ok);
        }
        out.blocks.push_back(block);
    }
    return ok && convert_messages(prg, out.messages) && convert_doors(prg, pack.areas, out.doors);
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

// A list of "column, row, type" records, ended by $FF, in the fixed bank.
// Records of two bytes: the page before which it holds and the row, then the column. There is no
// end mark: the list ends with a page beyond the area.
bool convert_restarts(const Prg &prg, int layer, int index, assets::Area &area) {
    bool ok = true;
    const std::uint16_t lists =
        fixed_word(prg, kRestartTables + 2 * static_cast<std::size_t>(layer), ok);
    const std::size_t list = fixed_word(prg, lists + 2 * static_cast<std::size_t>(index), ok);
    const int last_page = area.first_screen + static_cast<int>(area.screens.size()) - 1;
    for (int i = 0; ok && i < kMaxRestarts; ++i) {
        const std::size_t at = list + 2 * static_cast<std::size_t>(i);
        const std::uint8_t place = fixed_byte(prg, at, ok);
        const std::uint8_t column = fixed_byte(prg, at + 1, ok);
        const assets::Restart restart{static_cast<std::uint8_t>(place >> 4),
                                      static_cast<std::uint16_t>(column * 16),
                                      static_cast<std::uint8_t>((place & 0x0F) * 16)};
        area.restarts.push_back(restart);
        if (restart.page > last_page) {
            break;
        }
    }
    return ok;
}

bool convert_platforms(const Prg &prg, std::uint16_t at, assets::Area &area) {
    bool ok = true;
    for (;; at = static_cast<std::uint16_t>(at + 3)) {
        const std::uint8_t column = fixed_byte(prg, at, ok);
        if (!ok || column == kListEnd) {
            return ok;
        }
        assets::PlatformSpawn platform;
        platform.x = static_cast<std::uint16_t>(column * kPlatformColumnWidth);
        platform.y = fixed_byte(prg, at + 1U, ok);
        platform.type = fixed_byte(prg, at + 2U, ok);
        if (platform.type < assets::kFirstPlatformType ||
            platform.type > assets::kLastPlatformType) {
            return false;
        }
        area.platforms.push_back(platform);
    }
}

// Records "column / 8, row, type, slot and parameter", ended by $FF, in the enemy bank.
bool convert_enemies(const Prg &prg, std::uint16_t table, int layer, int index,
                     std::vector<assets::EnemySpawn> &out) {
    bool ok = true;
    const std::size_t layers = kEnemyLayerOffsets;
    const int offset =
        bank_byte(prg, kEnemyBank, layers + static_cast<std::size_t>(layer), ok) + 2 * index;
    std::uint16_t at = bank_word(prg, kEnemyBank, table + static_cast<std::size_t>(offset), ok);
    for (;; at = static_cast<std::uint16_t>(at + 4)) {
        const std::uint8_t column = bank_byte(prg, kEnemyBank, at, ok);
        if (!ok || column == kListEnd) {
            return ok;
        }
        assets::EnemySpawn enemy;
        enemy.x = static_cast<std::uint16_t>(column * kEnemyColumnWidth);
        enemy.y = bank_byte(prg, kEnemyBank, at + 1U, ok);
        enemy.type = bank_byte(prg, kEnemyBank, at + 2U, ok);
        const std::uint8_t last = bank_byte(prg, kEnemyBank, at + 3U, ok);
        enemy.slot = static_cast<std::uint8_t>(last >> 6);
        enemy.parameter = static_cast<std::uint8_t>(last & 0x3F);
        if (enemy.type > assets::kLastEnemyType) {
            return false;
        }
        out.push_back(enemy);
    }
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
            if (!convert_platforms(prg, fixed_word(prg, first + 4 * i + 2, ok), area)) {
                return false;
            }
            if (!convert_restarts(prg, layer, index, area) ||
                !convert_enemies(prg, kDwellerTable, layer, index, area.dwellers) ||
                !convert_enemies(prg, kIntruderTable, layer, index, area.intruders)) {
                return false;
            }
            out.push_back(std::move(area));
        }
    }
    return ok;
}

// The still screens of the title, the copyright page and the menu. Each is a screen of strips
// (7:DEA3 holds, per screen, a pointer to four strip pointers; the strips are in bank 6) with
// text from video scripts written over it, and the palettes of two scripts.
constexpr int kStillBank = 6;
constexpr std::uint16_t kStillScreens = 0xDEA3;
constexpr std::size_t kTitleScreen = 2;      // Offsets in that table.
constexpr std::size_t kCopyrightScreen = 0;  // Also the empty screen under the menu.
constexpr std::uint8_t kTitleText = 1;       // PUSH START KEY.
constexpr std::uint8_t kTitlePalette = 6;    // 32 colours, the only ones with sprites.
constexpr std::uint8_t kCopyrightText = 0x4B;
constexpr std::uint8_t kCopyrightPalette = 0x4C;
constexpr std::uint8_t kMenuText = 0x45;     // START and CONTINUE.
constexpr std::uint8_t kBlankStart = 0x48;   // START written as blanks, to make it blink.
constexpr std::uint16_t kNametable = 0x2000;

std::uint8_t mapped_byte(const Prg &prg, int bank, std::size_t address, bool &ok) {
    return address >= 0xC000 ? fixed_byte(prg, address, ok) : bank_byte(prg, bank, address, ok);
}

struct Packet {
    std::uint16_t address = 0;
    std::vector<std::uint8_t> data;
};

std::vector<Packet> read_script(const Prg &prg, std::uint8_t id, bool &ok) {
    std::vector<Packet> packets;
    std::size_t at = fixed_word(prg, kScriptTable + 2 * static_cast<std::size_t>(id), ok);
    while (ok) {
        const std::uint8_t high = fixed_byte(prg, at, ok);
        if (high >= 0xFD) {
            break;
        }
        Packet packet;
        packet.address = static_cast<std::uint16_t>(high << 8 | fixed_byte(prg, at + 1, ok));
        at += 2;
        while (ok && fixed_byte(prg, at, ok) < 0xFD) {
            packet.data.push_back(fixed_byte(prg, at++, ok));
        }
        packets.push_back(std::move(packet));
        if (fixed_byte(prg, at, ok) != 0xFD) {
            break;
        }
        ++at;
    }
    return packets;
}

bool convert_still(const Prg &prg, std::size_t table_offset, int bank,
                   std::vector<std::uint8_t> &screen) {
    bool ok = true;
    const std::size_t list = fixed_word(prg, kStillScreens + table_offset, ok);
    for (int strip = 0; strip < kStripCount && ok; ++strip) {
        const std::size_t entry = list + 2 * static_cast<std::size_t>(strip);
        std::size_t at = mapped_byte(prg, bank, entry, ok) |
                         static_cast<std::size_t>(mapped_byte(prg, bank, entry + 1, ok)) << 8;
        while (ok && screen.size() < 2 * assets::kStaticScreenBytes) {
            const std::uint8_t value = mapped_byte(prg, bank, at++, ok);
            if (value == kStripEnd) {
                break;
            }
            if (value == kRunMarker) {
                const int count = mapped_byte(prg, bank, at++, ok);
                const std::uint8_t repeated = mapped_byte(prg, bank, at++, ok);
                screen.insert(screen.end(), static_cast<std::size_t>(count == 0 ? 256 : count),
                              repeated);
            } else {
                screen.push_back(value);
            }
        }
    }
    if (!ok || screen.size() < assets::kStaticScreenBytes) {
        return false;
    }
    screen.resize(assets::kStaticScreenBytes); // The rest is the second screen, left empty.
    return true;
}

// Writes the text packets of a script over the screen, as blanks when `blank`.
bool write_text(const Prg &prg, std::uint8_t script, bool blank, std::vector<std::uint8_t> &screen) {
    bool ok = true;
    for (const Packet &packet : read_script(prg, script, ok)) {
        if (packet.address < kNametable ||
            packet.address - kNametable + packet.data.size() > assets::kStaticScreenBytes) {
            return false;
        }
        for (std::size_t i = 0; i < packet.data.size(); ++i) {
            screen[packet.address - kNametable + i] = blank ? 0 : packet.data[i];
        }
    }
    return ok;
}

bool palette_of(const Prg &prg, std::uint8_t script, std::vector<std::uint8_t> &colors) {
    bool ok = true;
    const std::vector<Packet> packets = read_script(prg, script, ok);
    if (!ok || packets.empty() || packets[0].address != kPaletteAddress) {
        return false;
    }
    colors = packets[0].data;
    return colors.size() == 16 || colors.size() == assets::kPictureColors;
}

bool convert_pictures(std::span<const std::uint8_t> data, assets::AssetPack &pack) {
    const Prg prg(data);
    std::vector<std::uint8_t> title_colors;
    std::vector<std::uint8_t> copyright_colors;
    if (!palette_of(prg, kTitlePalette, title_colors) || title_colors.size() != 32 ||
        !palette_of(prg, kCopyrightPalette, copyright_colors)) {
        return false;
    }
    // The page's palette sets the background only: the sprites keep the title's colours.
    copyright_colors.resize(assets::kPictureColors);
    std::copy(title_colors.begin() + 16, title_colors.end(), copyright_colors.begin() + 16);

    const auto make = [&](std::uint8_t id, std::size_t table, std::vector<std::uint8_t> sets,
                          const std::vector<std::uint8_t> &colors, std::uint8_t text,
                          std::uint8_t blanked) {
        assets::Picture picture;
        picture.id = id;
        picture.sets = std::move(sets);
        picture.colors = colors;
        if (!convert_still(prg, table, kStillBank, picture.screen) ||
            !write_text(prg, text, false, picture.screen) ||
            (blanked != 0 && !write_text(prg, blanked, true, picture.screen))) {
            return false;
        }
        pack.pictures.push_back(std::move(picture));
        return true;
    };
    return make(assets::kTitlePicture, kTitleScreen, {0, 1}, title_colors, kTitleText, 0) &&
           make(assets::kCopyrightPicture, kCopyrightScreen, {0, 1}, copyright_colors,
                kCopyrightText, 0) &&
           make(assets::kMenuPicture, kCopyrightScreen, {0, 1, 0}, copyright_colors, kMenuText, 0) &&
           make(assets::kMenuBlinkPicture, kCopyrightScreen, {0, 1, 0}, copyright_colors,
                kMenuText, kBlankStart);
}

// The screens of the game over, the password and the ending, their typed pages and the marks
// that scramble the password.
constexpr std::size_t kGameOverScreen = 6; // Offsets in the table of still screens.
constexpr std::size_t kEndingScreen = 8;
constexpr std::size_t kPasswordScreen = 10;
constexpr std::uint8_t kGameOverColors = 0x31;
constexpr std::uint8_t kLastColors = 0x05; // White on black.
constexpr std::uint8_t kLastText = 0x26; // Written on black after the ending.
constexpr std::uint8_t kStartText = 0x25; // And before a game goes on.
constexpr std::uint8_t kEndingColors = 0x32;
constexpr std::uint8_t kPasswordColors = 0x49;
constexpr std::uint8_t kGameOverSet = 0x11;
constexpr std::uint8_t kEndingSet = 0x12;
constexpr std::uint8_t kPasswordSet = 0x13;
constexpr std::uint8_t kStoryDrop = 12; // 7:CD91 scrolls to $E4 of 240 rows.
constexpr int kPasswordBank = 5; // Where its strips are; the others are with the title.
constexpr std::uint16_t kPageTable = 0xFAF6;
constexpr std::uint16_t kPageClears = 0xFB00; // A script for each page.
constexpr std::uint16_t kEndOfPage = 0xFFFF;
constexpr std::uint16_t kPasswordLine = 0xFEFF;
constexpr std::uint8_t kEndOfLine = 0xFE;
constexpr std::uint8_t kEndOfText = 0xFF;
constexpr std::size_t kMostLines = 64;
constexpr std::array<std::uint8_t, assets::kTalkStamps> kFratelliTalk{0x2F, 0x30, 0x2B,
                                                                      0x2C, 0x2D, 0x2E};
constexpr std::array<std::uint8_t, assets::kTalkStamps> kNarratorTalk{0x37, 0x38, 0x33,
                                                                      0x34, 0x35, 0x36};
// In the second bank: eight pointers, indexed by the seed, to the marks as the encoder reads them.
constexpr std::size_t kMarkBank = 1;
constexpr std::uint16_t kMarkTable = 0x988E;

bool script_stamp(const Prg &prg, std::uint8_t script, assets::Stamp &stamp) {
    bool ok = true;
    for (const Packet &packet : read_script(prg, script, ok)) {
        if (packet.address < kNametable ||
            packet.address - kNametable + packet.data.size() > assets::kStaticScreenBytes) {
            return false;
        }
        for (std::size_t i = 0; i < packet.data.size(); ++i) {
            stamp.push_back({static_cast<std::uint16_t>(packet.address - kNametable + i),
                             packet.data[i]});
        }
    }
    return ok;
}

bool convert_pages(const Prg &prg, assets::Story &story) {
    bool ok = true;
    for (std::size_t n = 0; n < assets::kPages && ok; ++n) {
        assets::Page page;
        const std::size_t list = fixed_word(prg, kPageTable + 2 * n, ok);
        ok = ok && script_stamp(prg, fixed_byte(prg, kPageClears + n, ok), page.clear);
        for (std::size_t i = 0; ok && i < kMostLines; ++i) {
            std::size_t at = fixed_word(prg, list + 4 * i, ok);
            if (at == kEndOfPage) {
                break;
            }
            const std::size_t address = fixed_word(prg, list + 4 * i + 2, ok);
            if (address < kNametable || address - kNametable >= assets::kStaticScreenBytes) {
                return false;
            }
            assets::PageLine line;
            line.cell = static_cast<std::uint16_t>(address - kNametable);
            line.password = at == kPasswordLine;
            while (ok && !line.password && line.text.size() < 32) {
                const std::uint8_t value = fixed_byte(prg, at++, ok);
                if (value == kEndOfLine || value == kEndOfText) {
                    line.clears = value == kEndOfText;
                    break;
                }
                line.text.push_back(value);
            }
            page.lines.push_back(std::move(line));
        }
        story.pages.push_back(std::move(page));
    }
    return ok;
}

bool convert_story(std::span<const std::uint8_t> data, assets::AssetPack &pack) {
    const Prg prg(data);
    assets::Story &story = pack.story;
    bool ok = convert_pages(prg, story);
    for (std::size_t i = 0; i < assets::kTalkStamps && ok; ++i) {
        ok = script_stamp(prg, kFratelliTalk[i], story.fratelli_talk.emplace_back()) &&
             script_stamp(prg, kNarratorTalk[i], story.narrator_talk.emplace_back());
    }
    for (std::size_t i = 0; i < story.password_marks.size() && ok; ++i) {
        const auto row = prg.word(prg_offset(kMarkBank, kMarkTable) + 2 * i);
        ok = row.has_value();
        for (std::size_t k = 0; k < assets::kPasswordPlaces && ok; ++k) {
            const auto mark = prg.byte(prg_offset(kMarkBank, *row) + k);
            ok = mark.has_value();
            if (ok) {
                story.password_marks[i][k] = *mark;
            }
        }
    }

    // The sprites on these screens, where there are any, keep the title's colours.
    std::vector<std::uint8_t> sprite_colors;
    for (const assets::Picture &picture : pack.pictures) {
        if (picture.id == assets::kTitlePicture) {
            sprite_colors.assign(picture.colors.begin() + 16, picture.colors.end());
        }
    }
    const auto make = [&](std::uint8_t id, std::size_t table, int bank, std::uint8_t set,
                          std::uint8_t script) {
        std::vector<std::uint8_t> colors;
        assets::Picture picture;
        picture.id = id;
        picture.sets = {0, 1, set};
        if (sprite_colors.empty() || !palette_of(prg, script, colors) ||
            !convert_still(prg, table, bank, picture.screen)) {
            return false;
        }
        if (colors.size() < assets::kPictureColors) {
            colors.insert(colors.end(), sprite_colors.begin(), sprite_colors.end());
        }
        picture.colors = std::move(colors);
        // The two told screens are shown scrolled.
        picture.drop = id == assets::kPasswordPicture ? 0 : kStoryDrop;
        pack.pictures.push_back(std::move(picture));
        return true;
    };
    assets::Picture last;
    last.id = assets::kLastPicture;
    last.sets = {0, 1};
    last.screen.assign(assets::kStaticScreenBytes, 0);
    assets::Picture start = last;
    start.id = assets::kStartPicture;
    ok = ok && palette_of(prg, kLastColors, start.colors) &&
         write_text(prg, kStartText, false, start.screen);
    if (ok) {
        start.colors.resize(assets::kPictureColors, start.colors.front());
        pack.pictures.push_back(std::move(start));
    }
    ok = ok && palette_of(prg, kLastColors, last.colors) &&
         write_text(prg, kLastText, false, last.screen);
    if (ok) {
        last.colors.resize(assets::kPictureColors, last.colors.front()); // No sprites here.
        pack.pictures.push_back(std::move(last));
    }

    return ok && make(assets::kPasswordPicture, kPasswordScreen, kPasswordBank, kPasswordSet,
                      kPasswordColors) &&
           make(assets::kGameOverPicture, kGameOverScreen, kStillBank, kGameOverSet,
                kGameOverColors) &&
           make(assets::kEndingPicture, kEndingScreen, kStillBank, kEndingSet, kEndingColors);
}

// The pause screen: frames drawn by code, titles and the lives' face from scripts, then what is
// owned, stamped over it by tables of the fixed bank.
constexpr std::uint8_t kPauseColors = 0x1D;
constexpr std::uint8_t kPauseTitles = 0x1E;
constexpr std::uint8_t kPauseLives = 0x27;
constexpr std::array<std::uint8_t, 2> kMapNames{0x0B, 0x0C};
constexpr std::uint16_t kIconRecords = 0xDCDB;
constexpr std::array<int, 7> kIconCounts{3, 2, 6, 4, 3, 3, 3}; // Records, in the stamps' order:
constexpr std::array<std::size_t, 7> kIconStamps{
    assets::kStampWeapons,   assets::kStampSubWeapons,  assets::kStampTools,
    assets::kStampEquipment, assets::kStampShoes,       assets::kStampGoonies,
    assets::kStampGoonies + 3};
constexpr std::uint16_t kCurrentRecords = 0xDD9D;
constexpr std::uint16_t kCurrentPlaces = 0xDD8B; // Two rows and the attribute, per box.
constexpr std::uint16_t kMapLists = 0xDBE2;
constexpr std::uint16_t kCursorColumns = 0xD8AE;
constexpr std::uint16_t kCursorRows = 0xD8B6;
constexpr std::uint8_t kMapSquare = 0x5D;
constexpr std::uint8_t kMapGoonie = 0x5F;

void add_cell(assets::Stamp &stamp, int address, std::uint8_t value, bool &ok) {
    const int offset = address - kNametable;
    if (offset < 0 || offset >= static_cast<int>(assets::kStaticScreenBytes)) {
        ok = false;
        return;
    }
    stamp.push_back({static_cast<std::uint16_t>(offset), value});
}

// Addresses in these tables are stored high byte first.
int screen_address(const Prg &prg, std::size_t at, bool &ok) {
    const int high = fixed_byte(prg, at, ok);
    return high << 8 | fixed_byte(prg, at + 1, ok);
}

// A frame as the original draws it: corners and edge of the two horizontal sides.
void draw_frame(std::vector<std::uint8_t> &screen) {
    struct Line {
        int address;
        int length;
        bool bottom;
    };
    struct Side {
        int address;
        int length;
    };
    constexpr std::array<Line, 10> kLines{{{0x2141, 6, false},  {0x2241, 6, true},
                                           {0x208D, 12, false}, {0x216D, 12, true},
                                           {0x218A, 16, false}, {0x232A, 16, true},
                                           {0x2261, 6, false},  {0x2301, 6, true},
                                           {0x2081, 8, false},  {0x2101, 8, true}}};
    constexpr std::array<Side, 10> kSides{{{0x2161, 7}, {0x2168, 7}, {0x20AD, 6}, {0x20BA, 6},
                                           {0x21AA, 12}, {0x21BB, 12}, {0x2281, 4}, {0x2288, 4},
                                           {0x20A1, 3}, {0x20AA, 3}}};
    constexpr std::uint8_t kCorner = 0x43;
    constexpr std::uint8_t kEdge = 0x47;
    constexpr std::uint8_t kEndCorner = 0x45;
    constexpr std::uint8_t kSide = 0x48;
    for (const Line &line : kLines) {
        auto at = static_cast<std::size_t>(line.address - kNametable);
        screen[at++] = static_cast<std::uint8_t>(kCorner + (line.bottom ? 1 : 0));
        for (int i = 0; i < line.length; ++i) {
            screen[at++] = kEdge;
        }
        screen[at] = static_cast<std::uint8_t>(kEndCorner + (line.bottom ? 1 : 0));
    }
    for (const Side &side : kSides) {
        for (int i = 0; i < side.length; ++i) {
            screen[static_cast<std::size_t>(side.address - kNametable + 32 * i)] = kSide;
        }
    }
}

bool convert_icons(const Prg &prg, std::vector<std::uint8_t> &screen, assets::PauseScreen &out) {
    bool ok = true;
    for (std::size_t record = 0; record < kIconCounts.size(); ++record) {
        std::size_t at = fixed_word(prg, kIconRecords + 2 * record, ok);
        for (int row = 0; row < 2; ++row) {
            const int address = screen_address(prg, at, ok);
            at += 2;
            for (int cell = 0; ok && cell < 2 * kIconCounts[record]; ++cell) {
                add_cell(out.stamps[kIconStamps[record] + static_cast<std::size_t>(cell / 2)],
                         address + cell, fixed_byte(prg, at++, ok), ok);
            }
        }
        // The colours of the boxes, whatever is in them.
        const int attributes = screen_address(prg, at, ok);
        at += 2;
        for (int i = 0; ok && fixed_byte(prg, at, ok) != 0xFF; ++i, ++at) {
            const int offset = attributes - kNametable + i;
            if (offset < 0 || offset >= static_cast<int>(screen.size())) {
                return false;
            }
            screen[static_cast<std::size_t>(offset)] = fixed_byte(prg, at, ok);
        }
    }
    return ok;
}

bool convert_current_icons(const Prg &prg, assets::PauseScreen &out) {
    bool ok = true;
    for (std::size_t item = 0; item < 9; ++item) {
        // The box of the weapon, of the sub-weapon, of the shoes; the suit is a weapon.
        const std::size_t box = item < 3 || item == 8 ? 0 : item < 5 ? 1 : 2;
        assets::Stamp &stamp = out.stamps[assets::kStampCurrent + item];
        std::size_t at = fixed_word(prg, kCurrentRecords + 2 * item, ok);
        for (std::size_t row = 0; row < 3; ++row) {
            const int address = screen_address(prg, kCurrentPlaces + 6 * box + 2 * row, ok);
            for (int i = 0; ok && (row < 2 ? i < 2 : fixed_byte(prg, at, ok) != 0xFF); ++i) {
                add_cell(stamp, address + i, fixed_byte(prg, at++, ok), ok);
            }
        }
    }
    return ok;
}

// A list of runs "address, length" of one tile, ended by $FF.
void add_runs(const Prg &prg, std::size_t at, std::uint8_t tile, assets::Stamp &stamp, bool &ok) {
    for (; ok && fixed_byte(prg, at, ok) != 0xFF; at += 3) {
        const int address = screen_address(prg, at, ok);
        for (int i = 0; ok && i < fixed_byte(prg, at + 2, ok); ++i) {
            add_cell(stamp, address + i, tile, ok);
        }
    }
}

bool convert_pause_map(const Prg &prg, std::size_t areas, assets::PauseScreen &out) {
    bool ok = true;
    // Tables of lists: 0 and 1 the squares, 2 the player by area, 4 and 5 the Goonies.
    const auto list = [&](std::size_t table, std::size_t index) -> std::size_t {
        const std::size_t first = fixed_word(prg, kMapLists + 2 * table, ok);
        return fixed_word(prg, first + 2 * index, ok);
    };
    add_runs(prg, list(0, 0), kMapSquare, out.stamps[assets::kStampFrontMap], ok);
    add_runs(prg, list(1, 0), kMapSquare, out.stamps[assets::kStampBackMap], ok);
    for (std::size_t area = 0; ok && area < areas; ++area) {
        out.spots.push_back(
            static_cast<std::uint16_t>(screen_address(prg, list(2, area), ok) - kNametable));
    }
    // By Goonie: which table and entry.
    constexpr std::array<std::array<std::size_t, 2>, 6> kMarks{
        {{5, 0}, {4, 0}, {5, 1}, {5, 2}, {5, 3}, {4, 1}}};
    for (std::size_t goonie = 0; goonie < kMarks.size(); ++goonie) {
        add_runs(prg, list(kMarks[goonie][0], kMarks[goonie][1]), kMapGoonie,
                 out.stamps[assets::kStampLocated + goonie], ok);
    }
    return ok;
}

bool convert_pause(std::span<const std::uint8_t> data, assets::AssetPack &pack) {
    const Prg prg(data);
    assets::PauseScreen &out = pack.pause;
    out.stamps.resize(assets::kPauseStamps);
    assets::Picture picture;
    picture.id = assets::kPausePicture;
    picture.sets = {0, 1, 0};
    picture.screen.assign(assets::kStaticScreenBytes, 0);
    draw_frame(picture.screen);
    bool ok = write_text(prg, kPauseTitles, false, picture.screen) &&
              write_text(prg, kPauseLives, false, picture.screen);
    std::vector<std::uint8_t> colors;
    ok = ok && palette_of(prg, kPauseColors, colors);
    colors.resize(assets::kPictureColors, 0x0F); // The sprites keep the area's colours.
    picture.colors = colors;
    ok = ok && convert_icons(prg, picture.screen, out) && convert_current_icons(prg, out);
    for (std::size_t side = 0; ok && side < kMapNames.size(); ++side) {
        for (const Packet &packet : read_script(prg, kMapNames[side], ok)) {
            for (std::size_t i = 0; i < packet.data.size(); ++i) {
                add_cell(out.stamps[assets::kStampFront + side],
                         packet.address + static_cast<int>(i), packet.data[i], ok);
            }
        }
    }
    std::size_t areas = 0;
    for (const assets::Area &area : pack.areas) {
        areas = std::max(areas, std::size_t{area.index} + 1);
    }
    ok = ok && convert_pause_map(prg, areas, out);
    for (std::size_t i = 0; ok && i < assets::kPauseCursors; ++i) {
        out.cursors.push_back(
            {fixed_byte(prg, kCursorColumns + i, ok), fixed_byte(prg, kCursorRows + i, ok)});
    }
    pack.pictures.push_back(std::move(picture));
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

ConvertResult convert(const Rom &rom, const Progress &progress) {
    const auto tell = [&progress](std::string_view what) {
        if (progress) {
            progress(what);
        }
    };
    assets::AssetPack pack;
    pack.source_hash = rom.hash;
    tell("Unpacking the graphics");
    for (int index = 0; index < kSetCount; ++index) {
        auto set = convert_set(rom.prg, index);
        if (!set) {
            return fail("invalid data in graphics set " + std::to_string(index));
        }
        pack.graphics_sets.push_back(std::move(*set));
    }
    tell("Mixing the colors");
    if (!convert_palettes(rom.prg, pack.palettes)) {
        return fail("invalid palette data");
    }
    tell("Drawing the map of the caves");
    if (!convert_themes(rom.prg, pack.themes) || !convert_areas(rom.prg, pack.areas)) {
        return fail("invalid room data");
    }
    tell("Opening the doors of the houses");
    if (!convert_interiors(rom.prg, pack)) {
        return fail("invalid first-person room data");
    }
    tell("Waking up the creatures");
    if (!convert_animations(rom.prg, pack) || !convert_lone_sprites(rom.prg, pack)) {
        return fail("invalid sprite data");
    }
    tell("Tuning the music and the story");
    if (!convert_pictures(rom.prg, pack) || !convert_story(rom.prg, pack) ||
        !convert_sound(rom.prg, pack.sound) || !convert_ceiling(rom.prg, pack.ceiling) || !convert_demos(rom.prg, pack.demos)) {
        return fail("invalid title data");
    }
    if (!convert_pause(rom.prg, pack)) {
        return fail("invalid pause menu data");
    }
    tell("Checking the treasure");
    // The loader also checks every reference between themes, areas and graphics.
    if (!assets::deserialize(assets::serialize(pack)).pack) {
        return fail("inconsistent data in the ROM");
    }
    return {std::move(pack), {}};
}

} // namespace gd::import
