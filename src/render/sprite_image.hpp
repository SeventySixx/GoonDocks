#pragma once

#include "assets/asset_pack.hpp"
#include "render/room_image.hpp"

#include <array>

namespace gd {

// Draws a sprite with its reference point at a screen position, mirrored for one facing left. The
// palette must have the 32 colours that include the sprite ones. `tint` is combined with the
// palette number of every piece, to make a sprite blink.
void draw_sprite(const assets::Sprite &sprite,
                 const std::array<assets::Tile, assets::kTileCount> &tiles,
                 const assets::Palette &palette, int x, int y, bool mirrored, IndexedImage &image,
                 int tint = 0);

} // namespace gd
