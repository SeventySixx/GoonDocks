// Synthetic rooms only: no ROM content may appear in the tests.
#include "app/play_session.hpp"
#include "save/save_state.hpp"

#include <doctest/doctest.h>

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>

using namespace gd;

namespace {

assets::AssetPack two_areas() {
    assets::AssetPack pack;
    pack.source_hash.fill(0xA5);
    pack.areas.resize(2);
    pack.areas[0].screens.resize(2);
    pack.areas[1].layer = 1;
    pack.areas[1].index = 4;
    pack.areas[1].screens.resize(3);
    return pack;
}

// Something in every structure, away from its default. tests/data/save_v1.sav holds it as the
// first version of the format wrote it: change neither.
save::Snapshot full_snapshot() {
    save::Snapshot snapshot;
    snapshot.start_area = 0;
    snapshot.screen = 1;
    game::GameState &state = snapshot.game;
    state.area = 1;
    state.player = {.camera = 1234, .x = 25600, .y = 4321, .speed_x = -300, .speed_y = 512,
                    .state = game::PlayerState::Jumping, .facing_left = true,
                    .medium = game::Medium::Water};
    state.player.animation = {game::AnimationId::Jump, 2, 3, true, 9};
    state.objects.slots[3] = {.type = game::ObjectType::Shuttle, .x = -512, .y = 40,
                              .hidden = true, .hit_points = 7};
    state.objects.slots[15].delay = 4;
    state.objects.yoyo.stage = game::Yoyo::Stage::Back;
    state.objects.shots[1] = {.type = game::Arm::kBoomerang, .speed_y = -40, .left = true};
    state.objects.arms[0].timer = 11;
    state.objects.opened[2] = true;
    state.objects.falling[1] = {5, 6};
    state.objects.columns_figures = {1, -1, 3, -1, 5};
    state.objects.drop_countdown = 1;
    state.inventory.energy = 17;
    state.inventory.keys = 3;
    state.inventory.has_boomerang = true;
    state.inventory.rescued = 0x2B;
    state.progress = {12, 4, true};
    state.clock = {200, 99};
    state.visit.emplace();
    state.visit->room = 8;
    state.visit->mode = game::Visit::Mode::Tools;
    state.visit->message = 14;
    state.visit->locked = game::Visit::Locked::Thing;
    state.visit->tune = 2;
    state.visit->finale.emplace();
    state.visit->finale->stage = game::Finale::Stage::Cheer;
    state.visit->finale->sprites[1] = {3, 4, 5};
    state.door.emplace(game::DoorScene{true, 12, 6, 300, -8, {1, 2}});
    state.death.emplace();
    state.death->stage = game::Death::Stage::Over;
    state.death->over.stage = game::GameOver::Stage::Shown;
    state.death->over.typing.cells = {{100, 7}, {101, 8}};
    state.death->over.password[13] = 21;
    state.ending.emplace();
    state.ending->x = 17;
    state.ending->typing.line = 3;
    state.pause.emplace();
    state.pause->choice = 6;
    state.pause->closing = 2;
    state.previous.press(Button::Left);
    state.previous.press(Button::Start);
    state.up_used = true;
    state.frozen = true;
    state.loading = 5;
    state.theme = 6;
    state.music = 0x47;
    state.intro_played = true;
    state.area_entered = true;
    snapshot.leaving = state.visit;
    snapshot.leaving->character = 31;
    return snapshot;
}

void check_full(const save::Snapshot &read) {
    const save::Snapshot expected = full_snapshot();
    CHECK(read.start_area == expected.start_area);
    CHECK(read.screen == expected.screen);
    CHECK(read.game.area == expected.game.area);
    CHECK(read.game.player == expected.game.player);
    CHECK(read.game.objects == expected.game.objects);
    CHECK(read.game.inventory == expected.game.inventory);
    CHECK(read.game.progress == expected.game.progress);
    CHECK(read.game.previous == expected.game.previous);
    CHECK(read.game.death->over.typing.cells == expected.game.death->over.typing.cells);
    CHECK(read.game.death->over.password == expected.game.death->over.password);
    CHECK(read.game.visit->finale->sprites == expected.game.visit->finale->sprites);
    CHECK(read.leaving->character == 31);
}

std::string without_checksum(std::string text) {
    text.erase(text.rfind("check="));
    return text;
}

// As write() closes a text.
std::string sealed(const std::string &body) {
    std::uint64_t hash = 0xCBF29CE484222325ULL;
    for (const char character : body) {
        hash = (hash ^ static_cast<unsigned char>(character)) * 0x100000001B3ULL;
    }
    return body + "check=" + std::to_string(hash) + '\n';
}

} // namespace

