#pragma once

#include "core/viewport.hpp"
#include "platform/sdl_handles.hpp"
#include "render/room_image.hpp"

#include <string>

namespace gd {

struct Color {
    Uint8 r = 0, g = 0, b = 0;
};

// Draws into a logical-resolution texture, then scales it to the window.
class Renderer {
public:
    Renderer(int window_scale, PixelAspect aspect);

    [[nodiscard]] bool ok() const { return canvas_ != nullptr; }
    [[nodiscard]] bool vsync() const { return vsync_; }

    void begin_frame(Color clear);
    void fill_rect(int x, int y, int width, int height, Color color);
    // Covers the whole logical screen.
    void draw_image(const IndexedImage &image);
    // Saves the logical frame being drawn. Call between begin_frame and present.
    [[nodiscard]] bool save_screenshot(const std::string &path);
    void present();

private:
    PixelAspect aspect_;
    SdlPtr<SDL_Window> window_;
    SdlPtr<SDL_Renderer> renderer_;
    SdlPtr<SDL_Texture> canvas_;
    SdlPtr<SDL_Texture> image_; // Streaming texture for draw_image.
    bool vsync_ = false;
};

} // namespace gd
