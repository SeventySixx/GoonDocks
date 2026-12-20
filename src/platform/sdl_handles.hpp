#pragma once

#include <SDL3/SDL.h>

#include <memory>

namespace gd {

// RAII owners for SDL objects.
struct SdlDeleter {
    void operator()(SDL_Window *window) const { SDL_DestroyWindow(window); }
    void operator()(SDL_Renderer *renderer) const { SDL_DestroyRenderer(renderer); }
    void operator()(SDL_Texture *texture) const { SDL_DestroyTexture(texture); }
    void operator()(SDL_Surface *surface) const { SDL_DestroySurface(surface); }
    void operator()(SDL_Gamepad *gamepad) const { SDL_CloseGamepad(gamepad); }
};

template <typename T> using SdlPtr = std::unique_ptr<T, SdlDeleter>;

// Initializes SDL for the lifetime of the object. Declare it before any SdlPtr.
class SdlSession {
public:
    explicit SdlSession(SDL_InitFlags flags) : ok_(SDL_Init(flags)) {}
    ~SdlSession() { SDL_Quit(); }
    SdlSession(const SdlSession &) = delete;
    SdlSession &operator=(const SdlSession &) = delete;

    [[nodiscard]] bool ok() const { return ok_; }

private:
    bool ok_;
};

} // namespace gd
