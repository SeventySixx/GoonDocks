// Synthetic rooms only: no ROM content may appear in the tests.
#include "app/play_session.hpp"
#include "render/play_image.hpp"

#include <doctest/doctest.h>

using namespace gd;

namespace {

constexpr std::uint8_t kBlack = 0x0F;
constexpr std::uint8_t kBackground = 1;
constexpr std::uint8_t kSprite = 2;

// Two screens with a floor at row 192, and a one-piece sprite whose top left pixel is opaque.
assets::AssetPack floor_pack() {
    assets::AssetPack pack;
    assets::Tile dot{};
    dot[0] = 1;
    pack.graphics_sets = {assets::GraphicsSet{{assets::TilePatch{0, {dot}}}}};
    std::vector<std::uint8_t> colors(32, kBackground);
    colors[17] = kSprite;
    pack.palettes = {{0, colors}};
    assets::Theme theme;
    theme.collision_limits = {1, 2, 3};
    theme.blocks.resize(2);
    theme.blocks[1].tiles.fill(2); // solid, drawn with an empty tile
    pack.themes = {theme};
    assets::Screen screen;
    for (std::size_t column = 0; column < 8; ++column) {
        screen.blocks[5 * 8 + column] = 1;
    }
    pack.areas.resize(1);
    pack.areas[0].screens = {screen, screen};
    pack.sprites = {{7, {{.x = 0, .y = 0, .tile = 0}}}};
    pack.animations = {{.id = 0, .holds = true, .sprites = {7}}};
    return pack;
}

std::uint8_t at(const IndexedImage &image, int x, int y) {
    return image[static_cast<std::size_t>(y * kScreenWidth + x)];
}

} // namespace

TEST_CASE("the sprite is drawn one row below the player, mirrored when facing left") {
    const assets::AssetPack pack = floor_pack();
    game::Player player{.x = 100 * game::kSubpixels, .y = 100 * game::kSubpixels};
    player.animation.sprite = 7;
    IndexedImage image = draw_play(pack, pack.areas[0], player);
    CHECK(at(image, 100, 101) == kSprite);
    CHECK(at(image, 100, 100) == kBackground);
    CHECK(at(image, 100, 10) == kBlack); // status bar rows

    player.facing_left = true;
    image = draw_play(pack, pack.areas[0], player);
    CHECK(at(image, 99, 101) == kSprite);
}

TEST_CASE("a session puts the player on the floor and brings them back with Start") {
    const assets::AssetPack pack = floor_pack();
    PlaySession session(pack);
    const game::Player start = session.player();
    CHECK(start.x == 0x80 * game::kSubpixels);
    CHECK(start.y == 176 * game::kSubpixels);
    CHECK(start.animation.sprite == 7);

    InputFrame right;
    right.press(Button::Right);
    for (int i = 0; i < 20; ++i) {
        session.step(right);
    }
    CHECK(session.player().x > start.x);

    InputFrame restart;
    restart.press(Button::Start);
    session.step(restart);
    CHECK(session.player() == start);
    CHECK_FALSE(session.select(0, 0, 2));
    CHECK(session.select(0, 0, 1));
    CHECK(session.player().camera == 256 * game::kSubpixels);
}
