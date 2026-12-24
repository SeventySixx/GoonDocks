#pragma once

#include "retrofx/chain.hpp"

#include <SDL3/SDL.h>

#include <memory>

namespace retrofx {

// Runs a chain of filters over a game's picture. It needs SDL's "gpu" renderer; with any other,
// or without a usable graphics card, apply() gives the picture back as it was.
class Filters {
public:
    // The renderer must outlive the object.
    explicit Filters(SDL_Renderer *renderer);
    ~Filters();
    Filters(const Filters &) = delete;
    Filters &operator=(const Filters &) = delete;

    [[nodiscard]] bool available() const;
    // Applies what is on in the chain to a picture of the game's screen, to be shown at the given
    // size in window pixels. The result is the source or a texture of this object, good until the
    // next call; draw it over the whole of that area. The render target is left as it was.
    [[nodiscard]] SDL_Texture *apply(SDL_Texture *source, int shown_width, int shown_height,
                                     const Chain &chain);

private:
    struct State;
    std::unique_ptr<State> state_;
};

} // namespace retrofx
