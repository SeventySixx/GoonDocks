// Synthetic rooms only: no ROM content may appear in the tests.
#include "game/rooms.hpp"

#include <doctest/doctest.h>

using namespace gd;
using namespace gd::game;

namespace {

constexpr int kNothingHere = 0x11;

assets::AssetPack rooms_pack(assets::RoomView view) {
    assets::AssetPack pack;
    view.character = 3;
    pack.interiors.views = {view};
    pack.interiors.messages.assign(96, {1, 2});
    return pack;
}

// Presses a button, lets a chosen command run, and whatever is said be typed out.
void press(Visit &visit, const assets::AssetPack &pack, Inventory &inventory, Button button) {
    InputFrame input;
    input.press(button);
    step_room(visit, pack, inventory, input, input);
    step_room(visit, pack, inventory, {}, {}); // A command runs on the frame after.
    for (int i = 0; i < 100 && visit.typing(pack); ++i) {
        step_room(visit, pack, inventory, {}, {});
    }
}

void take(Visit &visit, const assets::AssetPack &pack, Inventory &inventory) {
    visit.command = static_cast<int>(Command::Take);
    press(visit, pack, inventory, Button::A);
}

} // namespace

TEST_CASE("the menu's cursor goes round, and GO can be given up with Start") {
    const assets::AssetPack pack = rooms_pack({});
    Inventory inventory;
    Visit visit;
    look_at(visit, pack, inventory, 3);
    press(visit, pack, inventory, Button::Up);
    CHECK(visit.command == static_cast<int>(Command::Tools));
    press(visit, pack, inventory, Button::Down);
    CHECK(visit.command == static_cast<int>(Command::Go));
    press(visit, pack, inventory, Button::A);
    CHECK(visit.mode == Visit::Mode::Way);
    press(visit, pack, inventory, Button::Start);
    CHECK(visit.mode == Visit::Mode::Menu);
}

TEST_CASE("a message is typed a character every six frames, and the menu waits for it") {
    const assets::AssetPack pack = rooms_pack({.greeting = 5});
    Inventory inventory;
    Visit visit;
    look_at(visit, pack, inventory, 3);
    InputFrame down;
    down.press(Button::Down);
    CHECK(visit.text(pack).empty());
    step_room(visit, pack, inventory, down, down); // The first comes at once.
    CHECK(visit.text(pack).size() == 1);
    for (int i = 0; i < 5; ++i) {
        step_room(visit, pack, inventory, down, down);
    }
    CHECK(visit.text(pack).size() == 1);
    CHECK(visit.command == 0);
    // Two characters and the end of the message.
    for (int i = 0; i < 7; ++i) {
        step_room(visit, pack, inventory, {}, {});
    }
    CHECK_FALSE(visit.typing(pack));
    CHECK(visit.text(pack).size() == 2);
}

TEST_CASE("a box of bombs is taken once, and chooses itself") {
    const assets::AssetPack pack = rooms_pack({.has_item = true, .item = 0xC5});
    Inventory inventory;
    Visit visit;
    look_at(visit, pack, inventory, 3);
    take(visit, pack, inventory);
    CHECK(inventory.bomb_boxes == 0x02);
    CHECK(inventory.ammo_1 == 5);
    CHECK(inventory.max_ammo_1 == 5);
    CHECK(inventory.sub_weapon == 1);
    CHECK_FALSE(can_take(visit, inventory));
    take(visit, pack, inventory);
    CHECK(visit.message == kNothingHere);
    CHECK(inventory.max_ammo_1 == 5);
}

TEST_CASE("a key holder holds two more keys, up to eight") {
    const assets::AssetPack pack = rooms_pack({.has_item = true, .item = 0xC0});
    Inventory inventory;
    inventory.max_keys = 8;
    inventory.keys = 3;
    Visit visit;
    look_at(visit, pack, inventory, 3);
    take(visit, pack, inventory);
    CHECK(inventory.max_keys == 8);
    CHECK(inventory.keys == 3);
    CHECK(inventory.key_holders == 0x01);
}

