#include "app/room_viewer.hpp"

#include <doctest/doctest.h>

using namespace gd;

namespace {

// Two areas, of two screens and one, each screen of a different colour.
assets::AssetPack three_rooms() {
    assets::AssetPack pack;
    pack.graphics_sets.resize(1);
    for (std::uint8_t color = 1; color <= 3; ++color) {
        assets::Theme theme;
        theme.palette_ids.fill(color);
        theme.blocks.resize(1);
        pack.themes.push_back(theme);
        pack.palettes.push_back({color, std::vector<std::uint8_t>(16, color)});
    }
    pack.areas.resize(2);
    pack.areas[0].screens.resize(2);
    pack.areas[0].screens[1].theme = 1;
    pack.areas[1].index = 1;
    pack.areas[1].screens.resize(1);
    pack.areas[1].screens[0].theme = 2;
    return pack;
}

int color_of(const RoomViewer &viewer) {
    return viewer.image()[static_cast<std::size_t>(100) * kScreenWidth];
}

InputFrame held(Button button) {
    InputFrame input;
    input.press(button);
    return input;
}

} // namespace

TEST_CASE("room viewer moves once per key press and wraps around") {
    const assets::AssetPack pack = three_rooms();
    RoomViewer viewer(pack);
    CHECK(color_of(viewer) == 1);
    viewer.step(held(Button::Right));
    viewer.step(held(Button::Right)); // still held: no second move
    CHECK(color_of(viewer) == 2);
    viewer.step({});
    viewer.step(held(Button::Right));
    CHECK(color_of(viewer) == 1);
    viewer.step(held(Button::Down));
    CHECK(color_of(viewer) == 3);
    viewer.step(held(Button::Up));
    CHECK(color_of(viewer) == 1);
}

TEST_CASE("room viewer refuses rooms that do not exist") {
    const assets::AssetPack pack = three_rooms();
    RoomViewer viewer(pack);
    CHECK(viewer.select(0, 1, 0));
    CHECK_FALSE(viewer.select(0, 1, 1));
    CHECK_FALSE(viewer.select(1, 0, 0));
    CHECK(color_of(viewer) == 3);
}
