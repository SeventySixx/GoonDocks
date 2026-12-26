#include "app/audio_output.hpp"

#include "core/fixed_timestep.hpp"

#include <chrono>

namespace gd {
namespace {

constexpr int kSampleRate = 48000;
constexpr float kGain = 1.5F;
// More than this waiting to be heard and a frame is dropped, so that sound cannot fall behind.
constexpr int kMostQueuedBytes = kSampleRate / 10 * static_cast<int>(sizeof(float));

} // namespace

AudioOutput::AudioOutput(const assets::SoundData &data) : data_(data), apu_(kSampleRate) {
    driver_.emplace(data_);
    const SDL_AudioSpec spec{SDL_AUDIO_F32, 1, kSampleRate};
    stream_.reset(
        SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, nullptr, nullptr));
    if (stream_) {
        SDL_SetAudioStreamGain(stream_.get(), kGain);
        SDL_ResumeAudioStreamDevice(stream_.get());
    }
}

void AudioOutput::set_volume(int percent) {
    if (stream_) {
        SDL_SetAudioStreamGain(stream_.get(), kGain * static_cast<float>(percent) / 100.0F);
    }
}

void AudioOutput::step(const game::Sounds &sounds, bool paused, bool restricted) {
    writes_.clear();
    driver_->set_restricted(restricted);
    driver_->set_paused(paused);
    for (const game::Request &request : sounds.requests) {
        if (request.later) {
            driver_->play_after_effects(request.id);
        } else {
            driver_->play(request.id, writes_);
        }
    }
    driver_->tick(writes_);
    for (const audio::RegisterWrite &write : writes_) {
        apu_.write(write.reg, write.value);
    }
    owed_ += kSampleRate * std::chrono::duration<double>(kSimulationStep).count();
    samples_.resize(static_cast<std::size_t>(owed_));
    owed_ -= static_cast<double>(samples_.size());
    apu_.render(samples_);
    if (!paused) { // A pause is passed over, as by the game's rewind.
        tape_.record(samples_);
    }
    queue(samples_);
}

void AudioOutput::rewind() {
    queue(tape_.rewind());
}

void AudioOutput::restart() {
    driver_.emplace(data_);
    apu_ = audio::Apu(kSampleRate);
}

void AudioOutput::queue(std::span<const float> samples) {
    if (stream_ && !samples.empty() &&
        SDL_GetAudioStreamQueued(stream_.get()) < kMostQueuedBytes) {
        SDL_PutAudioStreamData(stream_.get(), samples.data(),
                               static_cast<int>(samples.size() * sizeof(float)));
    }
}

} // namespace gd
