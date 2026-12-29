#include "app/menu.hpp"
#include "config/settings.hpp"

#include <doctest/doctest.h>

#include <string>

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
    CHECK(menu.handle(Command::Accept, settings) == Action::Save);
    CHECK(menu.handle(Command::Down, settings) == Action::None);
    CHECK(menu.handle(Command::Accept, settings) == Action::Load);
    CHECK(menu.handle(Command::Down, settings) == Action::None);
    CHECK(menu.handle(Command::Left, settings) == Action::Changed); // Before the first: the
    CHECK(settings.save_slot == gd::kAutoSlot);                    // autosave, and before it
    CHECK(menu.handle(Command::Left, settings) == Action::Changed); // the last.
    CHECK(settings.save_slot == gd::kSaveSlots);
    CHECK(menu.handle(Command::Accept, settings) == Action::Changed);
    CHECK(settings.save_slot == gd::kAutoSlot);
    CHECK(menu.handle(Command::Accept, settings) == Action::Changed);
    CHECK(settings.save_slot == 1);
    CHECK(menu.handle(Command::Down, settings) == Action::None);
    CHECK(settings.autosave); // On until turned off.
    CHECK(menu.handle(Command::Accept, settings) == Action::Changed);
    CHECK_FALSE(gd::parse_settings(gd::write_settings(settings)).autosave);
    CHECK(menu.handle(Command::Left, settings) == Action::Changed);
    CHECK(settings.autosave);
    CHECK(menu.handle(Command::Down, settings) == Action::None);
    CHECK(menu.handle(Command::Accept, settings) == Action::Title);
    CHECK(menu.handle(Command::Down, settings) == Action::None);
    CHECK(menu.handle(Command::Accept, settings) == Action::Quit);
    CHECK(menu.handle(Command::Down, settings) == Action::None); // Past the last: the tabs.
    CHECK(menu.row() == -1);
    CHECK(menu.handle(Command::Left, settings) == Action::None);
    CHECK(menu.tab() == Menu::Tab::Mods);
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

TEST_CASE("filters are switched on, reordered and adjusted from the Mods tab") {
    gd::Settings settings;
    Menu menu;
    menu.open();
    menu.show(Menu::Tab::Mods);
    menu.point(2, Menu::kSwitch); // The first that can be moved.
    const int third = settings.filters.items()[2].effect;
    CHECK(menu.handle(Command::Accept, settings) == Action::Changed);
    CHECK(settings.filters.items()[2].enabled);
    menu.point(2, Menu::kEarlier); // Not past the fixed ones.
    CHECK(menu.handle(Command::Accept, settings) == Action::None);
    menu.point(2, Menu::kLater);
    CHECK(menu.handle(Command::Accept, settings) == Action::Changed);
    CHECK(settings.filters.items()[3].effect == third);
    CHECK(menu.row() == 3); // The cursor follows.
    CHECK(menu.handle(Command::Left, settings) == Action::None); // To the arrow up.
    CHECK(menu.handle(Command::Accept, settings) == Action::Changed);
    CHECK(settings.filters.items()[2].effect == third);
    menu.point(2, Menu::kOptions);
    CHECK(menu.handle(Command::Accept, settings) == Action::None);
    REQUIRE(menu.editing() == 2);
    CHECK(menu.handle(Command::Right, settings) == Action::Changed);
    menu.point(0, 0); // A click left of the value lowers it.
    CHECK(menu.handle(Command::Accept, settings) == Action::Changed);
    CHECK(menu.handle(Command::Right, settings) == Action::Changed);
    CHECK(gd::parse_settings(gd::write_settings(settings)) == settings);
    CHECK(menu.handle(Command::Back, settings) == Action::None);
    CHECK(menu.editing() == -1);
    CHECK(menu.handle(Command::Back, settings) == Action::Close);
}

TEST_CASE("the last row of Mods switches the see-through menu, on both its pages") {
    gd::Settings settings;
    Menu menu;
    menu.open();
    menu.show(Menu::Tab::Mods);
    CHECK(menu.handle(Command::Up, settings) == Action::None); // From the tabs to the last row.
    CHECK(menu.row() == menu.rows() - 1);
    CHECK(menu.handle(Command::Accept, settings) == Action::Changed);
    CHECK(settings.see_through);
    CHECK(gd::parse_settings(gd::write_settings(settings)) == settings);
    menu.point(2, Menu::kOptions); // Composite video has options.
    CHECK(menu.handle(Command::Accept, settings) == Action::None);
    REQUIRE(menu.editing() == 2);
    menu.point(menu.rows() - 1, 0);
    CHECK(menu.handle(Command::Right, settings) == Action::Changed);
    CHECK_FALSE(settings.see_through);
}

TEST_CASE("a saved chain that misses filters or has nonsense keeps what it can") {
    const retrofx::Chain chain = retrofx::Chain::parse("crt:1:9999,-4;nothing:1:;scanlines:0:0.2");
    REQUIRE(chain.items().size() == retrofx::effects().size());
    const auto &crt = chain.items()[2];
    CHECK(std::string(retrofx::effects()[static_cast<std::size_t>(crt.effect)].id) == "crt");
    CHECK(crt.enabled);
    CHECK(crt.values[0] == doctest::Approx(0.03)); // Out of range: the default.
    CHECK(crt.values[1] == doctest::Approx(-4));
    CHECK_FALSE(chain.items()[3].enabled);
    CHECK(chain.items()[3].values[0] == doctest::Approx(0.2));
}

