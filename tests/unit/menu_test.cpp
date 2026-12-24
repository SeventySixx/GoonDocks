#include "app/menu.hpp"
#include "config/settings.hpp"

#include <doctest/doctest.h>

using gd::Menu;
using Command = gd::Menu::Command;
using Action = gd::Menu::Action;

TEST_CASE("settings survive being written and read, and bad values keep the defaults") {
    gd::Settings settings;
    settings.window_scale = 5;
    settings.fullscreen = true;
    settings.pixel_aspect = gd::PixelAspect::Ntsc;
    settings.volume = 40;
    settings.keys[4] = 44;
    settings.pad[5] = 3;
    CHECK(gd::parse_settings(gd::write_settings(settings)) == settings);
    CHECK(gd::parse_settings("scale=99\nvolume=-1\nkey_a=abc\nnonsense\nother=1") ==
          gd::Settings{});
}

TEST_CASE("the menu walks its tabs and rows and says what was chosen") {
    gd::Settings settings;
    Menu menu;
    menu.open();
    CHECK(menu.handle(Command::Accept, settings) == Action::Close);
    CHECK(menu.handle(Command::Down, settings) == Action::None);
    CHECK(menu.handle(Command::Accept, settings) == Action::Title);
    CHECK(menu.handle(Command::Down, settings) == Action::None);
    CHECK(menu.handle(Command::Accept, settings) == Action::Quit);
    CHECK(menu.handle(Command::Down, settings) == Action::None); // Past the last: the tabs.
    CHECK(menu.row() == -1);
    CHECK(menu.handle(Command::Left, settings) == Action::None);
    CHECK(menu.tab() == Menu::Tab::Mods);
    CHECK(menu.handle(Command::Down, settings) == Action::None); // It has no rows.
    CHECK(menu.handle(Command::Accept, settings) == Action::None);
    CHECK(menu.row() == -1);
    CHECK(menu.handle(Command::Back, settings) == Action::Close);
}

TEST_CASE("the menu changes the settings within their limits") {
    gd::Settings settings;
    Menu menu;
    menu.open();
    menu.show(Menu::Tab::Sound);
    menu.point(0, 0);
    CHECK(menu.handle(Command::Right, settings) == Action::None); // Already full.
    CHECK(menu.handle(Command::Left, settings) == Action::Changed);
    CHECK(settings.volume == 90);
    menu.show(Menu::Tab::Video);
    menu.point(0, 0);
    for (int i = 0; i < 10; ++i) {
        static_cast<void>(menu.handle(Command::Right, settings));
    }
    CHECK(settings.window_scale == gd::kLargestScale);
    CHECK(menu.handle(Command::Accept, settings) == Action::Changed);
    CHECK(settings.window_scale == gd::kSmallestScale);
}

TEST_CASE("a button given a key in use swaps with the one that had it") {
    gd::Settings settings;
    const gd::Settings defaults;
    Menu menu;
    menu.open();
    menu.show(Menu::Tab::Controls);
    menu.point(4, 0); // A.
    CHECK(menu.handle(Command::Accept, settings) == Action::None);
    REQUIRE(menu.waiting());
    CHECK(menu.assign(defaults.keys[5], settings) == Action::Changed);
    CHECK(settings.keys[4] == defaults.keys[5]);
    CHECK(settings.keys[5] == defaults.keys[4]);
    CHECK_FALSE(menu.waiting());
    menu.point(Menu::kResetRow, 0);
    CHECK(menu.handle(Command::Accept, settings) == Action::Changed);
    CHECK(settings == defaults);
}