TEST_CASE("tools and equipment go to their own places") {
    Inventory inventory;
    Visit visit;
    const assets::AssetPack ladder = rooms_pack({.has_item = true, .item = 5});
    look_at(visit, ladder, inventory, 3);
    take(visit, ladder, inventory);
    CHECK(inventory.tools == 0x20);
    const assets::AssetPack glasses = rooms_pack({.has_item = true, .item = 9});
    look_at(visit, glasses, inventory, 3);
    take(visit, glasses, inventory);
    CHECK(inventory.equipment == 0x02);
}

TEST_CASE("whoever gave something has something else to say afterwards") {
    const assets::AssetPack pack =
        rooms_pack({.has_item = true, .item = 8, .greeting = 0x22, .farewell = 0x55});
    Inventory inventory;
    Visit visit;
    look_at(visit, pack, inventory, 3);
    CHECK(visit.message == 0x22);
    press(visit, pack, inventory, Button::Start);
    for (int i = 0; i < 100 && visit.typing(pack); ++i) {
        step_room(visit, pack, inventory, {}, {});
    }
    take(visit, pack, inventory);
    look_at(visit, pack, inventory, 3);
    CHECK(visit.message == 0x55);
}

namespace {

void use_tool(Visit &visit, const assets::AssetPack &pack, Inventory &inventory) {
    visit.command = static_cast<int>(Command::Tools);
    press(visit, pack, inventory, Button::A);
    press(visit, pack, inventory, Button::A);
}

// Strikes where the cursor starts, in the middle of the view.
void hit(Visit &visit, const assets::AssetPack &pack, Inventory &inventory) {
    visit.command = static_cast<int>(Command::Hit);
    press(visit, pack, inventory, Button::A);
    press(visit, pack, inventory, Button::A);
}

assets::AssetPack struck_pack(assets::RoomView view) {
    view.target_x = 0x80;
    view.target_y = 0x80;
    assets::AssetPack pack = rooms_pack(view);
    pack.graphics_sets.resize(1);
    pack.interiors.rooms = {{.graphics_set = 0x0C, .character = 3, .hint = 7}};
    return pack;
}

constexpr std::uint8_t kHammer = 0x40;
constexpr std::uint8_t kLadder = 0x20;
constexpr std::uint8_t kKey = 0x10;
constexpr std::uint8_t kGlasses = 0x08;

} // namespace

TEST_CASE("the tools' menu goes over what is owned, and B turns the page") {
    const assets::AssetPack pack = struck_pack({});
    Inventory inventory;
    inventory.tools = kLadder | kGlasses;
    Visit visit;
    look_at(visit, pack, inventory, 3);
    visit.command = static_cast<int>(Command::Tools);
    press(visit, pack, inventory, Button::A);
    REQUIRE(visit.mode == Visit::Mode::Tools);
    CHECK(visit.tool_slot == 2);
    press(visit, pack, inventory, Button::Down);
    CHECK(visit.tool_slot == 2);
    press(visit, pack, inventory, Button::B);
    CHECK(visit.tool_page == 1);
    CHECK(visit.tool_slot == 0);
    press(visit, pack, inventory, Button::Start);
    CHECK(visit.mode == Visit::Mode::Menu);
}

TEST_CASE("hitting the right place brings out what is hidden there") {
    const assets::AssetPack pack =
        struck_pack({.item = 0xC4, .flags = assets::kFlagHidden});
    Inventory inventory;
    Visit visit;
    look_at(visit, pack, inventory, 3);
    CHECK_FALSE(can_take(visit, inventory));
    visit.command = static_cast<int>(Command::Hit);
    press(visit, pack, inventory, Button::A);
    InputFrame left;
    left.press(Button::Left);
    for (int i = 0; i < 16; ++i) {
        step_room(visit, pack, inventory, left, left);
    }
    press(visit, pack, inventory, Button::A);
    CHECK(visit.message == kNothingHere);
    hit(visit, pack, inventory);
    CHECK(can_take(visit, inventory));
    look_at(visit, pack, inventory, 3);
    CHECK_FALSE(can_take(visit, inventory));
}

