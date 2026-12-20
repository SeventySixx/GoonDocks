#pragma once

#include "assets/asset_pack.hpp"

#include <optional>
#include <string>

namespace gd {

struct LoadedAssets {
    std::optional<assets::AssetPack> pack;
    bool found = false; // A pack file exists, even if it was rejected.
    std::string error;  // Empty on success.
};

// Looks in the requested directory (UTF-8), or next to the executable and in the user data
// directory when it is empty.
[[nodiscard]] LoadedAssets load_assets(const std::string &requested_directory);

} // namespace gd
