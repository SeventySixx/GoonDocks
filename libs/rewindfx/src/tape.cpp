#include "rewindfx/tape.hpp"

#include <algorithm>
#include <cmath>

namespace rewindfx {

void Tape::record(std::span<const float> frame) {
    if (frame.empty() || capacity_ == 0) {
        return;
    }
    if (frames_.size() == capacity_) {
        frames_.pop_front();
    }
    frames_.emplace_back(frame.begin(), frame.end());
    length_ = frame.size();
}

float Tape::noise() {
    random_ ^= random_ << 13;
    random_ ^= random_ >> 17;
    random_ ^= random_ << 5;
    return static_cast<float>(random_ & 0xFFFFU) / 32768.0F - 1.0F;
}

std::span<const float> Tape::rewind() {
    reversed_.clear();
    for (int i = 0; i < speed_ && !frames_.empty(); ++i) {
        reversed_.insert(reversed_.end(), frames_.back().rbegin(), frames_.back().rend());
        frames_.pop_back();
    }
    out_.assign(length_, 0.0F);
    // The frames taken, squeezed into one, the place read wavering around its course.
    if (!reversed_.empty()) {
        const double step = static_cast<double>(reversed_.size()) / static_cast<double>(length_);
        const auto last = static_cast<double>(reversed_.size() - 1);
        for (std::size_t i = 0; i < length_; ++i) {
            const double course = static_cast<double>(i) * step;
            const double waver = std::sin(phase_ + course * 0.004) *
                                 static_cast<double>(sound_.wobble) * step * 40.0;
            const auto at = static_cast<std::size_t>(std::clamp(course + waver, 0.0, last));
            out_[i] = reversed_[at] * sound_.level;
        }
    }
    for (float &sample : out_) {
        sample += noise() * sound_.hiss;
    }
    phase_ += 0.7;
    return out_;
}

void Tape::clear() {
    frames_.clear();
    length_ = 0;
}

} // namespace rewindfx
