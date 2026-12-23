#pragma once

#include "assets/asset_pack.hpp"
#include "core/input_frame.hpp"
#include "game/inventory.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

// The original's password: what has been taken and done, in fourteen symbols. A symbol is also
// the tile of the font that shows it.
namespace gd::game {

inline constexpr std::size_t kPasswordLength = 14;
inline constexpr std::uint8_t kPasswordSymbols = 0x30; // Values run from 0 to below this.

using Password = std::array<std::uint8_t, kPasswordLength>;

// The symbols as they are written on a line: groups of three, four, three and four.
using PasswordLine = std::array<std::uint8_t, assets::kPasswordPlaces>;
[[nodiscard]] PasswordLine password_line(const Password &password);

// The screen where a password is typed in.
struct PasswordEntry {
    Password symbols{};
    int cursor = 0;         // The symbol being changed; kPasswordLength is END.
    std::uint8_t frame = 0; // A held direction repeats every eighth.
};

// One frame. True when Start is pressed on END: the password is to be read.
[[nodiscard]] bool step_password_entry(PasswordEntry &entry, InputFrame held, InputFrame pressed);

// The seed scrambles the look of the password; the original takes it from its frame counter.
[[nodiscard]] Password encode_password(const Inventory &inventory,
                                       const assets::PasswordMarks &marks, std::uint8_t seed);

// What a player who enters this password has, as after going on from a game over: none if the
// checksums are wrong.
[[nodiscard]] std::optional<Inventory> decode_password(const Password &password,
                                                       const assets::PasswordMarks &marks);

// The counters of pick-ups after a password: the rare prize comes later than in a new game.
[[nodiscard]] Progress password_progress();

} // namespace gd::game
