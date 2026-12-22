#pragma once

#include "assets/asset_pack.hpp"
#include "render/room_image.hpp"

#include <cstdint>

namespace gd {

// The picture with the given id (assets::kTitlePicture...), or null.
[[nodiscard]] const assets::Picture *find_picture(const assets::AssetPack &pack, std::uint8_t id);

// A still screen as the original shows it. A black screen if the picture is unusable.
[[nodiscard]] IndexedImage draw_picture(const assets::AssetPack &pack,
                                        const assets::Picture &picture);

// Puts the menu's pointer (the heart) with its top left corner at a screen position.
void draw_menu_pointer(const assets::AssetPack &pack, const assets::Picture &picture, int x, int y,
                       IndexedImage &image);

} // namespace gd
