// Plays a demo from the asset pack and compares it, frame by frame, with a trace of the original
// playing it (player_trace.lua with demo_trace.lua before it; one run holds all three demos). Rows
// are matched by the original's frame counter, which stands when the original is late.
//
//   gd_demo ASSET_PACK DEMO TRACE_CSV [--all]
#include "assets/asset_pack.hpp"
#include "game/demo.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <map>
#include <sstream>
#include <string>
#include <vector>

int main(int argc, char *argv[]) {
    if (argc < 4) {
        std::fprintf(stderr, "usage: gd_demo ASSET_PACK DEMO TRACE_CSV [--all]\n");
        return 2;
    }
    std::ifstream pack_file(argv[1], std::ios::binary);
    const std::vector<std::uint8_t> data(std::istreambuf_iterator<char>(pack_file), {});
    const gd::assets::LoadResult loaded = gd::assets::deserialize(data);
    if (!loaded.pack) {
        std::fprintf(stderr, "%s: %s\n", argv[1], loaded.error.c_str());
        return 2;
    }
    std::ifstream trace(argv[3]);
    std::string line;
    std::getline(trace, line);
    const auto demo = static_cast<std::size_t>(std::atoi(argv[2]));
    if (demo >= loaded.pack->demos.size()) {
        std::fprintf(stderr, "no such demo\n");
        return 2;
    }
    const auto &setup = loaded.pack->demos[demo].setup;
    std::vector<std::string> names;
    std::stringstream header(line);
    for (std::string name; std::getline(header, name, ',');) {
        names.push_back(name);
    }
    using Row = std::map<std::string, long>;
    std::vector<Row> rows; // One for each value of the frame counter, unwrapped, from the start.
    bool started = false;
    long previous = 0;
    long tick = 0;
    while (std::getline(trace, line)) {
        std::stringstream values(line);
        Row row;
        for (const std::string &name : names) {
            std::string value;
            std::getline(values, value, ',');
            row[name] = std::atol(value.c_str());
        }
        // The counter starts again from 0 as the demo is set up.
        if (!started) {
            if (row["clock"] != 0 || row["layer"] != setup[0] || row["area"] != setup[1]) {
                continue;
            }
            started = true;
        }
        tick += (row["clock"] - previous) & 0xFF;
        previous = row["clock"];
        rows.resize(static_cast<std::size_t>(tick) + 1);
        rows.back() = row; // A late frame leaves two rows: the second is whole.
    }

    gd::game::GameState state;
    gd::game::DemoRun run;
    if (!gd::game::start_demo(state, run, *loaded.pack, demo)) {
        std::fprintf(stderr, "no such demo\n");
        return 2;
    }
    const bool all = argc > 4 && std::strcmp(argv[4], "--all") == 0;
    long compared = 0;
    long wrong = 0;
    // The first frame of the demo is the counter's first.
    for (long at = 0; !run.over;) {
        // On the frames the original is late at, its counter stands.
        at += state.loading > 0 && state.loading <= gd::game::kLateFrames ? 0 : 1;
        gd::game::step_demo(state, run, *loaded.pack);
        if (run.over || static_cast<std::size_t>(at) >= rows.size()) {
            break;
        }
        Row &row = rows[static_cast<std::size_t>(at)];
        if (row.empty() || row["mode"] != 3 || state.door || state.visit || state.death ||
            run.loading > 0) {
            continue;
        }
        ++compared;
        const auto &area = loaded.pack->areas[state.area];
        const gd::game::Player &player = state.player;
        if (area.layer != row["layer"] || area.index != row["area"] ||
            player.camera != row["camera"] || player.x != row["x"] || player.y != row["y"] ||
            state.inventory.energy != row["health"]) {
            if (wrong++ == 0 || all) {
                std::printf("differs at counter %ld (frame %ld)\n"
                            "  ours:     %d:%d camera %d x %d y %d energy %d\n"
                            "  original: %ld:%ld camera %ld x %ld y %ld energy %ld\n",
                            at, row["frame"], area.layer, area.index, player.camera, player.x,
                            player.y, state.inventory.energy, row["layer"], row["area"],
                            row["camera"], row["x"], row["y"], row["health"]);
            }
        }
    }
    std::printf("demo %zu: %d frames played, %ld compared, %ld differ (trace: %zu)\n", demo,
                run.frames, compared, wrong, rows.size());
    return wrong == 0 && compared > 0 ? 0 : 1;
}
