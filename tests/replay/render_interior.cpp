// Draws first-person rooms for comparison with the original (tools/analysis/compare_interiors.py).
// Writes, for every room, its view without and with the arrows of GO, as master palette indices.
// The second has the player on the other foot, as the original has when the screenshot is taken.
// A third, _take, is the room after the TAKE command.
#include "assets/asset_pack.hpp"
#include "render/interior_image.hpp"

#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

int main(int argc, char *argv[]) {
    if (argc != 3) {
        std::fprintf(stderr, "usage: gd_render_interior ASSET_PACK OUTPUT_DIR\n");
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
    for (std::size_t room = 0; room < pack.interiors.rooms.size(); ++room) {
        gd::game::Visit visit;
        visit.room = static_cast<std::uint8_t>(room);
        gd::game::look_at(visit, pack, {}, pack.interiors.rooms[room].character);
        gd::game::Inventory inventory;
        while (visit.typing(pack)) {
            gd::game::step_room(visit, pack, inventory, {});
        }
        for (const bool choosing : {false, true}) {
            if (choosing) {
                gd::InputFrame a;
                a.press(gd::Button::A);
                gd::game::step_room(visit, pack, inventory, a);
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
        gd::game::look_at(visit, pack, {}, visit.character);
        const auto press = [&](gd::Button button) {
            gd::InputFrame input;
            input.press(button);
            do {
                gd::game::step_room(visit, pack, inventory, input);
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
