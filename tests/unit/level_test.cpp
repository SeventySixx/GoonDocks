#include "game/level.hpp"
#include "render/room_image.hpp"

#include <doctest/doctest.h>

using namespace gd;

namespace {

// One theme whose block 1 has a distinct tile and palette per quadrant.
assets::AssetPack tiny_pack() {
    assets::AssetPack pack;
    assets::Tile solid{};
    solid.fill(3);
    pack.graphics_sets = {assets::GraphicsSet{{assets::TilePatch{256 + 7, {solid}}}}};

    assets::Block block;
    block.attribute = 0b11'10'01'00;
    for (std::size_t i = 0; i < block.tiles.size(); ++i) {
        block.tiles[i] = static_cast<std::uint8_t>(i);
    }
    assets::Theme theme;
    theme.palette_ids.fill(5);
    theme.blocks = {assets::Block{}, block};
    pack.themes = {theme};

    assets::Palette palette{5, {}};
    for (std::uint8_t i = 0; i < 16; ++i) {
        palette.colors.push_back(i);
    }
    pack.palettes = {palette};

    assets::Area area;
    area.screens.resize(1);
    area.screens[0].blocks[8 + 2] = 1; // row 1, column 2: tiles (8..11, 8..11)
    pack.areas = {area};
    return pack;
}

} // namespace

TEST_CASE("playfield cells come from blocks and their attribute quadrants") {
    const assets::AssetPack pack = tiny_pack();
    const auto cell = [&pack](int x, int y) {
        return game::playfield_cell(pack, pack.areas[0], 0, x, y);
    };
    CHECK(cell(8, 8).tile == 0);
    CHECK(cell(11, 9).tile == 7);
    CHECK(cell(8, 8).palette == 0);
    CHECK(cell(10, 8).palette == 1);
    CHECK(cell(8, 10).palette == 2);
    CHECK(cell(11, 11).palette == 3);
    CHECK(cell(0, game::kFirstPlayfieldRow).tile == 0);
}

TEST_CASE("room image applies palettes and leaves the status bar black") {
    const assets::AssetPack pack = tiny_pack();
    const IndexedImage image = draw_room(pack, pack.areas[0], 0);
    const auto at = [&image](int tile_x, int tile_y) {
        return image[static_cast<std::size_t>(tile_y * 8 * kScreenWidth + tile_x * 8)];
    };
    CHECK(at(0, 0) == 0x0F);
    CHECK(at(0, 29) == 0x0F);
    CHECK(at(11, 9) == 1 * 4 + 3); // solid tile 7, palette 1
    CHECK(at(8, 8) == 0);          // empty tile: shared background colour
}

TEST_CASE("asset pack rejects references that do not resolve") {
    const auto loads = [](const assets::AssetPack &pack) {
        return assets::deserialize(assets::serialize(pack)).pack.has_value();
    };
    CHECK(loads(tiny_pack()));

    assets::AssetPack pack = tiny_pack();
    pack.areas[0].screens[0].blocks[0] = 2;
    CHECK_FALSE(loads(pack));

    pack = tiny_pack();
    pack.areas[0].screens[0].theme = 1;
    CHECK_FALSE(loads(pack));

    pack = tiny_pack();
    pack.themes[0].palette_ids[3] = 6;
    CHECK_FALSE(loads(pack));

    pack = tiny_pack();
    pack.themes[0].graphics_set = 1;
    CHECK_FALSE(loads(pack));
}
