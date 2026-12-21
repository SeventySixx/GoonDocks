#include "app/play_session.hpp"

#include "game/collision.hpp"
#include "game/level.hpp"
#include "game/world.hpp"
#include "render/interior_image.hpp"
#include "render/play_image.hpp"

#include <cstdio>

namespace gd {
namespace {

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
    // Start is a development aid here, as is starting again instead of dying.
    if (input.without(state_.previous).held(Button::Start)) {
        state_.previous = input;
        respawn();
        return;
    }
    const int energy = state_.inventory.energy;
    const game::StepResult result = game::step(state_, pack_, input);
    if (state_.inventory.energy != energy) {
        // There is no status bar yet.
        std::printf("energy %d/%d\n", state_.inventory.energy, state_.inventory.max_energy());
        std::fflush(stdout);
    }
    if (result == game::StepResult::Lost) {
        respawn();
    }
}

std::optional<std::uint8_t> PlaySession::room() const {
    return state_.visit ? std::optional(state_.visit->room) : std::nullopt;
}

void PlaySession::respawn() {
    state_.visit.reset();
    state_.inventory = {}; // What happened so far stays, as after the original's deaths.
    state_.area = start_area_;
    state_.player = spawn_player(pack_, pack_.areas[start_area_], screen_);
    game::enter_area(state_, pack_);
}

IndexedImage PlaySession::image() const {
    if (state_.visit) {
        if (const auto *view = game::find_view(pack_, state_.visit->character)) {
            const bool other_foot = state_.visit->frames / kFramesPerStep % 2 != 0;
            return draw_interior(pack_, state_.visit->room, *view, state_.visit->choosing_way,
                                 other_foot);
        }
    }
    return draw_play(pack_, pack_.areas[state_.area], state_.player, state_.objects);
}

} // namespace gd
