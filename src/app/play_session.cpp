#include "app/play_session.hpp"

#include "game/collision.hpp"
#include "game/level.hpp"
#include "render/play_image.hpp"

namespace gd {
namespace {

constexpr int kSpawnColumn = 0x80;
constexpr int kColumnsEachSide = 12; // Alternative spawn columns, a tile apart.
constexpr int kLowestRow = 0xC0;
constexpr int kHighestRow = 0x40;
constexpr int kFeet = 16;
constexpr int kFootSpread = 6;
constexpr int kOutOfScreenRow = 0xE0;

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
                        .y = kHighestRow * game::kSubpixels};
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
            area_ = i;
            screen_ = static_cast<std::size_t>(screen);
            respawn();
            return true;
        }
    }
    return false;
}

void PlaySession::step(InputFrame input) {
    const InputFrame pressed = input.without(previous_);
    previous_ = input;
    if (pressed.held(Button::Start)) {
        respawn();
        return;
    }
    game::step_player(player_, pack_, pack_.areas[area_], input, pressed);
    if (player_.y / game::kSubpixels >= kOutOfScreenRow) {
        respawn();
    }
}

void PlaySession::respawn() {
    player_ = spawn_player(pack_, pack_.areas[area_], screen_);
    // The first step picks the standing sprite, so that there is one to draw at once.
    game::step_player(player_, pack_, pack_.areas[area_], {}, {});
}

IndexedImage PlaySession::image() const {
    return draw_play(pack_, pack_.areas[area_], player_);
}

} // namespace gd
