// Draws first-person rooms for comparison with the original (tools/analysis/compare_interiors.py).
// Writes, for every room, its view without and with the arrows of GO, as master palette indices.
// The second has the player on the other foot, as the original has when the screenshot is taken.
#include "assets/asset_pack.hpp"
#include "game/world.hpp"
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
        const auto *view = gd::game::find_view(pack, pack.interiors.rooms[room].character);
        for (const bool choosing : {false, true}) {
            const gd::IndexedImage image = gd::draw_interior(pack, room, *view, choosing, choosing);
            const std::string name = std::string(argv[2]) + "/room" + std::to_string(room) +
                                     (choosing ? "_go.bin" : ".bin");
            std::ofstream out(name, std::ios::binary);
            out.write(reinterpret_cast<const char *>(image.data()),
                      static_cast<std::streamsize>(image.size()));
        }
    }
}
