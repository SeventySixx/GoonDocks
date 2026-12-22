#include "app/play_session.hpp"

#include "game/collision.hpp"
#include "game/level.hpp"
#include "game/world.hpp"
#include "render/interior_image.hpp"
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
constexpr int kSubWeaponChoices = 3;
constexpr int kWeaponChoices = 3;
constexpr int kDevelopmentStock = 9;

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
    // Start is a development aid, except after the last life, where it goes on.
    if (!state_.death && input.without(state_.previous).held(Button::Start)) {
        state_.previous = input;
        respawn();
        return;
    }
    // Until the pause menu exists, Select chooses the sub-weapon (none, bombs, flames) and fills its
    // stock; with Up held, the weapon of B (yo-yo, slingshot, boomerang).
    if (!state_.death && !state_.visit && input.without(state_.previous).held(Button::Select) &&
        input.held(Button::Up)) {
        game::Inventory &inventory = state_.inventory;
        inventory.weapon = (inventory.weapon + 1) % kWeaponChoices;
        inventory.has_slingshot = inventory.weapon == 1;
        inventory.slingshot_shots = inventory.weapon == 1 ? kDevelopmentStock : 0;
        inventory.has_boomerang = inventory.has_boomerang || inventory.weapon == 2;
    } else if (!state_.death && !state_.visit &&
               input.without(state_.previous).held(Button::Select)) {
        game::Inventory &inventory = state_.inventory;
        inventory.sub_weapon = (inventory.sub_weapon + 1) % kSubWeaponChoices;
        (inventory.sub_weapon == 1 ? inventory.ammo_1 : inventory.ammo_2) =
            inventory.sub_weapon == 0 ? 0 : kDevelopmentStock;
        inventory.max_ammo_1 = std::max(inventory.max_ammo_1, inventory.ammo_1);
        inventory.max_ammo_2 = std::max(inventory.max_ammo_2, inventory.ammo_2);
    }
    game::step(state_, pack_, input);
}

std::optional<std::uint8_t> PlaySession::room() const {
    return state_.visit ? std::optional(state_.visit->room) : std::nullopt;
}

void PlaySession::respawn() {
    state_.visit.reset();
    state_.death.reset();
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
    const assets::Area &area = pack_.areas[state_.area];
    const int camera = state_.player.camera / game::kSubpixels;
    const int screen = std::clamp(camera / kScreenWidth - area.first_screen, 0,
                                  static_cast<int>(area.screens.size()) - 1);
    const assets::Theme &theme = pack_.themes[area.screens[static_cast<std::size_t>(screen)].theme];
    using Stage = game::Death::Stage;
    if (state_.death &&
        (state_.death->stage == Stage::Blank || state_.death->stage == Stage::Over)) {
        IndexedImage blank(static_cast<std::size_t>(kScreenWidth) * kScreenHeight, kBlack);
        if (state_.death->stage == Stage::Over) {
            draw_game_over(pack_, theme, area.layer, blank);
        }
        return blank;
    }
    IndexedImage image = draw_play(pack_, area, state_.player, state_.objects);
    draw_status_bar(pack_, theme, area.layer, state_.inventory, image);
    return image;
}

} // namespace gd
