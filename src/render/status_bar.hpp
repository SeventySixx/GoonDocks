#pragma once

#include "assets/asset_pack.hpp"
#include "game/inventory.hpp"
#include "render/room_image.hpp"

namespace gd {

// Draws the strip above the playfield as the original lays it out, with the tiles and colours of
// a theme of an area's layer.
void draw_status_bar(const assets::AssetPack &pack, const assets::Theme &theme, int layer,
                     const game::Inventory &inventory, IndexedImage &image);

// The screen between the last life and Start. A stand-in: the original has a picture.
void draw_game_over(const assets::AssetPack &pack, const assets::Theme &theme, int layer,
                    IndexedImage &image);

} // namespace gd