TEST_CASE("the edge smoothing filters stay at the head and cannot be moved") {
    retrofx::Chain chain = retrofx::Chain::parse("crt:1:;scale2x:1:;curved:0:");
    CHECK(chain.items()[0].effect == 0);
    CHECK(chain.items()[0].enabled);
    CHECK(chain.items()[1].effect == 1);
    CHECK_FALSE(chain.can_move(0, 1));
    CHECK_FALSE(chain.can_move(1, 1));
    CHECK_FALSE(chain.move(2, -1));
    CHECK(chain.move(2, 1));
}

TEST_CASE("an arrow is there only for a way the filter can go") {
    gd::Settings settings;
    Menu menu;
    menu.open();
    menu.show(Menu::Tab::Mods);
    const int last = static_cast<int>(settings.filters.items().size()) - 1;
    CHECK_FALSE(Menu::column_shown(settings.filters, 0, Menu::kLater));   // Fixed.
    CHECK_FALSE(Menu::column_shown(settings.filters, 2, Menu::kEarlier)); // Under the fixed ones.
    CHECK(Menu::column_shown(settings.filters, 2, Menu::kLater));         // Though it is off.
    CHECK_FALSE(Menu::column_shown(settings.filters, last, Menu::kLater));
    menu.point(0, Menu::kSwitch);
    CHECK(menu.handle(Command::Right, settings) == Action::None);
    CHECK(menu.column() == Menu::kOptions); // Over both.
    menu.point(2, Menu::kEarlier);
    CHECK(menu.handle(Command::Accept, settings) == Action::None);
}

TEST_CASE("of the two edge smoothing filters only one is on") {
    retrofx::Chain chain;
    chain.toggle(0); // Scale2x.
    chain.toggle(1); // xBR.
    CHECK_FALSE(chain.items()[0].enabled);
    CHECK(chain.items()[1].enabled);
    chain.toggle(0);
    CHECK(chain.items()[0].enabled);
    CHECK_FALSE(chain.items()[1].enabled);
    chain.toggle(0); // Both may be off.
    CHECK_FALSE(chain.active());
    const retrofx::Chain both = retrofx::Chain::parse("xbr:1:;crt:1:;scale2x:1:");
    CHECK(both.items()[0].enabled); // Scale2x, at the head whatever the line says.
    CHECK_FALSE(both.items()[1].enabled);
    CHECK(both.items()[2].enabled);
}

TEST_CASE("the vibration is switched in the Controls tab, and reset with the buttons") {
    gd::Settings settings;
    Menu menu;
    menu.open();
    menu.show(Menu::Tab::Controls);
    menu.point(Menu::kRumbleRow, 0);
    CHECK(menu.handle(Command::Accept, settings) == Action::Changed);
    CHECK_FALSE(settings.rumble);
    CHECK_FALSE(menu.waiting());
    CHECK_FALSE(gd::parse_settings(gd::write_settings(settings)).rumble);
    CHECK(menu.handle(Command::Right, settings) == Action::Changed);
    CHECK(settings.rumble);
    CHECK(menu.handle(Command::Left, settings) == Action::Changed);
    menu.point(Menu::kResetRow, 0);
    CHECK(menu.handle(Command::Accept, settings) == Action::Changed);
    CHECK(settings.rumble);
}

TEST_CASE("saving, loading and rewinding have bindings of their own") {
    gd::Settings settings;
    Menu menu;
    menu.open();
    menu.show(Menu::Tab::Controls);
    const int save = gd::kButtonCount;

    menu.point(save, 0);
    CHECK(menu.handle(Command::Accept, settings) == Action::None);
    CHECK(menu.assign(settings.keys[4], settings) == Action::Changed); // A's key: they swap.
    CHECK(settings.shortcut_keys[0] == gd::Settings{}.keys[4]);
    CHECK(settings.keys[4] == gd::Settings{}.shortcut_keys[0]);

    menu.point(save, 1); // Saving has no button to give A in exchange for its own.
    CHECK(menu.handle(Command::Accept, settings) == Action::None);
    CHECK(menu.assign(settings.pad[4], settings) == Action::None);
    CHECK(settings.shortcut_pad[0] == gd::kNoButton);
    CHECK(menu.handle(Command::Accept, settings) == Action::None);
    CHECK(menu.assign(gd::kPadRightTrigger, settings) == Action::Changed);
    CHECK(gd::parse_settings(gd::write_settings(settings)) == settings);

    menu.point(Menu::kResetRow, 0);
    CHECK(menu.handle(Command::Accept, settings) == Action::Changed);
    CHECK(settings.shortcut_keys == gd::Settings{}.shortcut_keys);
    CHECK(settings.shortcut_pad == gd::Settings{}.shortcut_pad);
}
