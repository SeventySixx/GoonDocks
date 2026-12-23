#include "game/state.hpp"

#include "game/damage.hpp"
#include "game/death.hpp"
#include "game/weapons.hpp"
#include "game/world.hpp"
#include "game/yoyo.hpp"

#include <algorithm>
#include <array>
#include <utility>

namespace gd::game {
namespace {

constexpr int kOutOfScreenRow = 0xE0;

void step_visit(GameState &state, const assets::AssetPack &pack, InputFrame held,
                InputFrame pressed) {
    Visit &visit = *state.visit;
    step_room(visit, pack, state.inventory, held, pressed);
    const assets::RoomView *view = find_view(pack, visit.character);
    if ((visit.mode != Visit::Mode::Way && !visit.diving) || view == nullptr) {
        return;
    }
    constexpr std::array<std::pair<Button, assets::Direction>, assets::kDirections> kWays{{
        {Button::Right, assets::Direction::Right},
        {Button::Left, assets::Direction::Left},
        {Button::Down, assets::Direction::Down},
        {Button::Up, assets::Direction::Up},
    }};
    for (const assets::Exit &exit : view->exits) {
        // A way up may have to be opened first; the diving suit takes the one through the pool.
        const bool open = exit.direction != assets::Direction::Up ||
                          exit.opening == assets::Opening::Always || visit.up_open;
        const bool chosen =
            visit.diving ? exit.opening == assets::Opening::Pool
                         : open && std::any_of(kWays.begin(), kWays.end(), [&](const auto &way) {
                               return way.second == exit.direction && pressed.held(way.first);
                           });
        if (!chosen) {
            continue;
        }
        if (exit.inner) {
            look_at(visit, pack, state.inventory, exit.target);
        } else if (const auto arrival = leave_room(pack, exit)) {
            state.area = arrival->area;
            state.player = arrival->player;
            state.visit.reset();
            state.up_used = true;
            enter_area(state, pack);
        }
        return;
    }
}

} // namespace

void enter_area(GameState &state, const assets::AssetPack &pack) {
    const assets::Area &area = pack.areas[state.area];
    Player &player = state.player;
    const Objects before = state.objects;
    state.objects = load_objects(area, player.camera, state.clock);
    state.objects.shots = before.shots;
    state.objects.arms = before.arms;
    for (auto *slots : {&state.objects.shots, &state.objects.arms}) {
        for (Arm &arm : *slots) {
            arm.type = 0;
            arm.removed = false;
        }
    }
    // Standing still, the player cannot leave the area.
    static_cast<void>(step_player(player, pack, area, state.objects, {}, {}));
    step_objects(state.objects, pack, area,
                 {player.camera, player.x, player.y, player.medium == Medium::Water}, state.clock,
                 state.inventory, state.progress);
}

void step(GameState &state, const assets::AssetPack &pack, InputFrame input) {
    const InputFrame pressed = input.without(state.previous);
    state.previous = input;
    if (state.pause) {
        if (!step_pause(*state.pause, state.inventory, pressed)) {
            state.pause.reset();
        }
        return;
    }
    // Start pauses the game while the player is out in the world.
    if (!state.death && !state.visit && !state.ending && pressed.held(Button::Start)) {
        state.pause = open_pause(state.inventory);
        return;
    }
    ++state.clock.frame;
    state.clock.random = static_cast<std::uint8_t>(state.clock.random + state.clock.frame + 1);
    if (state.ending) {
        step_ending(*state.ending, pack, state.clock.frame, pressed);
        return;
    }
    if (state.death) {
        step_death(state, pack, pressed);
        return;
    }
    if (state.visit) {
        if (state.visit->finale && state.visit->finale->stage == Finale::Stage::Over) {
            state.visit.reset();
            state.ending = begin_ending();
            return;
        }
        step_visit(state, pack, input, pressed);
        return;
    }
    Player &player = state.player;
    // Up held, and nothing else, opens a door: standing there, or swimming past it. Up used to
    // leave a room must be released first.
    state.up_used = state.up_used && input.held(Button::Up);
    const bool swimming =
        player.state == PlayerState::Swimming || player.state == PlayerState::Sinking;
    const bool in_reach = swimming || player.state == PlayerState::Standing;
    const bool only_up = input.held(Button::Up) && !input.held(Button::Left) &&
                         !input.held(Button::Right) && !input.held(Button::A) &&
                         !input.held(Button::B);
    if (in_reach && only_up && !state.up_used) {
        if (const auto room = find_door(pack, state.area, player, state.objects)) {
            state.visit = Visit{static_cast<std::uint8_t>(*room)};
            look_at(*state.visit, pack, state.inventory, pack.interiors.rooms[*room].character);
            return;
        }
    }
    const AreaExit exit =
        step_player(player, pack, pack.areas[state.area], state.objects, input, pressed,
                    &state.inventory);
    // The original updates the objects even on the frame the player leaves them behind.
    step_yoyo(player, state.objects, pack);
    step_arms(player, state.objects, state.inventory, pack, pack.areas[state.area],
              state.objects.camera - player.camera / kSubpixels, state.clock.frame);
    open_doors(state.objects, pack, state.area, player.camera / kSubpixels, state.clock.frame);
    step_objects(state.objects, pack, pack.areas[state.area],
                 {player.camera, player.x, player.y, player.medium == Medium::Water}, state.clock,
                 state.inventory, state.progress);
    if (const auto next = cross_area(pack, state.area, exit, player)) {
        state.area = *next;
        state.objects =
            load_objects(pack.areas[state.area], player.camera, state.clock, state.objects);
    } else {
        resolve_contacts(player, state.inventory, state.objects, pack, state.clock);
        step_falling_columns(player, state.inventory, state.objects, pack.areas[state.area]);
        if (state.inventory.energy == 0) {
            start_death(state, false);
            return;
        }
    }
    // A dive goes past the edges of the screen.
    const bool diving = player.state >= PlayerState::Diving;
    if (!diving && player.y / kSubpixels >= kOutOfScreenRow) {
        start_death(state, true);
    }
}

} // namespace gd::game
