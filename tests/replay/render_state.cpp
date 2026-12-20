// Draws the game screen for player states read from standard input, one per line:
//   LAYER AREA CAMERA X Y SPRITE FACING_LEFT OUTPUT.ppm    (positions in 8.8, as in the traces)
// Used by tools/analysis/compare_player.py.
//
//   gd_render_state ASSET_PACK
#include "assets/asset_pack.hpp"
#include "render/nes_palette.hpp"
#include "render/play_image.hpp"

#include <algorithm>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>

int main(int argc, char *argv[]) {
    if (argc != 2) {
        std::fprintf(stderr, "usage: gd_render_state ASSET_PACK\n");
        return 2;
    }
    std::ifstream file(argv[1], std::ios::binary);
    const std::vector<std::uint8_t> data(std::istreambuf_iterator<char>(file), {});
    const gd::assets::LoadResult loaded = gd::assets::deserialize(data);
    if (!loaded.pack) {
        std::fprintf(stderr, "%s: %s\n", argv[1], loaded.error.c_str());
        return 2;
    }
    int layer = 0;
    int index = 0;
    int sprite = 0;
    int facing_left = 0;
    gd::game::Player player;
    std::string path;
    while (std::cin >> layer >> index >> player.camera >> player.x >> player.y >> sprite >>
           facing_left >> path) {
        player.animation.sprite = static_cast<std::uint8_t>(sprite);
        player.facing_left = facing_left != 0;
        const auto area =
            std::find_if(loaded.pack->areas.begin(), loaded.pack->areas.end(),
                         [=](const auto &a) { return a.layer == layer && a.index == index; });
        if (area == loaded.pack->areas.end()) {
            return 1;
        }
        const gd::IndexedImage image = gd::draw_play(*loaded.pack, *area, player, {});
        std::ofstream out(path, std::ios::binary);
        out << "P6\n" << gd::kScreenWidth << ' ' << gd::kScreenHeight << "\n255\n";
        for (const std::uint8_t color : image) {
            const std::uint32_t rgb = gd::kNesPalette[color % gd::kNesPalette.size()];
            out.put(static_cast<char>(rgb >> 16));
            out.put(static_cast<char>(rgb >> 8));
            out.put(static_cast<char>(rgb));
        }
    }
    return 0;
}
