#pragma once

#include <cstddef>
#include <deque>
#include <optional>
#include <utility>

namespace rewindfx {

// The last states of a game, one a frame, to go back through. A state is whatever the game needs
// to go on from a frame: a value that can be copied. What is kept is the newest `capacity`.
template <typename State> class History {
public:
    History(std::size_t capacity, int speed) : capacity_(capacity), speed_(speed) {}

    void record(State state) {
        if (capacity_ == 0) {
            return;
        }
        if (states_.size() == capacity_) {
            states_.pop_front();
        }
        states_.push_back(std::move(state));
    }

    // The state `speed` frames earlier, forgetting those passed over; the oldest if there are
    // fewer, and nothing when there is none left.
    [[nodiscard]] std::optional<State> back() {
        std::optional<State> earlier;
        for (int i = 0; i < speed_ && !states_.empty(); ++i) {
            earlier = std::move(states_.back());
            states_.pop_back();
        }
        return earlier;
    }

    void clear() { states_.clear(); }
    [[nodiscard]] std::size_t size() const { return states_.size(); }

private:
    std::size_t capacity_;
    int speed_;
    std::deque<State> states_;
};

} // namespace rewindfx
