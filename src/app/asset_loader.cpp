#include "app/asset_loader.hpp"

#include "config/asset_location.hpp"

#include <SDL3/SDL.h>

#include <filesystem>
#include <memory>

namespace gd {
namespace {

std::filesystem::path from_utf8(const std::string &text) {
    return std::filesystem::path(std::u8string(text.begin(), text.end()));
}

} // namespace

LoadedAssets load_assets(const std::string &requested_directory) {
    const char *base = SDL_GetBasePath();
    const std::unique_ptr<char, decltype(&SDL_free)> user(SDL_GetPrefPath("", "GoonDocks"),
                                                          &SDL_free);
    std::optional<std::filesystem::path> requested;
    if (!requested_directory.empty()) {
        requested = from_utf8(requested_directory);
    }
    const auto path = find_asset_file(requested, from_utf8(base ? base : ""),
                                      from_utf8(user ? user.get() : ""), assets::kPackFileName);
    if (!path) {
        return {std::nullopt, false, "no assets found: run goondocks-import with your ROM"};
    }

    const std::u8string utf8 = path->u8string();
    std::size_t size = 0;
    const std::unique_ptr<void, decltype(&SDL_free)> data(
        SDL_LoadFile(reinterpret_cast<const char *>(utf8.c_str()), &size), &SDL_free);
    if (!data) {
        return {std::nullopt, true, std::string("cannot read the assets: ") + SDL_GetError()};
    }
    assets::LoadResult result =
        assets::deserialize({static_cast<const std::uint8_t *>(data.get()), size});
    return {std::move(result.pack), true, std::move(result.error)};
}

} // namespace gd
