#pragma once

#include "core/screen.hpp"
#include "assets/asset_pack.hpp"
#include "core/input_frame.hpp"
#include "game/door.hpp"
#include "game/ending.hpp"
#include "game/game_over.hpp"
#include "game/inventory.hpp"
#include "game/objects.hpp"
#include "game/pause.hpp"
#include "game/player.hpp"
#include "game/rooms.hpp"
#include "game/sounds.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>

// The whole game at one frame, grouped by how long it lasts (decision 19), and the step that
// advances it: moving, doors and rooms, going from area to area, objects, damage and losing lives.
namespace gd::game {

// A life being lost.
struct Death {
    enum class Stage : std::uint8_t { Start, Falling, Lying, Gone, Blank, Over };
    Stage stage = Stage::Start;
    int timer = 0;
    GameOver over; // After the last life.
};

// Loading an area the original keeps the screen dark, and its frame counter stands for the last
// few frames, when it is late. Measured: 26 frames from leaving to the first of play, and 24 more black ones
// before loading after a life is lost.
inline constexpr int kLoadFrames = 26;
inline constexpr int kWayFrames = 3; // The direction counts from the second frame after GO.
inline constexpr int kViewChangeFrames = 6; // The words of another view begin this much later.
// Another view is on screen this many frames after it has been chosen: the old one stays for the
// first of them, and the screen is dark for the rest.
inline constexpr int kViewFrames = 10;
inline constexpr int kViewDarkFrames = 7;
inline constexpr int kLateFrames = 7;
inline constexpr int kDeathDarkFrames = 24;

struct GameState {
    Player player;
    Objects objects; // Of the area: loaded again with each one.
    Inventory inventory;
    Progress progress;
    Clock clock;
    std::size_t area = 0; // Index in the pack.
    std::optional<Visit> visit;
    std::optional<DoorScene> door; // The rest of the game waits.
    std::optional<Death> death;
    std::optional<Ending> ending; // After the finale: nothing else goes on.
    std::optional<Pause> pause; // The rest of the game waits.
    InputFrame previous; // Buttons held on the last frame.
    bool up_used = false;
    bool frozen = false; // Paused with Select.
    int loading = 0;     // Frames of dark left: nothing else goes on.
    bool demo = false;   // The demo of play draws its random numbers from the frame counter.
    // Music, chosen when an area is come into.
    int theme = -1; // Whose tune plays, or none.
    int music = -1; // The tune last asked for in the open, or none: a saved game takes it up.
    bool intro_played = false;
    bool area_entered = false;
    Sounds sounds; // Of the last frame.
    // How wide the playfield in sight is, over 256 in widescreen. The window's, not the game's:
    // it is not saved.
    int view_width = kScreenWidth;
};

// Loads the objects of the area the player has just appeared in, and picks the standing sprite, so
// that there is one to draw at once. The pack must be valid, the area one of its own.
void enter_area(GameState &state, const assets::AssetPack &pack);

// While the player dies, the sound driver lets in only a few sounds.
[[nodiscard]] bool restricts_sounds(const GameState &state);

// The player as the objects of the area see them, with what is in sight.
[[nodiscard]] Viewer viewer_of(const GameState &state, const assets::AssetPack &pack);

// Changes view_width, bringing in what the new view shows.
void set_view_width(GameState &state, const assets::AssetPack &pack, int width);

// Advances one frame.
void step(GameState &state, const assets::AssetPack &pack, InputFrame input);

} // namespace gd::game
