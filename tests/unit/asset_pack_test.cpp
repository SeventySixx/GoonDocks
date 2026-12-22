#include "assets/asset_pack.hpp"

#include <doctest/doctest.h>

using namespace gd::assets;

namespace {

AssetPack sample_pack() {
    Tile tile{};
    tile[0] = 3;
    AssetPack pack;
    pack.source_hash[0] = 0xAB;
    pack.graphics_sets = {GraphicsSet{{TilePatch{510, {tile, Tile{}}}}}, GraphicsSet{}};
    pack.palettes = {Palette{6, std::vector<std::uint8_t>(32, 0x0F)}};
    pack.sprites = {Sprite{22, {SpritePiece{-8, -16, 2, 0x40}}}};
    pack.animations = {Animation{1, 8, false, {22}}};
    Area area;
    area.screens.resize(1);
    Theme theme;
    theme.palette_ids.fill(6);
    theme.blocks.resize(1);
    pack.themes = {theme};
    area.platforms = {PlatformSpawn{.x = 700, .y = 96, .type = kFirstPlatformType}};
    area.dwellers = {EnemySpawn{.x = 800, .y = 88, .type = 1, .slot = 3, .parameter = 9}};
    area.intruders = {EnemySpawn{}};
    pack.enemies = {EnemyKind{}, EnemyKind{.animations = {7, 8},
                                           .flags = kHarmful,
                                           .damage = 4,
                                           .hit_points = 3,
                                           .fire_damage = 2,
                                           .bomb_damage = 3,
                                           .box = {8, 9},
                                           .reach = {8, 12},
                                           .speed = 0xC0}};
    pack.yoyo_box = {8, 2};
    pack.weapon_boxes[5] = {15, 15};
    pack.yoyo_paths[3][5] = {13, 5};
    pack.dive_speeds = {-0x200, 0x180};
    pack.player_box = {5, 9};
    pack.crouch_box = {5, 6};
    pack.areas = {area};
    pack.interiors.screen.assign(kStaticScreenBytes, 1);
    pack.interiors.blocks.resize(1);
    RoomView view{.character = 4, .dark = true, .blocks = {}, .exits = {}};
    view.exits = {
        Exit{.direction = Direction::Up, .inner = true, .target = 4, .opening = Opening::Hidden},
        Exit{.direction = Direction::Down, .column = 7, .row = 112}};
    view.has_item = true;
    view.item = 0xC4;
    view.item_sprite = 7;
    view.occupant_sprite = 8;
    view.greeting = 9;
    view.farewell = 10;
    pack.interiors.views = {view};
    pack.interiors.messages = {{1, 2, kNewLine, 3}, {}};
    pack.interiors.rooms = {Room{.palette_id = 6, .character = 4, .faces_viewer = true}};
    pack.interiors.doors = {Door{.x = 1800, .y = 96}};
    Picture picture;
    picture.id = kMenuPicture;
    picture.sets = {0};
    picture.colors.assign(kPictureColors, 0x21);
    picture.screen.assign(kStaticScreenBytes, 7);
    pack.pictures = {picture};
    return pack;
}

} // namespace

TEST_CASE("asset pack survives a round trip") {
    const LoadResult result = deserialize(serialize(sample_pack()));
    REQUIRE(result.pack);
    CHECK(*result.pack == sample_pack());
}

TEST_CASE("asset pack rejects a picture that loads a graphics set that does not exist") {
    AssetPack pack = sample_pack();
    pack.pictures[0].sets = {static_cast<std::uint8_t>(pack.graphics_sets.size())};
    CHECK_FALSE(deserialize(serialize(pack)).pack);
}

TEST_CASE("asset pack rejects foreign, newer and truncated data") {
    std::vector<std::uint8_t> data = serialize(sample_pack());
    for (std::size_t size = 0; size < data.size(); ++size) {
        CHECK_FALSE(deserialize(std::span(data).first(size)).pack);
    }
    data[4] = 99; // version
    CHECK(deserialize(data).error.find("version") != std::string::npos);
    data[0] = 'X';
    CHECK_FALSE(deserialize(data).pack);
}

TEST_CASE("asset pack rejects animations of sprites it does not have") {
    AssetPack pack = sample_pack();
    pack.animations[0].sprites = {23};
    CHECK_FALSE(deserialize(serialize(pack)).pack);
}

TEST_CASE("asset pack rejects out-of-range content") {
    AssetPack pack = sample_pack();
    pack.graphics_sets[0].patches[0].first_tile = 511; // two tiles would end past the table
    CHECK_FALSE(deserialize(serialize(pack)).pack);

    pack = sample_pack();
    pack.graphics_sets[0].patches[0].tiles[0][5] = 4;
    CHECK_FALSE(deserialize(serialize(pack)).pack);

    pack = sample_pack();
    pack.palettes[0].colors[0] = 64;
    CHECK_FALSE(deserialize(serialize(pack)).pack);
}

TEST_CASE("asset pack rejects an unknown kind of platform") {
    AssetPack pack = sample_pack();
    pack.areas[0].platforms[0].type = 0x37;
    CHECK_FALSE(deserialize(serialize(pack)).pack);
}

TEST_CASE("asset pack rejects doors and exits that lead nowhere") {
    AssetPack pack = sample_pack();
    pack.interiors.doors[0].room = 1;
    CHECK_FALSE(deserialize(serialize(pack)).pack);

    pack = sample_pack();
    pack.interiors.views[0].exits[0].target = 5;
    CHECK_FALSE(deserialize(serialize(pack)).pack);

    pack = sample_pack();
    pack.interiors.views[0].exits[1].area = 3;
    CHECK_FALSE(deserialize(serialize(pack)).pack);

    pack = sample_pack();
    pack.interiors.views[0].exits[1].opening = static_cast<Opening>(3);
    CHECK_FALSE(deserialize(serialize(pack)).pack);
}
