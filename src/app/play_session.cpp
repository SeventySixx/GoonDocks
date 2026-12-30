#include "app/play_session.hpp"

#include "game/collision.hpp"
#include "game/death.hpp"
#include "game/level.hpp"
#include "game/world.hpp"
#include "render/ending_image.hpp"
#include "render/interior_image.hpp"
#include "render/pause_image.hpp"
#include "render/picture_image.hpp"
#include "render/play_image.hpp"
#include "render/status_bar.hpp"

#include <algorithm>

namespace gd {
namespace {

constexpr std::uint8_t kBlack = 0x0F;
constexpr int kSpawnColumn = 0x80;
constexpr int kColumnsEachSide = 12; // Alternative spawn columns, a tile apart.
constexpr int kLowestRow = 0xC0;
constexpr int kHighestRow = 0x40;
constexpr int kFeet = 16;
constexpr int kFootSpread = 6;
constexpr int kFramesPerStep = 30; // Of the player walking on the spot in a room.

bool can_stand(const assets::AssetPack &pack, const assets::Area &area, int world_x, int y) {
    const auto solid = [&](int dx, int dy) {
        return game::is_solid(game::cell_kind(pack, area, world_x + dx, y + dy));
    };
    const bool grounded = solid(-kFootSpread, kFeet) || solid(kFootSpread, kFeet);
    bool blocked = false;
    for (const int dy : {-8, 0, 8}) {
        blocked = blocked || solid(-kFootSpread, dy) || solid(kFootSpread, dy);
    }
    return grounded && !blocked;
}

} // namespace

game::Player spawn_player(const assets::AssetPack &pack, const assets::Area &area,
                          std::size_t screen) {
    const int camera = (area.first_screen + static_cast<int>(screen)) * kScreenWidth;
    game::Player player{.camera = camera * game::kSubpixels,
                        .x = kSpawnColumn * game::kSubpixels,
                        .y = kHighestRow * game::kSubpixels,
                        .medium = game::medium_at(area, camera)};
    for (int i = 0; i <= 2 * kColumnsEachSide; ++i) {
        // 0, +1, -1, +2, -2...
        const int step = (i + 1) / 2 * (i % 2 == 1 ? 1 : -1);
        const int column = kSpawnColumn + step * game::kTileSize;
        for (int row = kLowestRow; row >= kHighestRow; row -= game::kTileSize) {
            if (can_stand(pack, area, camera + column, row)) {
                player.x = column * game::kSubpixels;
                player.y = row * game::kSubpixels;
                return player;
            }
        }
    }
    return player;
}

PlaySession::PlaySession(const assets::AssetPack &pack) : pack_(pack) {
    if (!pack_.areas.empty()) {
        respawn();
    }
}

bool PlaySession::select(int layer, int area, int screen) {
    for (std::size_t i = 0; i < pack_.areas.size(); ++i) {
        const assets::Area &candidate = pack_.areas[i];
        if (candidate.layer == layer && candidate.index == area && screen >= 0 &&
            static_cast<std::size_t>(screen) < candidate.screens.size()) {
            start_area_ = i;
            screen_ = static_cast<std::size_t>(screen);
            respawn();
            return true;
        }
    }
    return false;
}

void PlaySession::step(InputFrame input) {
    // Kept for the frames in which a view just chosen is not on screen yet.
    if (state_.visit && state_.visit->changing == 0) {
        leaving_ = state_.visit;
    }
    if (demo_) {
        game::step_demo(state_, *demo_, pack_);
    } else {
        game::set_view_width(state_, pack_, view_width_);
        game::step(state_, pack_, input);
    }
    if (retune_) {
        retune_ = false;
        // Nothing of a life being lost is taken up: its jingle has begun.
        const int tune = state_.ending  ? static_cast<int>(game::Sound::Finale)
                         : state_.visit ? game::room_tune(*state_.visit)
                                        : state_.music;
        if (tune > 0 && !state_.death) {
            auto &requests = state_.sounds.requests;
            requests.insert(requests.begin(), {static_cast<std::uint8_t>(tune), false});
        }
    }
}

bool PlaySession::start_demo(std::size_t demo) {
    game::DemoRun run;
    if (!game::start_demo(state_, run, pack_, demo)) {
        return false;
    }
    demo_ = run;
    return true;
}

void PlaySession::restore(const save::Snapshot &snapshot) {
    state_ = snapshot.game;
    start_area_ = snapshot.start_area;
    screen_ = snapshot.screen;
    leaving_ = snapshot.leaving;
    demo_.reset();
    retune_ = true;
}

void PlaySession::resume(const game::Inventory &inventory) {
    state_.inventory = inventory;
    state_.progress = game::password_progress();
}

bool PlaySession::left() const {
    if (state_.ending) {
        return state_.ending->stage == game::Ending::Stage::Leave;
    }
    return state_.death && state_.death->over.stage == game::GameOver::Stage::Leave;
}

std::optional<std::uint8_t> PlaySession::room() const {
    return state_.visit ? std::optional(state_.visit->room) : std::nullopt;
}

void PlaySession::respawn() {
    state_.visit.reset();
    state_.door.reset();
    state_.death.reset();
    state_.ending.reset();
    state_.pause.reset();
    state_.frozen = false;
    state_.theme = -1;
    state_.intro_played = false;
    state_.inventory = {}; // What happened so far stays, as after the original's deaths.
    state_.area = start_area_;
    state_.player = spawn_player(pack_, pack_.areas[start_area_], screen_);
    game::enter_area(state_, pack_);
}

IndexedImage PlaySession::image(int width) const {
    // The original loads dark.
    if (state_.loading > 0 || (demo_ && demo_->loading > 0)) {
        return IndexedImage(static_cast<std::size_t>(kScreenWidth) * kScreenHeight, 0x0F);
    }
    if (state_.ending) {
        return draw_ending(pack_, *state_.ending);
    }
    // The original keeps the theme it loaded the area with, also for the screens past a wall
    // that the list of themes gives another one (areas 0:7 and 2:4).
    assets::Area area = pack_.areas[state_.area];
    if (state_.theme >= 0) {
        for (assets::Screen &screen : area.screens) {
            screen.theme = static_cast<std::uint8_t>(state_.theme);
        }
    }
    if (state_.pause && game::pause_view(*state_.pause) != game::PauseView::World) {
        if (game::pause_view(*state_.pause) == game::PauseView::Dark) {
            return IndexedImage(static_cast<std::size_t>(kScreenWidth) * kScreenHeight, kBlack);
        }
        return draw_pause(pack_, *state_.pause, state_.inventory, area,
                          state_.player);
    }
    if (state_.visit) {
        const bool other_foot = state_.visit->frames / kFramesPerStep % 2 != 0;
        const int changing = state_.visit->changing;
        if (changing > game::kViewDarkFrames && leaving_) {
            return draw_interior(pack_, *leaving_, state_.inventory, other_foot, width);
        }
        if (changing > 0) {
            return IndexedImage(static_cast<std::size_t>(kScreenWidth) * kScreenHeight, kBlack);
        }
        return draw_interior(pack_, *state_.visit, state_.inventory, other_foot, width);
    }
    const assets::Theme &theme = pack_.themes[area.screens.front().theme];
    using Stage = game::Death::Stage;
    if (state_.death &&
        (state_.death->stage == Stage::Blank || state_.death->stage == Stage::Over)) {
        if (state_.death->stage == Stage::Over &&
            state_.death->over.stage == game::GameOver::Stage::Continue) {
            if (state_.death->timer <= game::kGameStartShown) {
                return draw_written(pack_, assets::kStartPicture, {});
            }
        } else if (state_.death->stage == Stage::Over) {
            return draw_written(pack_, assets::kGameOverPicture, state_.death->over.typing.cells);
        }
        return IndexedImage(static_cast<std::size_t>(kScreenWidth) * kScreenHeight, kBlack);
    }
    IndexedImage image;
    if (state_.door) {
        const game::DoorView view = game::door_view(*state_.door);
        if (view.blank) {
            return IndexedImage(static_cast<std::size_t>(kScreenWidth) * kScreenHeight, kBlack);
        }
        const DoorShown door{state_.door->x, state_.door->y, view.block, view.player};
        // Coming out, the objects of the area are not there yet.
        image = draw_play(pack_, area, state_.player,
                          state_.door->out ? game::Objects{} : state_.objects, &door, width);
    } else {
        image = draw_play(pack_, area, state_.player, state_.objects, nullptr, width);
    }
    draw_status_bar(pack_, theme, area.layer, state_.inventory, image);
    return image;
}

} // namespace gd
