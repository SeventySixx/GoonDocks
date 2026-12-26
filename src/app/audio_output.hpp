#pragma once

#include "app/rewind.hpp"
#include "assets/asset_pack.hpp"
#include "audio/apu.hpp"
#include "audio/sound_driver.hpp"
#include "game/sounds.hpp"
#include "rewindfx/tape.hpp"

#include <SDL3/SDL.h>

#include <memory>
#include <optional>
#include <span>
#include <vector>

namespace gd {

// Turns what the game asks for into sound: the driver, the chip and the device, a frame at a time.
class AudioOutput {
public:
    // Without a device it stays silent. The data must outlive the object.
    explicit AudioOutput(const assets::SoundData &data);

    [[nodiscard]] bool ok() const { return stream_ != nullptr; }
    void step(const game::Sounds &sounds, bool paused, bool restricted);
    // One frame of going back: what was heard, wound backwards, in place of step().
    void rewind();
    // The driver and the chip as at first, to go on from another moment of the game; what has
    // been heard is still there to rewind.
    void restart();
    void set_volume(int percent); // 0 to 100.

private:
    struct StreamDeleter {
        void operator()(SDL_AudioStream *stream) const { SDL_DestroyAudioStream(stream); }
    };

    void queue(std::span<const float> samples);

    const assets::SoundData &data_;
    std::optional<audio::SoundDriver> driver_; // Always there.
    rewindfx::Tape tape_{Rewind::kFrames, Rewind::kSpeed};
    audio::Apu apu_;
    std::unique_ptr<SDL_AudioStream, StreamDeleter> stream_;
    std::vector<audio::RegisterWrite> writes_;
    std::vector<float> samples_;
    double owed_ = 0.0; // Samples due for the frames so far.
};

} // namespace gd
