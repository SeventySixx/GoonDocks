#pragma once

#include "assets/asset_pack.hpp"
#include "core/input_frame.hpp"
#include "game/demo.hpp"
#include "game/state.hpp"
#include "render/room_image.hpp"
#include "save/save_state.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>

namespace gd {

// The player in the world, from a chosen screen. Ladders lead to other areas, and Up at a door to
// a first-person room: there A chooses GO and a direction takes that way out. Start
// returns to the chosen screen, and so does falling out of the screen.
class PlaySession {
public:
    // The pack must be valid and outlive the session.
    explicit PlaySession(const assets::AssetPack &pack);

    // False, changing nothing, if there is no such screen.
    [[nodiscard]] bool select(int layer, int area, int screen);
    void step(InputFrame input);
    // Plays a demo of play instead: step() then takes no notice of what it is given. False if
    // the pack has no such demo.
    [[nodiscard]] bool start_demo(std::size_t demo);
    [[nodiscard]] bool demo_over() const { return demo_ && demo_->over; }
    // The dark frames with which a game begins.
    void load() { state_.loading = game::kLoadFrames - 1; }
    // The game as it stands, to be kept, and as it was kept, to go on from; the music starts
    // again on the next step.
    [[nodiscard]] save::Snapshot snapshot() const { return {state_, start_area_, screen_, leaving_}; }
    void restore(const save::Snapshot &snapshot);
    // Takes up a game from what a password says, at the place already selected.
    void resume(const game::Inventory &inventory);
    // Whether the player has given the game up, after the last life.
    [[nodiscard]] bool left() const;
    // What the last step asked to be heard, and how the sound driver is to take it.
    [[nodiscard]] const game::Sounds &sounds() const { return state_.sounds; }
    [[nodiscard]] bool frozen() const { return state_.frozen; }
    [[nodiscard]] bool restricts_sounds() const { return game::restricts_sounds(state_); }

    // The whole state, for the tools that compare a game with the original's.
    [[nodiscard]] game::GameState &state() { return state_; }
    [[nodiscard]] const game::GameState &state() const { return state_; }
    [[nodiscard]] const game::Player &player() const { return state_.player; }
    // The number of the first-person room the player is in, if any.
    [[nodiscard]] std::optional<std::uint8_t> room() const;
    // How wide the playfield in sight is: what appears and vanishes goes by it, not in demos.
    void set_view_width(int width) { view_width_ = width; }
    // The playfield takes the width given; the screens that do not scroll are always 256.
    [[nodiscard]] IndexedImage image(int width = kScreenWidth) const;

private:
    void respawn();

    const assets::AssetPack &pack_;
    std::size_t start_area_ = 0;
    std::size_t screen_ = 0;
    game::GameState state_;
    std::optional<game::DemoRun> demo_;
    std::optional<game::Visit> leaving_; // The view of a room as it was before the last step.
    bool retune_ = false;                // A game just restored has its music to ask for.
    int view_width_ = kScreenWidth;
};

// Where to put a player entering a screen: standing near its middle, low rather than high. Not
// the original's entry points, which are not decoded yet.
[[nodiscard]] game::Player spawn_player(const assets::AssetPack &pack, const assets::Area &area,
                                        std::size_t screen);

} // namespace gd
