#pragma once

#include <cstddef>
#include <cstdint>
#include <deque>
#include <span>
#include <vector>

namespace rewindfx {

// The sound of a tape wound back: what was heard, kept frame by frame, then played backwards and
// faster, wavering, over hiss. Mono float samples at any rate.
class Tape {
public:
    struct Sound {
        float hiss = 0.035F;   // Loudness of the noise laid over, 0 to 1.
        float level = 0.8F;    // Of what was recorded, when played back.
        float wobble = 0.06F;  // How much the speed wavers, as a part of it.
    };

    // Keeps the newest `capacity` frames, and winds back `speed` of them at a time.
    Tape(std::size_t capacity, int speed) : capacity_(capacity), speed_(speed) {}
    Tape(std::size_t capacity, int speed, const Sound &sound)
        : capacity_(capacity), speed_(speed), sound_(sound) {}

    // The samples of one frame of the game, as they were sent to be heard.
    void record(std::span<const float> frame);
    // The samples to hear on one frame of rewinding, as many as a recorded frame has. With
    // nothing left, only the hiss; empty if nothing was ever recorded.
    [[nodiscard]] std::span<const float> rewind();
    void clear();
    [[nodiscard]] std::size_t size() const { return frames_.size(); }

private:
    [[nodiscard]] float noise();

    std::size_t capacity_;
    int speed_;
    Sound sound_{};
    std::deque<std::vector<float>> frames_;
    std::vector<float> reversed_;
    std::vector<float> out_;
    std::size_t length_ = 0; // Of the last frame recorded.
    double phase_ = 0.0;     // Of the wavering.
    std::uint32_t random_ = 0x2545F491U;
};

} // namespace rewindfx
