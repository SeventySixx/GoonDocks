#pragma once

#include <array>
#include <cstdint>
#include <span>

namespace gd::import {

// Used to identify ROM dumps, not for security.
[[nodiscard]] std::array<std::uint8_t, 20> sha1(std::span<const std::uint8_t> data);

} // namespace gd::import
