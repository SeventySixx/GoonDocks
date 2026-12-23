#include "game/demo.hpp"

#include "game/world.hpp"

#include <algorithm>
#include <array>
#include <utility>

namespace gd::game {
namespace {

// The bytes of a set-up, in the order of the original's table.
enum Setup : std::size_t {
    kLayer,
    kArea,
    kColumn,
    kRow,
    kItems,
    kLevels,
    kEnergy,
    kMostBombs,
    kBombs,
    kMostFire,
    kFire,
    kMostKeys,
    kKeys,
    kWeapon,
    kSubWeapon,
    kShots,
};

constexpr int kColumnWidth = 16;
constexpr int kSlingshotItem = 0x02;
constexpr int kBoomerangItem = 0x04;
// Frames of the first load, and of each later one; it gives up after 60 times 64.
constexpr int kStartLoading = 19;
constexpr int kAreaLoading = 19;
constexpr int kLongest = 60 * 64;
constexpr std::array<std::pair<std::uint8_t, Button>, kButtonCount> kBits{{
    {0x80, Button::A},
    {0x40, Button::B},
    {0x20, Button::Select},
    {0x10, Button::Start},
    {0x08, Button::Up},
    {0x04, Button::Down},
    {0x02, Button::Left},
    {0x01, Button::Right},
}};

[[nodiscard]] InputFrame input_of(std::uint8_t buttons) {
    InputFrame input;
    for (const auto &[bit, button] : kBits) {
        if ((buttons & bit) != 0) {
            input.press(button);
        }
    }
    return input;
}

} // namespace

bool start_demo(GameState &state, DemoRun &run, const assets::AssetPack &pack, std::size_t demo) {
    if (demo >= pack.demos.size()) {
        return false;
    }
    const auto &setup = pack.demos[demo].setup;
    const auto area = std::find_if(pack.areas.begin(), pack.areas.end(), [&](const auto &a) {
        return a.layer == setup[kLayer] && a.index == setup[kArea];
    });
    if (area == pack.areas.end()) {
        return false;
    }
    state = {};
    run = {.demo = demo, .loading = kStartLoading};
    state.demo = true;
    state.intro_played = true;
    Inventory &inventory = state.inventory;
    inventory.lives = 1;
    inventory.has_slingshot = (setup[kItems] & kSlingshotItem) != 0;
    inventory.has_boomerang = (setup[kItems] & kBoomerangItem) != 0;
    inventory.energy_levels = setup[kLevels];
    inventory.energy = setup[kEnergy];
    inventory.max_ammo_1 = setup[kMostBombs];
    inventory.ammo_1 = setup[kBombs];
    inventory.max_ammo_2 = setup[kMostFire];
    inventory.ammo_2 = setup[kFire];
    inventory.max_keys = setup[kMostKeys];
    inventory.keys = setup[kKeys];
    inventory.weapon = setup[kWeapon];
    inventory.sub_weapon = setup[kSubWeapon];
    inventory.slingshot_shots = setup[kShots];
    state.area = static_cast<std::size_t>(area - pack.areas.begin());
    state.player = arrive(*area, setup[kColumn] * kColumnWidth, setup[kRow]);
    state.clock.frame = kStartLoading;
    // Not enter_area: the original's objects run first with the first frame of play.
    state.objects = load_objects(*area, state.player.camera, state.clock);
    state.area_entered = true;
    return true;
}

void step_demo(GameState &state, DemoRun &run, const assets::AssetPack &pack) {
    if (run.over) {
        return;
    }
    const auto &presses = pack.demos[run.demo].presses;
    InputFrame input;
    if (run.left > 0) {
        --run.left;
        input = input_of(run.buttons);
    } else if (run.next < presses.size()) {
        run.buttons = presses[run.next].buttons;
        run.left = presses[run.next].frames;
        ++run.next;
        input = input_of(run.buttons);
        state.previous = {}; // Every button of a new press counts as just pressed.
    } else {
        run.over = true;
        return;
    }
    run.over = ++run.frames >= kLongest;
    if (run.loading > 0) {
        --run.loading;
        state.previous = input;
        state.sounds.requests.clear();
        return;
    }
    const std::size_t area = state.area;
    step(state, pack, input);
    if (state.area != area && !state.door) {
        run.loading = kAreaLoading;
        state.clock.frame = static_cast<std::uint8_t>(state.clock.frame + kAreaLoading);
    }
    // Losing the only life ends it.
    run.over = run.over || (state.death && state.death->stage == Death::Stage::Over);
}

} // namespace gd::game
