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
    return pack;
}

} // namespace

TEST_CASE("asset pack survives a round trip") {
    const LoadResult result = deserialize(serialize(sample_pack()));
    REQUIRE(result.pack);
    CHECK(*result.pack == sample_pack());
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
