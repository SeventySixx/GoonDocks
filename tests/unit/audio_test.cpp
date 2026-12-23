// Synthetic sound data only: no ROM content may appear in the tests.
#include "audio/apu.hpp"
#include "audio/sound_driver.hpp"

#include <doctest/doctest.h>

#include <algorithm>
#include <vector>

using namespace gd;
using namespace gd::audio;

namespace {

constexpr std::uint16_t kBase = 0x8000;

// Sound 1 is an effect on the first pulse channel: a volume and two periods; then it ends.
assets::SoundData data() {
    assets::SoundData sound;
    sound.base = kBase;
    sound.bytes = {0,    0,    0,          // Sound 0: nothing.
                   0x10, 0x06, 0x80,       // Sound 1.
                   0x22, 0x3F, 0xF1, 0x23, // Two frames each, held volume 15.
                   0x41, 0x45, 0xFF};      // Volume 4, the same high period.
    return sound;
}

std::vector<RegisterWrite> ticks(SoundDriver &driver, int frames) {
    std::vector<RegisterWrite> writes;
    for (int i = 0; i < frames; ++i) {
        driver.tick(writes);
    }
    return writes;
}

} // namespace

TEST_CASE("an effect is read from its data and ends") {
    const assets::SoundData sound = data();
    SoundDriver driver(sound);
    std::vector<RegisterWrite> writes;
    driver.play(1, writes);
    CHECK(writes == std::vector<RegisterWrite>{{0, 0x30}, {1, 0x30}});
    CHECK(ticks(driver, 1) == std::vector<RegisterWrite>{{0, 0x3F}, {0, 0x3F}, {3, 0x09}, {2, 0x23}});
    CHECK(ticks(driver, 1).empty());
    // The high register, unchanged, is not written again: it would restart the wave.
    CHECK(ticks(driver, 1) == std::vector<RegisterWrite>{{0, 0x34}, {2, 0x45}});
    CHECK(ticks(driver, 2) == std::vector<RegisterWrite>{{0, 0x30}});
    CHECK(ticks(driver, 4).empty());
}

TEST_CASE("what waits for the effects starts when they end, unless silence is asked for") {
    const assets::SoundData sound = data();
    SoundDriver driver(sound);
    std::vector<RegisterWrite> writes;
    driver.play(1, writes);
    driver.play_after_effects(1);
    static_cast<void>(ticks(driver, 5)); // The effect ends here,
    CHECK_FALSE(ticks(driver, 1).empty()); // and starts again.

    driver.play_after_effects(1);
    driver.play(kSilence, writes);
    static_cast<void>(ticks(driver, 8));
    CHECK(ticks(driver, 4).empty());
}

TEST_CASE("the chip is quiet until a channel is set going") {
    Apu apu(48000);
    std::vector<float> samples(800);
    apu.render(samples);
    CHECK(std::all_of(samples.begin(), samples.end(), [](float s) { return s == 0.0F; }));
    apu.write(0x00, 0xBF);
    apu.write(0x02, 0xFD);
    apu.write(0x03, 0x00);
    apu.render(samples);
    CHECK(std::any_of(samples.begin(), samples.end(), [](float s) { return s > 0.01F; }));
    CHECK(std::any_of(samples.begin(), samples.end(), [](float s) { return s < -0.01F; }));
}