TEST_CASE("a piece of the locator already had is found again where it was hit for") {
    const assets::AssetPack pack =
        struck_pack({.item = 0xF2, .flags = assets::kFlagHidden});
    Inventory inventory;
    inventory.locator = 0x04;
    Visit visit;
    look_at(visit, pack, inventory, 3);
    CHECK_FALSE(can_take(visit, inventory));
    hit(visit, pack, inventory);
    CHECK(can_take(visit, inventory));
    take(visit, pack, inventory);
    CHECK_FALSE(can_take(visit, inventory));
    CHECK(inventory.locator == 0x04);
}

TEST_CASE("a way up behind a wall takes the hammer, then a ladder") {
    const assets::AssetPack pack = struck_pack(
        {.flags = assets::kFlagHidden | assets::kFlagHammer | assets::kFlagSecret | 1});
    Inventory inventory;
    inventory.tools = kHammer;
    Visit visit;
    look_at(visit, pack, inventory, 3);
    hit(visit, pack, inventory);
    CHECK(visit.secret == -1);
    use_tool(visit, pack, inventory);
    CHECK(visit.command == static_cast<int>(Command::Hit));
    hit(visit, pack, inventory);
    CHECK(visit.secret == 1);
    CHECK_FALSE(visit.up_open);
    inventory.tools = kLadder;
    use_tool(visit, pack, inventory);
    CHECK(visit.ladder == assets::kLadderHigh);
    CHECK(visit.up_open);
}

TEST_CASE("a key frees a Goonie, who gives more room for energy") {
    const assets::AssetPack pack = struck_pack({.item = 0xE2, .unlock_message = 0x3E});
    Inventory inventory;
    inventory.tools = kKey;
    inventory.energy = 1;
    Visit visit;
    look_at(visit, pack, inventory, 3);
    use_tool(visit, pack, inventory);
    CHECK(inventory.rescued == 0); // No keys.
    inventory.keys = 1;
    use_tool(visit, pack, inventory);
    CHECK(inventory.keys == 0);
    CHECK(inventory.rescued == 0x04);
    CHECK(inventory.locator == 0x04);
    CHECK(inventory.energy_levels == kStartEnergyLevels + 1);
    CHECK(inventory.energy == inventory.max_energy());
    CHECK(visit.message == 0x3E);
}

TEST_CASE("a key opens a locked thing and shows what was in it") {
    const assets::AssetPack pack = struck_pack({.item = 0xE7, .unlocked_item = 3});
    Inventory inventory;
    inventory.tools = kKey;
    inventory.keys = 2;
    Visit visit;
    look_at(visit, pack, inventory, 3);
    use_tool(visit, pack, inventory);
    CHECK(inventory.keys == 1);
    CHECK(can_take(visit, inventory));
    take(visit, pack, inventory);
    CHECK(inventory.tools == (kKey | kGlasses));
}

TEST_CASE("Annie's door opens with a key once the others are free, and the finale plays") {
    assets::AssetPack pack = rooms_pack({.item = 0xEF});
    pack.story.finale.doors.assign(assets::kDoorSteps, {0, 0});
    pack.story.finale.twinkles = {{.delay = 3, .sprites = {}}, {.delay = 2, .sprites = {}}};
    Inventory inventory;
    inventory.keys = 1;
    inventory.tools = 0x10; // The key.
    Visit visit;
    look_at(visit, pack, inventory, 3);
    const auto use_key = [&] {
        visit.command = static_cast<int>(Command::Tools);
        press(visit, pack, inventory, Button::A);
        press(visit, pack, inventory, Button::A);
    };
    inventory.rescued = 0x3E;
    use_key();
    CHECK_FALSE(visit.finale);

    inventory.rescued = 0x3F;
    use_key();
    REQUIRE(visit.finale);
    CHECK(inventory.keys == 1);
    for (int i = 0; i < 104; ++i) {
        step_room(visit, pack, inventory, {}, {});
    }
    CHECK(visit.finale->doors == static_cast<int>(assets::kDoorSteps));
    CHECK(visit.character == assets::kFinaleView);
    CHECK(visit.message == 0x26);
    for (int i = 0; i < 500 && visit.finale->stage != Finale::Stage::Over; ++i) {
        step_room(visit, pack, inventory, {}, {});
    }
    CHECK(visit.finale->stage == Finale::Stage::Over);
    CHECK(visit.message == 0x5D);
}
