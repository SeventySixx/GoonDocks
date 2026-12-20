#include "app/play_session.hpp"

#include "game/collision.hpp"
#include "game/damage.hpp"
#include "game/level.hpp"
#include "game/world.hpp"
#include "game/yoyo.hpp"
#include "render/interior_image.hpp"
#include "render/play_image.hpp"

#include <algorithm>
#include <array>
#include <cstdio>
#include <utility>

namespace gd {
namespace {

constexpr int kSpawnColumn = 0x80;
constexpr int kColumnsEachSide = 12; // Alternative spawn columns, a tile apart.
constexpr int kLowestRow = 0xC0;
constexpr int kHighestRow = 0x40;
constexpr int kFeet = 16;
constexpr int kFootSpread = 6;
constexpr int kOutOfScreenRow = 0xE0;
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
    const InputFrame pressed = input.without(previous_);
    ++clock_.frame;
    clock_.random = static_cast<std::uint8_t>(clock_.random + clock_.frame + 1);
    previous_ = input;
    if (pressed.held(Button::Start)) {
        respawn();
        return;
    }
    if (visit_) {
        step_visit(pressed);
        return;
    }
    // Up held, and nothing else, opens a door: standing there, or swimming past it. Up used to
    // leave a room must be released first.
    up_used_ = up_used_ && input.held(Button::Up);
    const bool swimming =
        player_.state == game::PlayerState::Swimming || player_.state == game::PlayerState::Sinking;
    const bool in_reach = swimming || player_.state == game::PlayerState::Standing;
    const bool only_up = input.held(Button::Up) && !input.held(Button::Left) &&
                         !input.held(Button::Right) && !input.held(Button::A) &&
                         !input.held(Button::B);
    if (in_reach && only_up && !up_used_) {
        if (const auto room = game::find_door(pack_, area_, player_)) {
            visit_ = Visit{*room, pack_.interiors.rooms[*room].character, false};
            return;
        }
    }
    const game::AreaExit exit =
        game::step_player(player_, pack_, pack_.areas[area_], objects_, input, pressed);
    // The original updates the objects even on the frame the player leaves them behind.
    game::step_yoyo(player_, objects_, pack_);
    game::step_objects(objects_, pack_, pack_.areas[area_], {player_.camera, player_.x, player_.y},
                       clock_);
    if (const auto next = game::cross_area(pack_, area_, exit, player_)) {
        area_ = *next;
        objects_ = game::load_objects(pack_.areas[area_], player_.camera, clock_, objects_);
    } else {
        const int energy = player_.energy;
        game::resolve_contacts(player_, objects_, pack_, clock_);
        if (player_.energy != energy) {
            // There is no status bar yet.
            std::printf("energy %d/%d\n", player_.energy, game::kStartEnergy);
            std::fflush(stdout);
        }
        // Nor dying: start again.
        if (player_.energy == 0) {
            respawn();
            return;
        }
    }
    // A dive goes past the edges of the screen.
    const bool diving = player_.state >= game::PlayerState::Diving;
    if (!diving && player_.y / game::kSubpixels >= kOutOfScreenRow) {
        respawn();
    }
}

void PlaySession::step_visit(InputFrame pressed) {
    ++visit_->frames;
    // Once chosen, GO cannot be given up: a way has to be taken.
    visit_->choosing_way = visit_->choosing_way || pressed.held(Button::A);
    const assets::RoomView *view = game::find_view(pack_, visit_->character);
    if (!visit_->choosing_way || view == nullptr) {
        return;
    }
    constexpr std::array<std::pair<Button, assets::Direction>, assets::kDirections> kWays{{
        {Button::Right, assets::Direction::Right},
        {Button::Left, assets::Direction::Left},
        {Button::Down, assets::Direction::Down},
        {Button::Up, assets::Direction::Up},
    }};
    for (const assets::Exit &exit : view->exits) {
        const bool chosen = std::any_of(kWays.begin(), kWays.end(), [&](const auto &way) {
            return way.second == exit.direction && pressed.held(way.first);
        });
        if (!chosen) {
            continue;
        }
        if (exit.inner) {
            visit_->character = exit.target;
            visit_->choosing_way = false;
        } else if (const auto arrival = game::leave_room(pack_, exit)) {
            area_ = arrival->area;
            player_ = arrival->player;
            visit_.reset();
            up_used_ = true;
            settle();
        }
        return;
    }
}

std::optional<std::uint8_t> PlaySession::room() const {
    return visit_ ? std::optional(visit_->room) : std::nullopt;
}

void PlaySession::respawn() {
    visit_.reset();
    area_ = start_area_;
    player_ = spawn_player(pack_, pack_.areas[area_], screen_);
    settle();
}

// The first step picks the standing sprite, so that there is one to draw at once.
void PlaySession::settle() {
    // Standing still, the player cannot leave the area.
    objects_ = game::load_objects(pack_.areas[area_], player_.camera, clock_);
    static_cast<void>(game::step_player(player_, pack_, pack_.areas[area_], objects_, {}, {}));
    game::step_objects(objects_, pack_, pack_.areas[area_], {player_.camera, player_.x, player_.y},
                       clock_);
}

IndexedImage PlaySession::image() const {
    if (visit_) {
        if (const auto *view = game::find_view(pack_, visit_->character)) {
            const bool other_foot = visit_->frames / kFramesPerStep % 2 != 0;
            return draw_interior(pack_, visit_->room, *view, visit_->choosing_way, other_foot);
        }
    }
    return draw_play(pack_, pack_.areas[area_], player_, objects_);
}

} // namespace gd
