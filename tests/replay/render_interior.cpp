// Draws first-person rooms for comparison with the original (tools/analysis/compare_interiors.py).
// Writes, for every room, its view without and with the arrows of GO, as master palette indices.
// The second has the player on the other foot, as the original has when the screenshot is taken.
// A third, _take, is the room after the TAKE command.
#include "assets/asset_pack.hpp"
#include "core/screen.hpp"
#include "game/state.hpp"
#include "render/interior_image.hpp"
#include "render/pause_image.hpp"

#include <cstdio>
#include <fstream>
#include <iterator>
#include <map>
#include <sstream>
#include <string>
#include <vector>

namespace {

void write(const std::string &path, const gd::IndexedImage &image) {
    std::ofstream out(path, std::ios::binary);
    out.write(reinterpret_cast<const char *>(image.data()),
              static_cast<std::streamsize>(image.size()));
}

// A pause scenario (room -1): "set:what:value" tokens, then buttons pressed with the menu open,
// for a player who has just started a new game.
void run_pause(const gd::assets::AssetPack &pack, gd::game::GameState &state,
               std::istringstream &words, const std::string &path) {
    const auto place = [&](int layer, int index) {
        for (std::size_t i = 0; i < pack.areas.size(); ++i) {
            if (pack.areas[i].layer == layer && pack.areas[i].index == index) {
                state.area = i;
            }
        }
        state.player.camera = pack.areas[state.area].first_screen * gd::kScreenWidth *
                              gd::game::kSubpixels;
        state.player.x = 128 * gd::game::kSubpixels;
        state.player.y = 192 * gd::game::kSubpixels;
    };
    place(0, 2);
    gd::game::Inventory &inventory = state.inventory;
    std::string token;
    bool open = false;
    while (words >> token) {
        if (token.rfind("set:", 0) == 0) {
            const std::size_t colon = token.find(':', 4);
            const std::string what = token.substr(4, colon - 4);
            const int value = std::stoi(token.substr(colon + 1));
            const auto byte = static_cast<std::uint8_t>(value);
            if (what == "weapon") {
                inventory.weapon = value;
            } else if (what == "shoes") {
                inventory.shoes = value;
            } else if (what == "equipment") {
                inventory.equipment = byte;
            } else if (what == "weapons") {
                inventory.has_slingshot = (value & 2) != 0;
                inventory.has_boomerang = (value & 4) != 0;
                inventory.max_ammo_1 = (value & 8) != 0 ? 5 : 0;
                inventory.max_ammo_2 = (value & 16) != 0 ? 5 : 0;
            } else if (what == "rescued") {
                inventory.rescued = byte;
            } else if (what == "located") {
                inventory.locator = byte;
            } else if (what == "lives") {
                inventory.lives = value;
            } else if (what == "area") {
                place(value / 16, value % 16); // The layer and the area in it.
            }
            continue;
        }
        if (!open) {
            state.pause = gd::game::open_pause(inventory);
            open = true;
            if (token == "open") {
                continue;
            }
        }
        const std::map<std::string, gd::Button> buttons{
            {"up", gd::Button::Up},       {"down", gd::Button::Down}, {"left", gd::Button::Left},
            {"right", gd::Button::Right}, {"b", gd::Button::B}};
        gd::InputFrame input;
        input.press(buttons.at(token));
        (void)gd::game::step_pause(*state.pause, inventory, input);
    }
    if (state.pause) {
        const gd::IndexedImage image = gd::draw_pause(pack, *state.pause, inventory,
                                                      pack.areas[state.area], state.player);
        write(path + ".bin", image);
        write(path + "_b.bin", image);
    }
}

// Scenarios of commands (tools/analysis/compare_commands.py), one per line:
// "name room tools keys token...", a token being a button to press or "hold:button:frames".
void run_scenarios(const gd::assets::AssetPack &pack, const std::string &scenarios,
                   const std::string &directory) {
    std::ifstream file(scenarios);
    std::string line;
    while (std::getline(file, line)) {
        std::istringstream words(line);
        std::string name;
        int room = 0;
        int tools = 0;
        int keys = 0;
        words >> name >> room >> tools >> keys;
        gd::game::GameState state;
        state.inventory.tools = static_cast<std::uint8_t>(tools);
        state.inventory.keys = keys;
        state.inventory.max_keys = keys;
        if (room < 0) {
            run_pause(pack, state, words, directory + "/" + name);
            continue;
        }
        state.visit = gd::game::Visit{static_cast<std::uint8_t>(room)};
        gd::game::look_at(*state.visit, pack, state.inventory,
                          pack.interiors.rooms[static_cast<std::size_t>(room)].character);
        const auto settle = [&] {
            do {
                gd::game::step(state, pack, {});
            } while (state.visit && state.visit->typing(pack));
        };
        settle();
        const std::map<std::string, gd::Button> buttons{
            {"up", gd::Button::Up},       {"down", gd::Button::Down}, {"left", gd::Button::Left},
            {"right", gd::Button::Right}, {"a", gd::Button::A},       {"b", gd::Button::B},
            {"start", gd::Button::Start}};
        std::string token;
        while (state.visit && words >> token) {
            int frames = 1;
            if (token.rfind("hold:", 0) == 0) {
                const std::size_t colon = token.find(':', 5);
                frames = std::stoi(token.substr(colon + 1));
                token = token.substr(5, colon - 5);
            }
            gd::InputFrame input;
            input.press(buttons.at(token));
            for (int i = 0; i < frames; ++i) {
                gd::game::step(state, pack, input);
            }
            settle();
        }
        if (state.visit) {
            for (const bool other_foot : {false, true}) {
                write(directory + "/" + name + (other_foot ? "_b.bin" : ".bin"),
                      gd::draw_interior(pack, *state.visit, state.inventory, other_foot));
            }
        }
    }
}

} // namespace

