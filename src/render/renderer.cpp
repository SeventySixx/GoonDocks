#include "render/renderer.hpp"

#include "core/screen.hpp"
#include "core/colors.hpp"

#include <vector>

namespace gd {

namespace {

// The window of a scale: around the original's screen, or 16:9 in widescreen.
Viewport window_size(int scale, PixelAspect aspect, bool wide) {
    const int height = kScreenHeight * scale;
    const int width =
        wide ? widescreen_width(height * 16 / 9, height, aspect) : kScreenWidth;
    // A wide bounding box makes the height the limit, so the window fits the screen exactly.
    return compute_viewport(width * 2 * scale, height, aspect, width);
}

} // namespace

Renderer::Renderer(int window_scale, PixelAspect aspect, bool wide)
    : aspect_(aspect), wide_(wide) {
    const Viewport size = window_size(window_scale, aspect, wide);
    window_.reset(SDL_CreateWindow("GoonDocks", size.width, size.height, SDL_WINDOW_RESIZABLE));
    if (!window_) {
        return;
    }
    // SDL's GPU renderer is the one that takes screen filters. A driver asked for by name (as the
    // tests do) or a machine without it gets the usual choice.
    if (SDL_GetHint(SDL_HINT_RENDER_DRIVER) == nullptr) {
        renderer_.reset(SDL_CreateRenderer(window_.get(), SDL_GPU_RENDERER));
    }
    if (!renderer_) {
        renderer_.reset(SDL_CreateRenderer(window_.get(), nullptr));
    }
    if (!renderer_) {
        return;
    }
    vsync_ = SDL_SetRenderVSync(renderer_.get(), 1);
    filters_ = std::make_unique<retrofx::Filters>(renderer_.get());
    resize(kScreenWidth);
}

void Renderer::resize(int width) {
    if (width == width_) {
        return;
    }
    canvas_.reset(SDL_CreateTexture(renderer_.get(), SDL_PIXELFORMAT_RGBA8888,
                                    SDL_TEXTUREACCESS_TARGET, width, kScreenHeight));
    width_ = canvas_ ? width : 0;
    if (canvas_) {
        SDL_SetTextureScaleMode(canvas_.get(), SDL_SCALEMODE_NEAREST);
    }
}

void Renderer::draw_image(const IndexedImage &image) {
    const int width = width_of(image);
    float made = 0;
    if (image_) {
        SDL_GetTextureSize(image_.get(), &made, nullptr);
    }
    if (static_cast<int>(made) != width) {
        image_.reset(SDL_CreateTexture(renderer_.get(), SDL_PIXELFORMAT_XRGB8888,
                                       SDL_TEXTUREACCESS_STREAMING, width, kScreenHeight));
    }
    std::vector<std::uint32_t> pixels(image.size());
    for (std::size_t i = 0; i < image.size(); ++i) {
        pixels[i] = colors_[image[i] % colors_.size()];
    }
    SDL_UpdateTexture(image_.get(), nullptr, pixels.data(),
                      width * static_cast<int>(sizeof(std::uint32_t)));
    if (width < width_) {
        const std::uint32_t black = colors_[0x0F]; // Not all palettes have it black.
        SDL_SetRenderDrawColor(renderer_.get(), static_cast<Uint8>(black >> 16),
                               static_cast<Uint8>(black >> 8), static_cast<Uint8>(black),
                               SDL_ALPHA_OPAQUE);
        SDL_RenderClear(renderer_.get());
    }
    const SDL_FRect area{static_cast<float>((width_ - width) / 2), 0,
                         static_cast<float>(width), static_cast<float>(kScreenHeight)};
    SDL_RenderTexture(renderer_.get(), image_.get(), nullptr, &area);
}

SdlPtr<SDL_Texture> Renderer::picture(const IndexedImage &image) const {
    std::vector<std::uint32_t> pixels(image.size());
    for (std::size_t i = 0; i < image.size(); ++i) {
        pixels[i] = colors_[image[i] % colors_.size()];
    }
    SdlPtr<SDL_Texture> texture{SDL_CreateTexture(renderer_.get(), SDL_PIXELFORMAT_XRGB8888,
                                                  SDL_TEXTUREACCESS_STATIC, kScreenWidth,
                                                  kScreenHeight)};
    if (texture) {
        SDL_SetTextureScaleMode(texture.get(), SDL_SCALEMODE_LINEAR);
        SDL_UpdateTexture(texture.get(), nullptr, pixels.data(),
                          kScreenWidth * static_cast<int>(sizeof(std::uint32_t)));
    }
    return texture;
}

void Renderer::begin_frame(Color clear) {
    int output_width = 0;
    int output_height = 0;
    SDL_SetRenderTarget(renderer_.get(), nullptr);
    SDL_GetCurrentRenderOutputSize(renderer_.get(), &output_width, &output_height);
    resize(wide_ ? widescreen_width(output_width, output_height, aspect_) : kScreenWidth);
    SDL_SetRenderTarget(renderer_.get(), canvas_.get());
    SDL_SetRenderDrawColor(renderer_.get(), clear.r, clear.g, clear.b, SDL_ALPHA_OPAQUE);
    SDL_RenderClear(renderer_.get());
}

void Renderer::fill_rect(int x, int y, int width, int height, Color color) {
    // In the coordinates of the original's screen, in the middle of the frame.
    const SDL_FRect rect{static_cast<float>(x + (width_ - kScreenWidth) / 2),
                         static_cast<float>(y), static_cast<float>(width),
                         static_cast<float>(height)};
    SDL_SetRenderDrawColor(renderer_.get(), color.r, color.g, color.b, SDL_ALPHA_OPAQUE);
    SDL_RenderFillRect(renderer_.get(), &rect);
}

bool Renderer::save_screenshot(const std::string &path) {
    const SdlPtr<SDL_Surface> surface{SDL_RenderReadPixels(renderer_.get(), nullptr)};
    return surface && SDL_SaveBMP(surface.get(), path.c_str());
}

void Renderer::set_window(int scale, PixelAspect aspect, bool fullscreen, bool wide) {
    aspect_ = aspect;
    wide_ = wide;
    SDL_SetWindowFullscreen(window_.get(), fullscreen);
    if (!fullscreen) {
        const Viewport size = window_size(scale, aspect, wide);
        SDL_SetWindowSize(window_.get(), size.width, size.height);
    }
}

SDL_FPoint Renderer::overlay_point(float x, float y, int width, int height) const {
    SDL_FPoint point{x, y};
    SDL_SetRenderTarget(renderer_.get(), nullptr);
    SDL_SetRenderLogicalPresentation(renderer_.get(), width, height,
                                     SDL_LOGICAL_PRESENTATION_LETTERBOX);
    SDL_RenderCoordinatesFromWindow(renderer_.get(), x, y, &point.x, &point.y);
    SDL_SetRenderLogicalPresentation(renderer_.get(), 0, 0, SDL_LOGICAL_PRESENTATION_DISABLED);
    return point;
}

void Renderer::compose(int overlay_width, int overlay_height,
                       const std::function<void(SDL_Renderer *)> &overlay, bool dim) {
    SDL_SetRenderTarget(renderer_.get(), nullptr);
    SDL_SetRenderDrawColor(renderer_.get(), 0, 0, 0, SDL_ALPHA_OPAQUE);
    SDL_RenderClear(renderer_.get());

    int width = 0;
    int height = 0;
    SDL_GetCurrentRenderOutputSize(renderer_.get(), &width, &height);
    const Viewport view = compute_viewport(width, height, aspect_, width_);
    const SDL_FRect target{static_cast<float>(view.x), static_cast<float>(view.y),
                           static_cast<float>(view.width), static_cast<float>(view.height)};
    SDL_Texture *picture = canvas_.get();
    if (filters_) {
        picture = filters_->apply(picture, view.width, view.height, chain_);
        if (rewinding_) {
            const float parameters[]{*rewinding_, 1.0F, static_cast<float>(kScreenHeight)};
            picture =
                filters_->apply_effect("vhs", picture, view.width, view.height, parameters);
        }
    }
    SDL_RenderTexture(renderer_.get(), picture, nullptr, &target);
    if (overlay) {
        SDL_SetRenderDrawBlendMode(renderer_.get(), SDL_BLENDMODE_BLEND);
        SDL_SetRenderDrawColor(renderer_.get(), 8, 6, 14, dim ? 190 : 0); // The game, dimmed.
        SDL_RenderFillRect(renderer_.get(), nullptr);
        SDL_SetRenderLogicalPresentation(renderer_.get(), overlay_width, overlay_height,
                                         SDL_LOGICAL_PRESENTATION_LETTERBOX);
        overlay(renderer_.get());
        SDL_SetRenderLogicalPresentation(renderer_.get(), 0, 0, SDL_LOGICAL_PRESENTATION_DISABLED);
    }
}

void Renderer::present() {
    SDL_RenderPresent(renderer_.get());
}

} // namespace gd
