#pragma once

#include "assets/asset_pack.hpp"
#include "audio/apu.hpp"
#include "audio/sound_driver.hpp"
#include "game/sounds.hpp"

#include <SDL3/SDL.h>

#include <memory>
#include <vector>

namespace gd {

// Turns what the game asks for into sound: the driver, the chip and the device, a frame at a time.
class AudioOutput {
public:
    // Without a device it stays silent. The data must outlive the object.
    explicit AudioOutput(const assets::SoundData &data);

    [[nodiscard]] bool ok() const { return stream_ != nullptr; }
    void step(const game::Sounds &sounds, bool paused, bool restricted);
    void set_volume(int percent); // 0 to 100.

private:
    struct StreamDeleter {
        void operator()(SDL_AudioStream *stream) const { SDL_DestroyAudioStream(stream); }
    };

    audio::SoundDriver driver_;
    audio::Apu apu_;
    std::unique_ptr<SDL_AudioStream, StreamDeleter> stream_;
    std::vector<audio::RegisterWrite> writes_;
    std::vector<float> samples_;
    double owed_ = 0.0; // Samples due for the frames so far.
};

} // namespace gd