TEST_CASE("a saved game comes back as it was") {
    const assets::AssetPack pack = two_areas();
    const std::string text = save::write(full_snapshot(), pack);
    const save::ReadResult read = save::read(text, pack);
    REQUIRE(read.snapshot);
    check_full(*read.snapshot);
    CHECK(save::write(*read.snapshot, pack) == text);
}

TEST_CASE("a save of the first version of the format is still read") {
    const assets::AssetPack pack = two_areas();
    const auto text = save::read_file(std::filesystem::path(GD_TEST_DATA) / "save_v1.sav");
    REQUIRE(text);
    const save::ReadResult read = save::read(*text, pack);
    REQUIRE(read.snapshot);
    check_full(*read.snapshot);
}

TEST_CASE("values a save lacks keep their defaults, and unknown ones are passed over") {
    const assets::AssetPack pack = two_areas();
    std::string body = without_checksum(save::write(full_snapshot(), pack));
    const std::size_t energy = body.find("game.inventory.energy=");
    body.erase(energy, body.find('\n', energy) + 1 - energy);
    body += "game.something_new=4\n";
    const save::ReadResult read = save::read(sealed(body), pack);
    REQUIRE(read.snapshot);
    CHECK(read.snapshot->game.inventory.energy == game::Inventory{}.energy);
    CHECK(read.snapshot->game.inventory.keys == 3);
}

TEST_CASE("a save that is damaged, newer or of another cartridge is refused") {
    assets::AssetPack pack = two_areas();
    std::string text = save::write(full_snapshot(), pack);
    CHECK_FALSE(save::read("", pack).snapshot);
    CHECK_FALSE(save::read(text.substr(0, text.size() / 2), pack).snapshot);
    std::string changed = text;
    changed[changed.find("energy=17") + 7] = '9';
    CHECK(save::read(changed, pack).error == "the save is damaged");
    std::string newer = without_checksum(text);
    newer.replace(0, newer.find('\n'), "goondocks-save=2");
    CHECK(save::read(sealed(newer), pack).error == "the save is from a newer GoonDocks");
    pack.source_hash.fill(0);
    CHECK(save::read(text, pack).error == "the save is of another cartridge");
}

TEST_CASE("writing a save keeps the one before") {
    const auto folder = std::filesystem::temp_directory_path() / "goondocks_save_test";
    std::filesystem::remove_all(folder);
    const auto path = folder / "save1.sav";
    CHECK_FALSE(save::read_file(path));
    CHECK(save::write_file(path, "first"));
    CHECK(save::write_file(path, "second"));
    CHECK(save::read_file(path) == "second");
    CHECK(save::read_file(folder / "save1.sav.bak") == "first");
    std::filesystem::remove_all(folder);
}

TEST_CASE("a session gone on from a save plays as the one that was saved") {
    assets::AssetPack pack = two_areas();
    assets::Tile dot{};
    pack.graphics_sets = {assets::GraphicsSet{{assets::TilePatch{0, {dot}}}}};
    pack.palettes = {{0, std::vector<std::uint8_t>(32, 1)}};
    assets::Theme theme;
    theme.collision_limits = {1, 2, 3};
    theme.blocks.resize(2);
    theme.blocks[1].tiles.fill(2);
    pack.themes = {theme};
    for (assets::Screen &screen : pack.areas[0].screens) {
        for (std::size_t column = 0; column < 8; ++column) {
            screen.blocks[5 * 8 + column] = 1;
        }
    }
    pack.sprites = {{7, {}}};
    pack.animations = {{.id = 0, .holds = true, .sprites = {7}}};

    PlaySession first(pack);
    InputFrame right;
    right.press(Button::Right);
    for (int i = 0; i < 25; ++i) {
        first.step(right);
    }
    const std::string text = save::write(first.snapshot(), pack);
    const save::ReadResult read = save::read(text, pack);
    REQUIRE(read.snapshot);
    PlaySession second(pack);
    second.restore(*read.snapshot);
    for (int i = 0; i < 60; ++i) {
        InputFrame input = i < 30 ? right : InputFrame{};
        if (i == 10) {
            input.press(Button::A);
        }
        first.step(input);
        second.step(input);
        CHECK(save::write(first.snapshot(), pack) == save::write(second.snapshot(), pack));
    }
    CHECK(first.image() == second.image());
}
