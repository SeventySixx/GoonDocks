// Synthetic rooms only: no ROM content may appear in the tests.
#include "app/rewind.hpp"
#include "app/save_slots.hpp"
#include "app/watch.hpp"
#include "config/settings.hpp"
#include "rewindfx/tape.hpp"

#include <doctest/doctest.h>

using namespace gd;

namespace {

save::Snapshot at_frame(int frame) {
    save::Snapshot snapshot;
    snapshot.game.player.x = frame;
    return snapshot;
}

assets::AssetPack one_area() {
    assets::AssetPack pack;
    pack.graphics_sets = {assets::GraphicsSet{}};
    pack.palettes = {{0, std::vector<std::uint8_t>(32, 1)}};
    assets::Theme theme;
    theme.blocks.resize(1);
    pack.themes = {theme};
    pack.areas.resize(1);
    pack.areas[0].index = 3;
    pack.areas[0].screens.resize(2);
    return pack;
}

} // namespace

TEST_CASE("rewinding goes back through the frames kept, two at a time, and stops at the first") {
    Rewind rewind;
    CHECK_FALSE(rewind.back());
    for (int frame = 1; frame <= 5; ++frame) {
        rewind.record(at_frame(frame));
    }
    CHECK(rewind.back()->game.player.x == 4);
    CHECK(rewind.back()->game.player.x == 2);
    CHECK(rewind.back()->game.player.x == 1);
    CHECK_FALSE(rewind.back());
}

TEST_CASE("a rewind that reaches the first frame is over until the key is let go") {
    Rewind rewind;
    for (int frame = 1; frame <= 3; ++frame) {
        rewind.record(at_frame(frame));
    }
    CHECK(rewind.back());
    CHECK_FALSE(rewind.spent());
    CHECK(rewind.back()->game.player.x == 1);
    CHECK(rewind.spent());
    rewind.record(at_frame(2)); // The game goes on, the key still held.
    CHECK(rewind.spent());
    rewind.release();
    CHECK_FALSE(rewind.spent());
}

TEST_CASE("rewinding keeps ten seconds, and nothing of a paused or loading game") {
    Rewind rewind;
    for (std::size_t frame = 0; frame < Rewind::kFrames + 7; ++frame) {
        rewind.record(at_frame(static_cast<int>(frame)));
    }
    CHECK(rewind.size() == Rewind::kFrames);

    rewind.clear();
    save::Snapshot still = at_frame(1);
    still.game.frozen = true;
    rewind.record(still);
    still = at_frame(2);
    still.game.pause.emplace();
    rewind.record(still);
    still = at_frame(3);
    still.game.loading = 4;
    rewind.record(still);
    CHECK(rewind.size() == 0);
}

TEST_CASE("a hit and a new area are noticed, but not what the program itself changed") {
    Watch watch;
    game::GameState state;
    state.inventory.energy = 20;
    state.loading = 3;
    CHECK_FALSE(watch.look(&state).new_area);
    state.loading = 0;
    CHECK_FALSE(watch.look(&state).new_area); // Where the game began.

    state.inventory.energy = 16;
    CHECK(watch.look(&state).hit);
    CHECK_FALSE(watch.look(&state).hit);
    state.inventory.energy = 24;
    CHECK_FALSE(watch.look(&state).hit);

    state.area = 2;
    state.loading = 3;
    CHECK_FALSE(watch.look(&state).new_area); // Still dark.
    state.loading = 0;
    CHECK(watch.look(&state).new_area);
    CHECK_FALSE(watch.look(&state).new_area);

    watch.reset();
    state.area = 1;
    state.inventory.energy = 1;
    const Watch::News news = watch.look(&state);
    CHECK_FALSE(news.new_area);
    CHECK_FALSE(news.hit);

    CHECK_FALSE(watch.look(nullptr).hit); // The game is left, and another begun.
    state.area = 0;
    CHECK_FALSE(watch.look(&state).new_area);
}

TEST_CASE("the slots go round, the autosave among them") {
    Settings settings;
    settings.turn_slot(-1);
    CHECK(settings.save_slot == kAutoSlot);
    settings.turn_slot(-1);
    CHECK(settings.save_slot == kSaveSlots);
    settings.turn_slot(1);
    CHECK(settings.save_slot == kAutoSlot);
    CHECK(parse_settings(write_settings(settings)).save_slot == kAutoSlot);
    CHECK(slot_name(kAutoSlot) == "Autosave");
    CHECK(slot_file("x", kAutoSlot).filename() == "autosave.sav");
    CHECK(slot_file("x", 2).filename() == "save2.sav");
}

TEST_CASE("a save shows the screen it was made on and where that is") {
    const assets::AssetPack pack = one_area();
    save::Snapshot snapshot;
    snapshot.game.loading = 5; // A dark frame is not what is shown.
    const auto preview = preview_save(save::write(snapshot, pack), pack);
    REQUIRE(preview);
    CHECK(preview->place == "Area 0-3");
    CHECK(preview->image.size() == static_cast<std::size_t>(kScreenWidth) * kScreenHeight);
    CHECK_FALSE(preview_save("not a save", pack));
}

TEST_CASE("the tape gives back what it kept, latest first, as long as a frame") {
    rewindfx::Tape tape(3, 2, {.hiss = 0.0F, .level = 1.0F, .wobble = 0.0F});
    CHECK(tape.rewind().empty()); // Nothing was ever heard.
    for (float value = 1; value <= 5; ++value) {
        const float frame[]{value, value + 0.5F};
        tape.record(frame);
    }
    CHECK(tape.size() == 3); // The newest.
    auto heard = tape.rewind(); // Frames 5 and 4, backwards, every other sample.
    REQUIRE(heard.size() == 2);
    CHECK(heard[0] == 5.5F);
    CHECK(heard[1] == 4.5F);
    heard = tape.rewind(); // Frame 3, the last there is.
    CHECK(heard[0] == 3.5F);
    heard = tape.rewind();
    REQUIRE(heard.size() == 2);
    CHECK(heard[0] == 0.0F); // Only the hiss, which is off here.
    tape.clear();
    CHECK(tape.rewind().empty());
}
