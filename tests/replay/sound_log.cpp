// Asks our sound driver for what is read on standard input, one request per line in frame order:
//   FRAME play|pause|restrict VALUE
// and writes what it sends to the sound chip as "FRAME REG VALUE".
// Used by tools/analysis/compare_sounds.py.
//
//   gd_sound ASSET_PACK FRAMES
#include "assets/asset_pack.hpp"
#include "audio/sound_driver.hpp"

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>

int main(int argc, char *argv[]) {
    if (argc != 3) {
        std::fprintf(stderr, "usage: gd_sound ASSET_PACK FRAMES\n");
        return 2;
    }
    std::ifstream file(argv[1], std::ios::binary);
    const std::vector<std::uint8_t> data(std::istreambuf_iterator<char>(file), {});
    const gd::assets::LoadResult loaded = gd::assets::deserialize(data);
    if (!loaded.pack) {
        std::fprintf(stderr, "%s: %s\n", argv[1], loaded.error.c_str());
        return 2;
    }
    gd::audio::SoundDriver driver(loaded.pack->sound);
    const int frames = std::atoi(argv[2]);
    int at = 0;
    std::string what;
    int value = 0;
    bool pending = static_cast<bool>(std::cin >> at >> what >> value);
    for (int frame = 0; frame < frames; ++frame) {
        std::vector<gd::audio::RegisterWrite> writes;
        for (; pending && at == frame; pending = static_cast<bool>(std::cin >> at >> what >> value)) {
            if (what == "play") {
                driver.play(static_cast<std::uint8_t>(value), writes);
            } else if (what == "pause") {
                driver.set_paused(value != 0);
            } else {
                driver.set_restricted(value != 0);
            }
        }
        driver.tick(writes);
        for (const gd::audio::RegisterWrite &write : writes) {
            std::printf("%d %d %d\n", frame, write.reg, write.value);
        }
    }
    return 0;
}
