#include "game/death.hpp"

#include "core/screen.hpp"
#include "game/collision.hpp"
#include "game/damage.hpp"
#include "game/level.hpp"
#include "game/world.hpp"

#include <algorithm>

namespace gd::game {
namespace {

constexpr int kGravity = 0x18;
constexpr int kFootSpread = 6;
constexpr int kBodyBelow = 8; // Ground this far below the reference point stops the fall.
constexpr int kOutRow = 0xE0;
constexpr int kHiddenRow = 0xF8;
constexpr int kLieFrames = 60;
constexpr int kSunkFrames = 0x18; // Fallen off the screen while dying,
constexpr int kFallFrames = 0x4C; // or while alive.
constexpr int kBlankFrames = 25;
constexpr int kMostRestartEnergy = 4 * kEnergyPerLevel;

// Only the right side counts: the original probes both and looks at the second.
[[nodiscard]] bool on_ground(const GameState &state, const assets::AssetPack &pack) {
    const Player &player = state.player;
    const int column = player.camera / kSubpixels + player.x / kSubpixels + kFootSpread;
    const int row = player.y / kSubpixels + kBodyBelow;
    return is_solid(cell_kind(pack, pack.areas[state.area], column, row & 0xFF));
}

void sink(Death &death, int frames) {
    death.stage = Death::Stage::Gone;
    death.timer = frames;
}

void fall(GameState &state, const assets::AssetPack &pack) {
    Player &player = state.player;
    player.speed_y -= kGravity;
    player.y -= player.speed_y;
    if (player.y / kSubpixels >= kOutRow) {
        player.y = kHiddenRow * kSubpixels;
        sink(*state.death, kSunkFrames);
    } else if (on_ground(state, pack)) {
        start_animation(player.animation, player.medium == Medium::Water ? AnimationId::LieInWater
                                                                         : AnimationId::Lie);
        state.death->stage = Death::Stage::Lying;
        state.death->timer = kLieFrames;
    }
}

// Back at the restart place for the part of the area where the life was lost.
void come_back(GameState &state, const assets::AssetPack &pack, int dark) {
    const assets::Area &area = pack.areas[state.area];
    // The original adds the whole pixels of camera and player: the fractions are not carried.
    const int page = (state.player.camera / kSubpixels + state.player.x / kSubpixels) / kScreenWidth;
    const auto found = std::find_if(area.restarts.begin(), area.restarts.end(),
                                    [page](const auto &restart) { return restart.page > page; });
    Inventory &inventory = state.inventory;
    inventory.energy = std::min(inventory.max_energy(), kMostRestartEnergy);
    state.death.reset();
    state.visit.reset();
    state.theme = -1;
    if (!area.restarts.empty()) {
        const assets::Restart &place = found != area.restarts.end() ? *found : area.restarts.back();
        state.player = arrive(area, place.column, place.row);
    }
    enter_area(state, pack);
    state.loading = dark;
}

// What a player who goes on after the last life keeps: the places and the sizes, not the stocks.
void start_over(Inventory &inventory) {
    inventory.lives = kStartLives;
    inventory.keys = 0;
    inventory.ammo_1 = 0;
    inventory.ammo_2 = 0;
    inventory.slingshot_shots = 0;
    inventory.has_slingshot = false;
    inventory.shoes = kPlainShoes;
    inventory.lives_had = 0; // Those who give a life give it again.
    if (inventory.weapon == 1) {
        inventory.weapon = 0;
    }
}

} // namespace

void start_death(GameState &state, bool fell_out) {
    state.sounds.take(state.objects.sounds);
    state.sounds.play(Sound::Death);
    state.death = Death{};
    if (fell_out) {
        // Out of sight below the screen, the fraction of the row kept.
        state.player.y = kHiddenRow * kSubpixels + state.player.y % kSubpixels;
        sink(*state.death, kFallFrames);
    }
}

void step_death(GameState &state, const assets::AssetPack &pack, InputFrame pressed) {
    Death &death = *state.death;
    Player &player = state.player;
    switch (death.stage) {
    case Death::Stage::Start:
        start_animation(player.animation, player.medium == Medium::Water ? AnimationId::FallInWater
                                                                         : AnimationId::Fall);
        player.speed_x = 0;
        player.speed_y = 0;
        player.blink = 0;
        state.objects.yoyo.stage = Yoyo::Stage::Removed;
        death.stage = Death::Stage::Falling;
        break;
    case Death::Stage::Falling:
        fall(state, pack);
        break;
    case Death::Stage::Lying:
        if (--death.timer == 0) {
            sink(death, 1);
        }
        break;
    case Death::Stage::Gone:
        if (--death.timer == 0) {
            death.stage = Death::Stage::Blank;
            death.timer = kBlankFrames;
        }
        break;
    case Death::Stage::Blank:
        if (--death.timer == 0) {
            if (--state.inventory.lives > 0) {
                come_back(state, pack, kDeathDarkFrames + kLoadFrames);
                return;
            }
            death.stage = Death::Stage::Over;
            state.sounds.play(Sound::Silence);
            state.sounds.play(Sound::GameOver);
        }
        return;
    case Death::Stage::Over:
        if (death.over.stage == GameOver::Stage::Continue) {
            if (--death.timer == 0) {
                come_back(state, pack, kLoadFrames);
            }
            return;
        }
        step_game_over(death.over, pack.story, state.inventory, state.clock.frame, pressed);
        if (death.over.typing.struck) {
            state.sounds.play(Sound::Typing);
            death.over.typing.struck = false;
        }
        if (death.over.stage == GameOver::Stage::Leave) {
            state.sounds.play(Sound::Silence);
        }
        if (death.over.stage == GameOver::Stage::Continue) {
            state.sounds.play(Sound::Silence);
            start_over(state.inventory);
            state.intro_played = false;
            death.timer = kGameStartFrames;
        }
        return;
    }
    advance_animation(player.animation, pack);
    // The rest of the world goes on.
    step_objects(state.objects, pack, pack.areas[state.area],
                 {player.camera, player.x, player.y, player.medium == Medium::Water}, state.clock,
                 state.inventory, state.progress);
    // So do the falling ceilings, which no longer matter to a player who is dead.
    step_falling_columns(player, state.inventory, state.objects, pack.areas[state.area], false);
    state.objects.crushing = false;
}

} // namespace gd::game