int main(int argc, char *argv[]) {
    if (argc != 3 && argc != 4) {
        std::fprintf(stderr, "usage: gd_render_interior ASSET_PACK OUTPUT_DIR [SCENARIOS]\n");
        return 2;
    }
    std::ifstream file(argv[1], std::ios::binary);
    const std::vector<std::uint8_t> data{std::istreambuf_iterator<char>(file), {}};
    const auto loaded = gd::assets::deserialize(data);
    if (!loaded.pack) {
        std::fprintf(stderr, "%s: %s\n", argv[1], loaded.error.c_str());
        return 1;
    }
    const gd::assets::AssetPack &pack = *loaded.pack;
    if (argc == 4) {
        run_scenarios(pack, argv[3], argv[2]);
        return 0;
    }
    for (std::size_t room = 0; room < pack.interiors.rooms.size(); ++room) {
        gd::game::Visit visit;
        visit.room = static_cast<std::uint8_t>(room);
        gd::game::Inventory inventory;
        gd::game::look_at(visit, pack, inventory, pack.interiors.rooms[room].character);
        while (visit.typing(pack)) {
            gd::game::step_room(visit, pack, inventory, {}, {});
        }
        for (const bool choosing : {false, true}) {
            if (choosing) {
                gd::InputFrame a;
                a.press(gd::Button::A);
                gd::game::step_room(visit, pack, inventory, a, a);
            }
            // The player's feet as they are on the frames the comparison takes.
            const gd::IndexedImage image = gd::draw_interior(pack, visit, {}, !choosing);
            const std::string name = std::string(argv[2]) + "/room" + std::to_string(room) +
                                     (choosing ? "_go.bin" : ".bin");
            std::ofstream out(name, std::ios::binary);
            out.write(reinterpret_cast<const char *>(image.data()),
                      static_cast<std::streamsize>(image.size()));
        }
        // TAKE, the third command, and what it says.
        gd::game::look_at(visit, pack, inventory, visit.character);
        const auto press = [&](gd::Button button) {
            gd::InputFrame input;
            input.press(button);
            do {
                gd::game::step_room(visit, pack, inventory, input, input);
                input = {};
            } while (visit.typing(pack));
        };
        press(gd::Button::Start); // Lets the greeting, if any, be typed out.
        press(gd::Button::Down);
        press(gd::Button::Down);
        press(gd::Button::A);
        const gd::IndexedImage image = gd::draw_interior(pack, visit, inventory, false);
        std::ofstream out(std::string(argv[2]) + "/room" + std::to_string(room) + "_take.bin",
                          std::ios::binary);
        out.write(reinterpret_cast<const char *>(image.data()),
                  static_cast<std::streamsize>(image.size()));
        inventory = {};
    }
}
