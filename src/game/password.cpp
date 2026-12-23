#include "game/password.hpp"

#include <algorithm>
#include <bit>

namespace gd::game {
namespace {

// The symbols as the original builds them, before the three it leaves as blanks between the
// groups are taken out. Index 0 and the last are checksums, 7 is the seed.
constexpr std::size_t kLaidOut = assets::kPasswordPlaces;
constexpr std::array<std::size_t, kPasswordLength> kPlaces{0, 1,  2,  4,  5,  6,  7,
                                                           9, 10, 11, 13, 14, 15, 16};
constexpr std::size_t kSeed = 7;
constexpr std::size_t kFirstSum = 8; // The first checksum covers the symbols before this one,
constexpr std::size_t kLast = 16;    // the second those from the seed to here.
constexpr std::uint8_t kSumBits = 0x1F;
constexpr std::uint8_t kNoFirstSum = 0x2C; // What a checksum of nothing is written as.
constexpr std::uint8_t kNoSecondSum = 0x27;
// A zero is written as one of two symbols, and a mark moves a value into a third range.
constexpr std::uint8_t kZeroPlain = 0x27;
constexpr std::uint8_t kZeroMarked = 0x2C;
constexpr std::uint8_t kHighBit = 0x10;
constexpr std::uint8_t kThirdRange = 0x20;
constexpr int kSeedBase = 0x10;
constexpr int kBoxStep = 5; // Ammunition a box adds,
constexpr int kMostBoxes = 4;
constexpr int kKeyStep = 2; // and keys a holder does.
constexpr int kPrizeCountdown = 0x30;
constexpr int kRepeatMask = 7;

// The seed, the separators and the checksums are written as they are.
[[nodiscard]] bool plain(std::size_t i) {
    return i == 0 || i == kSeed || i == kFirstSum || i == kLast;
}

[[nodiscard]] std::uint8_t checksum(const std::array<std::uint8_t, kLaidOut> &symbols,
                                    std::size_t from, std::size_t to, std::uint8_t nothing) {
    int sum = 0;
    for (std::size_t i = from; i < to; ++i) {
        sum += symbols[i];
    }
    const auto low = static_cast<std::uint8_t>(sum & kSumBits);
    return low == 0 ? nothing : low;
}

[[nodiscard]] std::uint8_t scramble(std::uint8_t value, bool marked) {
    const int low = value & 0x0F;
    if (low == (kZeroPlain & 0x0F) || low == (kZeroMarked & 0x0F)) {
        return value; // These would read as a zero.
    }
    const bool high = (value & kHighBit) != 0;
    if (high == marked) {
        return value;
    }
    return static_cast<std::uint8_t>(low | kThirdRange);
}

[[nodiscard]] std::uint8_t unscramble(std::uint8_t value, bool marked) {
    if (value == kZeroPlain || value == kZeroMarked) {
        return 0;
    }
    if ((value & kThirdRange) == 0) {
        return value;
    }
    return static_cast<std::uint8_t>((value & 0x0F) | (marked ? 0 : kHighBit));
}

} // namespace

PasswordLine password_line(const Password &password) {
    PasswordLine line{};
    for (std::size_t i = 0; i < kPasswordLength; ++i) {
        line[kPlaces[i]] = password[i];
    }
    return line;
}

bool step_password_entry(PasswordEntry &entry, InputFrame held, InputFrame pressed) {
    constexpr int kEnd = static_cast<int>(kPasswordLength);
    ++entry.frame;
    if (entry.cursor == kEnd && pressed.held(Button::Start)) {
        return true;
    }
    if (entry.cursor < kEnd && (entry.frame & kRepeatMask) == 0 &&
        held.held(Button::Left) != held.held(Button::Right)) {
        auto &symbol = entry.symbols[static_cast<std::size_t>(entry.cursor)];
        const int step = held.held(Button::Right) ? 1 : kPasswordSymbols - 1;
        symbol = static_cast<std::uint8_t>((symbol + step) % kPasswordSymbols);
    } else if (pressed.held(Button::A)) {
        entry.cursor = std::min(entry.cursor + 1, kEnd);
    } else if (pressed.held(Button::B)) {
        entry.cursor = std::max(entry.cursor - 1, 0);
    }
    return false;
}

Password encode_password(const Inventory &inventory, const assets::PasswordMarks &marks,
                         std::uint8_t seed) {
    const int items = 1 | (inventory.has_slingshot ? 2 : 0) | (inventory.has_boomerang ? 4 : 0) |
                      (inventory.max_ammo_1 > 0 ? 8 : 0) | (inventory.max_ammo_2 > 0 ? 16 : 0);
    const int boxes_1 = inventory.max_ammo_1 / kBoxStep;
    const int boxes_2 = inventory.max_ammo_2 / kBoxStep;
    const int rest = (inventory.rescued & 1) | (inventory.locator & 1) << 1 | (boxes_1 & 1) << 2 |
                     (boxes_2 & 1) << 3 | (inventory.fire_boxes & 1) << 4;

    std::array<std::uint8_t, kLaidOut> symbols{};
    const auto set = [&symbols](std::size_t i, int value) {
        symbols[i] = static_cast<std::uint8_t>(value);
    };
    set(1, inventory.equipment & kSumBits);
    set(2, inventory.tools >> 4);
    set(4, inventory.tools & 0x0F);
    set(5, items);
    set(6, (inventory.rescued & 0x3F) >> 1);
    set(kSeed, (seed & kSumBits) + kSeedBase);
    set(9, (inventory.locator & 0x3F) >> 1);
    set(10, rest);
    set(11, ((inventory.max_keys / kKeyStep) << 2 & 0x1C) | (boxes_1 >> 1 & 3));
    set(13, ((inventory.fire_boxes & 0x0F) >> 1) << 2 | (boxes_2 >> 1 & 3));
    set(14, inventory.key_holders & 0x0F);
    set(15, inventory.bomb_boxes & 0x0F);

    const auto &row = marks[symbols[kSeed] % marks.size()];
    for (std::size_t i = 0; i < kLaidOut; ++i) {
        if (plain(i)) {
            continue;
        }
        const bool marked = row[i] != 0;
        symbols[i] = scramble(symbols[i], marked);
        if (symbols[i] == 0) {
            symbols[i] = marked ? kZeroMarked : kZeroPlain;
        }
    }
    symbols[3] = 0; // The third of these, at 12, is blank already.
    symbols[12] = 0;
    symbols[0] = checksum(symbols, 1, kFirstSum, kNoFirstSum);
    symbols[kLast] = checksum(symbols, kSeed, kLast, kNoSecondSum);

    Password password{};
    for (std::size_t i = 0; i < kPasswordLength; ++i) {
        password[i] = symbols[kPlaces[i]];
    }
    return password;
}

std::optional<Inventory> decode_password(const Password &password,
                                         const assets::PasswordMarks &marks) {
    PasswordLine symbols = password_line(password);
    if (symbols[0] != checksum(symbols, 1, kFirstSum, kNoFirstSum) ||
        symbols[kLast] != checksum(symbols, kSeed, kLast, kNoSecondSum)) {
        return std::nullopt;
    }
    const auto &row = marks[symbols[kSeed] % marks.size()];
    for (std::size_t i = 0; i < kLaidOut; ++i) {
        if (!plain(i)) {
            symbols[i] = unscramble(symbols[i], row[i] != 0);
        }
    }

    const int rest = symbols[10];
    const auto boxes = [](int high, int low) {
        return std::min(((high << 1) | (low & 1)) & 7, kMostBoxes);
    };
    Inventory inventory;
    inventory.equipment = symbols[1] & kSumBits;
    inventory.tools = static_cast<std::uint8_t>(symbols[2] << 4 | (symbols[4] & 0x0F));
    const int items = symbols[5];
    inventory.has_boomerang = (items & 4) != 0;
    // Going on takes the slingshot away, whatever the password says.
    inventory.rescued = static_cast<std::uint8_t>((symbols[6] << 1 | (rest & 1)) & 0x3F);
    inventory.locator = static_cast<std::uint8_t>((symbols[9] << 1 | (rest >> 1 & 1)) & 0x3F);
    inventory.max_ammo_1 = boxes(symbols[11] & 3, rest >> 2) * kBoxStep;
    inventory.max_keys = std::min(symbols[11] >> 2 & 7, kMostBoxes) * kKeyStep;
    inventory.max_ammo_2 = boxes(symbols[13] & 3, rest >> 3) * kBoxStep;
    inventory.fire_boxes =
        static_cast<std::uint8_t>(((symbols[13] >> 2) << 1 | (rest >> 4 & 1)) & 0x0F);
    inventory.key_holders = symbols[14] & 0x0F;
    inventory.bomb_boxes = symbols[15] & 0x0F;
    if ((items & 0x18) != 0) {
        inventory.sub_weapon = (items & 8) != 0 ? 1 : 2;
    }
    inventory.energy_levels = kStartEnergyLevels + std::popcount(inventory.rescued);
    inventory.energy = std::min(inventory.max_energy(), 4 * kEnergyPerLevel);
    return inventory;
}

Progress password_progress() {
    return {.prize_countdown = kPrizeCountdown, .prize_cycle = 0};
}

} // namespace gd::game
