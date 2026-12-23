// Synthetic pictures only: no ROM content may appear in the tests.
#include "app/program.hpp"
#include "render/picture_image.hpp"

#include <doctest/doctest.h>

using namespace gd;

namespace {

assets::AssetPack title_pack() {
    assets::AssetPack pack;
    assets::Tile solid;
    solid.fill(1);
    pack.graphics_sets = {assets::GraphicsSet{{assets::TilePatch{256 + 5, {solid}}, assets::TilePatch{0x176, {solid, solid}}}}};
    std::vector<std::uint8_t> colors(32, 0x21);
    colors[1] = 0x30;  // Background palette 0, value 1.
    colors[17] = 0x16; // Sprite palette 0: the pointer.
    for (const std::uint8_t id : {assets::kTitlePicture, assets::kCopyrightPicture,
                                  assets::kMenuPicture, assets::kMenuBlinkPicture}) {
        assets::Picture picture;
        picture.id = id;
        picture.sets = {0};
        picture.colors = colors;
        picture.screen.assign(assets::kStaticScreenBytes, 0);
        picture.screen[0] = id == assets::kMenuBlinkPicture ? 0 : 5; // Tile 5 is solid.
        pack.pictures.push_back(std::move(picture));
    }
    pack.palettes = {{0, std::vector<std::uint8_t>(32, 0x21)}};
    assets::Theme theme;
    theme.collision_limits = {1, 2, 3};
    theme.blocks.resize(1);
    pack.themes = {theme};
    pack.areas.resize(1);
    pack.areas[0].index = 2;
    pack.areas[0].screens.resize(1);
    return pack;
}

InputFrame pressing(Button button) {
    InputFrame frame;
    frame.press(button);
    return frame;
}

// Presses a button for one step, and lets one more pass.
void tap(Program &program, Button button) {
    program.step(pressing(button));
    program.step({});
}

void pass(Program &program, int frames) {
    for (int i = 0; i < frames; ++i) {
        program.step({});
    }
}

void reach_menu(Program &program) {
    tap(program, Button::Start);
    tap(program, Button::Start);
    REQUIRE(program.mode() == Program::Mode::Menu);
}

} // namespace

TEST_CASE("a picture is drawn with its tiles, attributes and colours") {
    const assets::AssetPack pack = title_pack();
    const IndexedImage image = draw_picture(pack, *find_picture(pack, assets::kTitlePicture));
    CHECK(image[0] == 0x30);                  // The solid tile.
    CHECK(image[8] == 0x21);                  // An empty one shows the shared colour.
    CHECK(find_picture(pack, 99) == nullptr);
}

TEST_CASE("a title left alone tells the story and comes back") {
    const assets::AssetPack pack = title_pack();
    Program program(pack, 0, 2, 0);
    for (int i = 0; i < 376; ++i) {
        program.step({});
    }
    CHECK(program.mode() == Program::Mode::IdleCopyright);
    for (int i = 0; i < 261; ++i) {
        program.step({});
    }
    CHECK(program.mode() == Program::Mode::Story);
    program.step({}); // There is no page to type in this pack.
    program.step({});
    CHECK(program.mode() == Program::Mode::RestTitle);
}

TEST_CASE("the title left alone scrolls in from the left") {
    const assets::AssetPack pack = title_pack();
    Program program(pack, 0, 2, 0);
    CHECK(program.image()[1] == 0x0F); // Only its last column is in yet.
    pass(program, 255 - 4);
    CHECK(program.image()[0] == 0x30); // What is left of the tile.
    CHECK(program.image()[4] == 0x21);
    CHECK(program.image()[255] == 0x0F);
    pass(program, 4);
    CHECK(program.image()[7] == 0x30);
    CHECK(program.image()[255] == 0x21);
}

TEST_CASE("the title at rest leads to the demo of play, and back to the title") {
    assets::AssetPack pack = title_pack();
    assets::Demo demo;
    demo.setup[1] = 2;            // Its area.
    demo.presses = {{0, 9}};      // Ten frames of nothing.
    pack.demos = {demo};
    Program program(pack, 0, 2, 0);
    tap(program, Button::Select);
    REQUIRE(program.mode() == Program::Mode::RestTitle);
    pass(program, 257);
    CHECK(program.mode() == Program::Mode::Copyright);
    pass(program, 256);
    REQUIRE(program.mode() == Program::Mode::Demo);
    CHECK(program.image()[0] == 0x0F);
    pass(program, 100);
    CHECK(program.mode() == Program::Mode::Title);

    tap(program, Button::Start);
    pass(program, 257 + 256);
    REQUIRE(program.mode() == Program::Mode::Demo);
    tap(program, Button::Start);
    CHECK(program.mode() == Program::Mode::RestTitle);
}

TEST_CASE("the title leads to the copyright page, the menu and then the game") {
    const assets::AssetPack pack = title_pack();
    Program program(pack, 0, 2, 0);
    CHECK(program.mode() == Program::Mode::Title);
    program.step({});
    CHECK(program.mode() == Program::Mode::Title);

    tap(program, Button::Start);
    CHECK(program.mode() == Program::Mode::RestTitle);
    tap(program, Button::Select); // Not heard here.
    CHECK(program.mode() == Program::Mode::RestTitle);
    tap(program, Button::Start);
    CHECK(program.mode() == Program::Mode::Menu);
    tap(program, Button::Start);
    CHECK(program.mode() == Program::Mode::Starting);
    for (int i = 0; i < 163 + 1 && program.mode() == Program::Mode::Starting; ++i) {
        program.step({});
    }
    CHECK(program.mode() == Program::Mode::Playing);
}

TEST_CASE("Select moves the pointer to CONTINUE, which asks for a password") {
    const assets::AssetPack pack = title_pack();
    Program program(pack, 0, 2, 0);
    reach_menu(program);
    const IndexedImage first = program.image();
    tap(program, Button::Select);
    CHECK(program.image() != first);
    tap(program, Button::Select);
    CHECK(program.image() == first);
    tap(program, Button::Select);
    tap(program, Button::Start);
    REQUIRE(program.mode() == Program::Mode::Password);
    // Fourteen zeros are not a password: back to the menu, on START.
    for (std::size_t i = 0; i < game::kPasswordLength; ++i) {
        tap(program, Button::A);
    }
    tap(program, Button::Start);
    CHECK(program.mode() == Program::Mode::Menu);
    CHECK(program.image() == first);
}

TEST_CASE("START blinks while the game is about to begin") {
    const assets::AssetPack pack = title_pack();
    Program program(pack, 0, 2, 0);
    reach_menu(program);
    tap(program, Button::Start);
    REQUIRE(program.mode() == Program::Mode::Starting);
    bool shown = false;
    bool hidden = false;
    for (int i = 0; i < 0x40; ++i) {
        (program.image()[0] == 0x30 ? shown : hidden) = true;
        program.step({});
    }
    CHECK(shown);
    CHECK(hidden);
}

TEST_CASE("a chosen place can be played at once, and a missing one is refused") {
    const assets::AssetPack pack = title_pack();
    Program program(pack, 0, 2, 0);
    CHECK(program.play_now());
    CHECK(program.mode() == Program::Mode::Playing);
    Program missing(pack, 0, 9, 0);
    CHECK_FALSE(missing.play_now());
    CHECK(missing.mode() == Program::Mode::Title);
}
