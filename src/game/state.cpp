#include "game/state.hpp"

#include "core/screen.hpp"
#include "game/damage.hpp"
#include "game/death.hpp"
#include "game/weapons.hpp"
#include "game/world.hpp"
#include "game/yoyo.hpp"

#include <algorithm>
#include <cstdlib>
#include <array>
#include <utility>

namespace gd::game {
namespace {

// The counters after one more frame.
[[nodiscard]] Clock next_clock(const GameState &state) {
    const auto frame = static_cast<std::uint8_t>(state.clock.frame + 1);
    const int random =
        state.demo ? frame + frame / 2 : state.clock.random + frame + 1;
    return {.frame = frame, .random = static_cast<std::uint8_t>(random)};
}

constexpr int kOutOfScreenRow = 0xE0;
constexpr int kLowEnergy = 16;

// Goes in if Up is held at an open door, standing there or swimming past it. Left or Right keep
// it shut, so does Down on the ground, and A or B on the frame they go down; held longer they do
// not matter. Up used to leave a room must be released first.
[[nodiscard]] bool enter_door(GameState &state, const assets::AssetPack &pack, InputFrame input,
                              InputFrame pressed) {
    const Player &player = state.player;
    const bool swimming =
        player.state == PlayerState::Swimming || player.state == PlayerState::Sinking;
    const bool only_up = input.held(Button::Up) && !input.held(Button::Left) &&
                         !input.held(Button::Right) && !pressed.held(Button::A) &&
                         !pressed.held(Button::B) && (swimming || !input.held(Button::Down));
    if (!(swimming || player.state == PlayerState::Standing) || !only_up || state.up_used) {
        return false;
    }
    const auto room = find_door(pack, state.area, player, state.objects);
    if (!room) {
        return false;
    }
    const assets::Door *door = door_of(pack, state.area, *room);
    state.door = DoorScene{.room = *room, .x = door->x, .y = door->y};
    state.sounds.play(Sound::DoorIn);
    return true;
}

// Gathers what was asked for since the last time, keeping the order of the calls.
void gather(GameState &state) {
    state.sounds.take(state.objects.sounds);
    if (state.visit) {
        state.sounds.take(state.visit->sounds);
    }
    if (state.pause) {
        state.sounds.take(state.pause->sounds);
    }
}

void play(GameState &state, Sound sound) {
    gather(state);
    state.sounds.play(sound);
}

// A new area may have another theme, and so another tune; the first of a game is the opening.
void choose_music(GameState &state, const assets::AssetPack &pack) {
    const assets::Area &area = pack.areas[state.area];
    // The original picks the theme by the player's column, when the area is loaded.
    const int world = state.player.camera / kSubpixels + state.player.x / kSubpixels;
    const int column = world / kScreenWidth - area.first_screen;
    const int screen = std::clamp(column, 0, static_cast<int>(area.screens.size()) - 1);
    const int theme = area.screens[static_cast<std::size_t>(screen)].theme;
    const int before = state.theme;
    state.theme = theme;
    gather(state);
    if (!state.intro_played) {
        state.intro_played = true;
        state.sounds.play(Sound::Silence);
        state.sounds.play(Sound::Intro);
        state.music = static_cast<int>(Sound::Intro);
    } else if (theme != before && static_cast<std::size_t>(theme) < pack.sound.theme_music.size()) {
        const std::uint8_t tune = pack.sound.theme_music[static_cast<std::size_t>(theme)];
        state.music = tune;
        if (before < 0) { // Leaving a room, its door is heard first.
            state.sounds.play_later(Sound::Silence);
            state.sounds.play_later(tune);
        } else {
            state.sounds.play(Sound::Silence);
            state.sounds.play(tune);
        }
    }
}

// The first time the energy runs low, it is said; again only after it has been higher.
void warn(GameState &state) {
    const int energy = state.inventory.energy;
    if (energy >= kLowEnergy) {
        state.progress.warned = false;
    } else if (energy > 0 && !state.progress.warned) {
        state.progress.warned = true;
        play(state, Sound::LowEnergy);
    }
}

void step_visit(GameState &state, const assets::AssetPack &pack, InputFrame held,
                InputFrame pressed) {
    Visit &visit = *state.visit;
    step_room(visit, pack, state.inventory, held, pressed);
    const assets::RoomView *view = find_view(pack, visit.character);
    visit.asked = visit.mode == Visit::Mode::Way ? std::min(visit.asked + 1, kWayFrames) : 0;
    if ((visit.asked < kWayFrames && !visit.diving) || view == nullptr) {
        return;
    }
    // 1:8F6C: what is held, not what has just been pressed; with more than one direction, the
    // first in this order counts, and leads to its way out or to the next one there is.
    constexpr std::array<Button, assets::kDirections> kWays{Button::Right, Button::Left,
                                                            Button::Down, Button::Up};
    const auto way_of = [](const assets::Exit &exit) {
        return static_cast<std::size_t>(exit.direction);
    };
    // A way up may have to be opened first.
    const auto open = [&](const assets::Exit &exit) {
        return exit.direction != assets::Direction::Up || exit.opening == assets::Opening::Always ||
               visit.up_open;
    };
    const auto first = static_cast<std::size_t>(
        std::find_if(kWays.begin(), kWays.end(), [&](Button way) { return held.held(way); }) -
        kWays.begin());
    const bool any = std::any_of(view->exits.begin(), view->exits.end(), [&](const auto &exit) {
        return open(exit) && held.held(kWays[way_of(exit)]);
    });
    for (const assets::Exit &exit : view->exits) {
        // The diving suit takes the way through the pool.
        const bool chosen = visit.diving ? exit.opening == assets::Opening::Pool
                                         : any && open(exit) && way_of(exit) >= first;
        if (!chosen) {
            continue;
        }
        if (exit.inner) {
            look_at(visit, pack, state.inventory, exit.target);
            visit.wait -= kViewChangeFrames; // Its words begin later than those of a room entered.
            visit.changing = kViewFrames;
        } else if (const auto arrival = leave_room(pack, exit)) {
            const std::uint8_t room = visit.room;
            state.area = arrival->area;
            state.player = arrival->player;
            play(state, Sound::Silence);
            state.theme = -1;
            state.visit.reset();
            state.up_used = true;
            // Through a door, if there is one there, of this room or of another; other ways
            // out arrive at once.
            const int column = state.player.camera / kSubpixels + state.player.x / kSubpixels;
            if (const assets::Door *door = door_near(pack, state.area, column)) {
                state.door = DoorScene{.out = true,
                                       .room = room,
                                       .x = door->x,
                                       .y = door->y,
                                       .loaded = next_clock(state)};
            } else {
                enter_area(state, pack);
                state.loading = kLoadFrames;
            }
        }
        return;
    }
}

} // namespace

Viewer viewer_of(const GameState &state, const assets::AssetPack &pack) {
    const Player &player = state.player;
    return {player.camera, player.x, player.y, player.medium == Medium::Water,
            view_of(pack.areas[state.area], player.camera / kSubpixels, state.view_width)};
}

void set_view_width(GameState &state, const assets::AssetPack &pack, int width) {
    if (state.view_width == width) {
        return;
    }
    state.view_width = width;
    const Viewer viewer = viewer_of(state, pack);
    refit_platforms(state.objects, pack.areas[state.area], viewer.camera, viewer.view);
}

void enter_area(GameState &state, const assets::AssetPack &pack) {
    const assets::Area &area = pack.areas[state.area];
    Player &player = state.player;
    const Objects before = state.objects;
    state.objects = load_objects(area, player.camera, state.clock, {},
                                 viewer_of(state, pack).view);
    state.objects.shots = before.shots;
    state.objects.arms = before.arms;
    state.objects.sounds = before.sounds;
    state.area_entered = true;
    for (auto *slots : {&state.objects.shots, &state.objects.arms}) {
        for (Arm &arm : *slots) {
            arm.type = 0;
            arm.removed = false;
        }
    }
    // Standing still, the player cannot leave the area.
    static_cast<void>(step_player(player, pack, area, state.objects, {}, {}));
    step_objects(state.objects, pack, area, viewer_of(state, pack), state.clock, state.inventory,
                 state.progress);
}

bool restricts_sounds(const GameState &state) {
    return state.death && state.death->stage != Death::Stage::Over;
}

namespace {

void step_door(GameState &state, const assets::AssetPack &pack) {
    DoorScene &scene = *state.door;
    ++scene.frame;
    const DoorView view = door_view(scene);
    if (scene.out && view.sound) {
        play(state, Sound::DoorOut);
    }
    if (!view.done) {
        return;
    }
    const DoorScene over = scene;
    state.door.reset();
    if (over.out) {
        // The original loads the area as soon as the room is left: its counters then decide
        // the waits of the enemies' slots.
        const Clock now = state.clock;
        state.clock = over.loaded;
        enter_area(state, pack);
        state.clock = now;
    } else {
        state.visit = Visit{over.room};
        look_at(*state.visit, pack, state.inventory, pack.interiors.rooms[over.room].character);
    }
}

// Everything of a frame but the sounds.
void advance(GameState &state, const assets::AssetPack &pack, InputFrame input) {
    const InputFrame pressed = input.without(state.previous);
    state.previous = input;
    if (state.pause) {
        if (!step_pause(*state.pause, state.inventory, pressed)) {
            gather(state);
            state.pause.reset();
        }
        return;
    }
    // Select stops everything, out in the world or in a room.
    if (!state.death && !state.ending && pressed.held(Button::Select)) {
        state.frozen = !state.frozen;
        if (state.frozen) {
            play(state, Sound::Pause);
        }
        return;
    }
    if (state.frozen) {
        return;
    }
    // Start pauses the game while the player is out in the world.
    if (!state.death && !state.visit && !state.ending && !state.door &&
        pressed.held(Button::Start)) {
        state.pause = open_pause(state.inventory);
        return;
    }
    state.clock = next_clock(state);
    if (state.ending) {
        step_ending(*state.ending, pack, state.clock.frame, pressed);
        if (state.ending->typing.struck) {
            play(state, Sound::Typing);
            state.ending->typing.struck = false;
        }
        return;
    }
    if (state.death) {
        step_death(state, pack, pressed);
        return;
    }
    // Fallen below the screen on the frame before; a dive goes past its edges.
    if (!state.visit && !state.door && state.player.state < PlayerState::Diving &&
        state.player.y / kSubpixels >= kOutOfScreenRow) {
        start_death(state, true);
        step_objects(state.objects, pack, pack.areas[state.area], viewer_of(state, pack),
                     state.clock, state.inventory, state.progress);
        step_falling_columns(state.player, state.inventory, state.objects, pack.areas[state.area], false);
        state.objects.crushing = false;
        return;
    }
    if (state.door) {
        step_door(state, pack);
        return;
    }
    if (state.visit) {
        if (state.visit->finale && state.visit->finale->stage == Finale::Stage::Over) {
            gather(state);
            state.visit.reset();
            state.ending = begin_ending();
            return;
        }
        step_visit(state, pack, input, pressed);
        return;
    }
    Player &player = state.player;
    if (enter_door(state, pack, input, pressed)) {
        return;
    }
    const bool airborne =
        player.state == PlayerState::Jumping || player.state == PlayerState::Falling;
    const AreaExit exit =
        step_player(player, pack, pack.areas[state.area], state.objects, input, pressed,
                    &state.inventory);
    // Landing with Up held goes in on the same frame.
    if (airborne && player.state == PlayerState::Standing &&
        enter_door(state, pack, input, pressed)) {
        return;
    }
    // The original updates the objects even on the frame the player leaves them behind.
    const View view = viewer_of(state, pack).view;
    step_yoyo(player, state.objects, pack, view);
    step_arms(player, state.objects, state.inventory, pack, pack.areas[state.area],
              state.objects.camera - player.camera / kSubpixels, state.clock.frame, view);
    open_doors(state.objects, pack, state.area, player.camera / kSubpixels, state.clock.frame);
    step_objects(state.objects, pack, pack.areas[state.area], viewer_of(state, pack),
                 state.clock, state.inventory, state.progress);
    if (const auto next = cross_area(pack, state.area, exit, player)) {
        state.area = *next;
        state.objects =
            load_objects(pack.areas[state.area], player.camera, state.clock, state.objects,
                         viewer_of(state, pack).view);
        state.area_entered = true;
        state.loading = kLoadFrames;
    } else {
        resolve_contacts(player, state.inventory, state.objects, pack, state.clock,
                         viewer_of(state, pack).view);
        step_falling_columns(player, state.inventory, state.objects, pack.areas[state.area], true);
        warn(state);
        if (state.inventory.energy == 0) {
            start_death(state, false);
            return;
        }
    }
}

} // namespace

void step(GameState &state, const assets::AssetPack &pack, InputFrame input) {
    state.sounds.requests.clear();
    // Letting go of Up counts at any time, also while a door or a load goes by.
    state.up_used = state.up_used && input.held(Button::Up);
    if (state.loading > 0) {
        if (state.loading > kLateFrames) {
            state.clock = next_clock(state);
        }
        --state.loading;
        state.previous = input;
    } else {
        advance(state, pack, input);
    }
    if (state.area_entered && state.loading == 0 && !state.visit && !state.death) {
        state.area_entered = false;
        if (!state.demo) { // The original's demo is played without a tune.
            choose_music(state, pack);
        }
    }
    gather(state);
}

} // namespace gd::game
