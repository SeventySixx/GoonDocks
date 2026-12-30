#pragma once

#include "core/colors.hpp"
#include "core/viewport.hpp"
#include "platform/sdl_handles.hpp"
#include "render/room_image.hpp"
#include "retrofx/filters.hpp"

#include <functional>
#include <memory>
#include <optional>
#include <string>

namespace gd {

struct Color {
    Uint8 r = 0, g = 0, b = 0;
};

// Draws into a logical-resolution texture, then scales it to the window.
class Renderer {
public:
    Renderer(int window_scale, PixelAspect aspect, bool wide);

    [[nodiscard]] bool ok() const { return canvas_ != nullptr; }
    [[nodiscard]] bool vsync() const { return vsync_; }

    void begin_frame(Color clear);
    void fill_rect(int x, int y, int width, int height, Color color);
    // The width of the frame being drawn: the screen's, or in widescreen what fills the window.
    [[nodiscard]] int width() const { return width_; }
    // The colours the NES ones are shown in, from the next image on.
    void set_colors(ColorSet set) { colors_ = palette_of(set); }
    // Covers the whole logical screen; an image narrower than the frame is centred on black.
    void draw_image(const IndexedImage &image);
    // A texture of a logical screen, to be drawn smaller than it is.
    [[nodiscard]] SdlPtr<SDL_Texture> picture(const IndexedImage &image) const;
    // Saves the logical frame being drawn. Call between begin_frame and present.
    [[nodiscard]] bool save_screenshot(const std::string &path);
    // Draws the frame to the window, then what goes over it on a canvas of the given size, which
    // is scaled to fit; dim darkens the frame under it. present() then shows it.
    void compose(int overlay_width = 0, int overlay_height = 0,
                 const std::function<void(SDL_Renderer *)> &overlay = {}, bool dim = true);
    void present();

    void set_window(int scale, PixelAspect aspect, bool fullscreen, bool wide);
    [[nodiscard]] SDL_Renderer *handle() const { return renderer_.get(); }

    // The screen filters compose() applies to the game's picture.
    void set_filters(const retrofx::Chain &chain) { chain_ = chain; }
    [[nodiscard]] bool filters_available() const { return filters_ && filters_->available(); }
    // While the game is taken back, compose() shows it as a tape being wound, so many seconds
    // into the winding. Nothing of this without filters_available().
    void set_rewinding(std::optional<float> seconds) { rewinding_ = seconds; }
    // A point of the window in the units of the overlay's canvas.
    [[nodiscard]] SDL_FPoint overlay_point(float x, float y, int width, int height) const;

private:
    void resize(int width); // The canvas the frames are drawn into.

    Palette64 colors_ = kNesPalette;
    PixelAspect aspect_;
    bool wide_ = false;
    int width_ = 0;
    SdlPtr<SDL_Window> window_;
    SdlPtr<SDL_Renderer> renderer_;
    SdlPtr<SDL_Texture> canvas_;
    SdlPtr<SDL_Texture> image_; // Streaming texture for draw_image.
    std::unique_ptr<retrofx::Filters> filters_; // Destroyed before the renderer it draws with.
    retrofx::Chain chain_;
    std::optional<float> rewinding_;
    bool vsync_ = false;
};

} // namespace gd
