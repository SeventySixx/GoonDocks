#pragma once

#include "assets/asset_pack.hpp"
#include "render/room_image.hpp"

#include <cstdint>
#include <span>
#include <string_view>

namespace gd {

// The picture with the given id (assets::kTitlePicture...), or null.
[[nodiscard]] const assets::Picture *find_picture(const assets::AssetPack &pack, std::uint8_t id);

// A still screen as the original shows it. A black screen if the picture is unusable.
[[nodiscard]] IndexedImage draw_picture(const assets::AssetPack &pack,
                                        const assets::Picture &picture);

// The same, with some cells of it written over. A black screen if there is no such picture.
[[nodiscard]] IndexedImage draw_written(const assets::AssetPack &pack, std::uint8_t id,
                                        std::span<const assets::Cell> cells);

// Draws a sprite with a picture's tiles and colours.
void draw_picture_sprite(const assets::AssetPack &pack, const assets::Picture &picture,
                         const assets::Sprite &sprite, int x, int y, IndexedImage &image);

// Writes capital letters over a picture in its own lettering, white with a black edge, with their
// top left corner at a screen position.
void draw_caption(const assets::AssetPack &pack, const assets::Picture &picture,
                  std::string_view words, int x, int y, IndexedImage &image);

// Puts the menu's pointer (the heart) with its top left corner at a screen position.
void draw_menu_pointer(const assets::AssetPack &pack, const assets::Picture &picture, int x, int y,
                       IndexedImage &image);

} // namespace gd
