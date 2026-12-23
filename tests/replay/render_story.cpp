// Draws the told screens a number of frames after they began: the question after the last life and
// the ending from the start of their typing, the finale from the use of the key.
//   gd_render_story ASSET_PACK question|ending|finale FRAMES OUTPUT.ppm
// Used by tools/analysis/compare_story.py.
#include "assets/asset_pack.hpp"
#include "game/ending.hpp"
#include "game/rooms.hpp"
#include "game/typewriter.hpp"
#include "render/ending_image.hpp"
#include "render/interior_image.hpp"
#include "render/nes_palette.hpp"
#include "render/picture_image.hpp"

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <string_view>

int main(int argc, char *argv[]) {
    if (argc != 5) {
        std::fprintf(stderr, "usage: gd_render_story ASSET_PACK question|ending FRAMES OUTPUT\n");
        return 2;
    }
    std::ifstream file(argv[1], std::ios::binary);
    const std::vector<std::uint8_t> data(std::istreambuf_iterator<char>(file), {});
    const gd::assets::LoadResult loaded = gd::assets::deserialize(data);
    if (!loaded.pack) {
        std::fprintf(stderr, "%s: %s\n", argv[1], loaded.error.c_str());
        return 2;
    }
    const gd::assets::AssetPack &pack = *loaded.pack;
    const std::string_view scene = argv[2];
    const int frames = std::atoi(argv[3]);
    gd::IndexedImage image;
    if (scene == "question") {
        gd::game::Typewriter typing{.page = gd::assets::kQuestionPage};
        for (int i = 0; i < frames; ++i) {
            gd::game::step_typing(typing, pack.story, pack.story.fratelli_talk, {});
        }
        image = gd::draw_written(pack, gd::assets::kGameOverPicture, typing.cells);
    } else if (scene == "ending") {
        gd::game::Ending ending = gd::game::begin_ending();
        for (int i = 0; i < frames; ++i) {
            gd::game::step_ending(ending, pack, static_cast<std::uint8_t>(i), {});
        }
        image = gd::draw_ending(pack, ending);
    } else {
        constexpr std::uint8_t kAnnieRoom = 30;
        gd::game::Inventory inventory;
        inventory.rescued = 0x3F;
        inventory.keys = 2;
        gd::game::Visit visit{kAnnieRoom};
        gd::game::look_at(visit, pack, inventory, pack.interiors.rooms[kAnnieRoom].character);
        visit.command = static_cast<int>(gd::game::Command::Tools);
        visit.finale = gd::game::Finale{};
        for (int i = 0; i < frames; ++i) {
            gd::game::step_room(visit, pack, inventory, {}, {});
        }
        image = gd::draw_interior(pack, visit, inventory, false);
    }
    std::ofstream out(argv[4], std::ios::binary);
    out << "P6\n" << gd::kScreenWidth << ' ' << gd::kScreenHeight << "\n255\n";
    for (const std::uint8_t color : image) {
        const std::uint32_t rgb = gd::kNesPalette[color % gd::kNesPalette.size()];
        out.put(static_cast<char>(rgb >> 16));
        out.put(static_cast<char>(rgb >> 8));
        out.put(static_cast<char>(rgb));
    }
    return out ? 0 : 1;
}
