#include "render/renderer.hpp"

#include "core/screen.hpp"
#include "render/nes_palette.hpp"

#include <vector>

namespace gd {

Renderer::Renderer(int window_scale, PixelAspect aspect) : aspect_(aspect) {
    // A wide bounding box makes the height the limit, so the window fits the screen exactly.
    const Viewport size =
        compute_viewport(kScreenWidth * 2 * window_scale, kScreenHeight * window_scale, aspect);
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
    canvas_.reset(SDL_CreateTexture(renderer_.get(), SDL_PIXELFORMAT_RGBA8888,
                                    SDL_TEXTUREACCESS_TARGET, kScreenWidth, kScreenHeight));
    if (canvas_) {
        SDL_SetTextureScaleMode(canvas_.get(), SDL_SCALEMODE_NEAREST);
    }
}

void Renderer::draw_image(const IndexedImage &image) {
    if (!image_) {
        image_.reset(SDL_CreateTexture(renderer_.get(), SDL_PIXELFORMAT_XRGB8888,
                                       SDL_TEXTUREACCESS_STREAMING, kScreenWidth, kScreenHeight));
    }
    std::vector<std::uint32_t> pixels(image.size());
    for (std::size_t i = 0; i < image.size(); ++i) {
        pixels[i] = kNesPalette[image[i] % kNesPalette.size()];
    }
    SDL_UpdateTexture(image_.get(), nullptr, pixels.data(),
                      kScreenWidth * static_cast<int>(sizeof(std::uint32_t)));
    SDL_RenderTexture(renderer_.get(), image_.get(), nullptr, nullptr);
}

SdlPtr<SDL_Texture> Renderer::picture(const IndexedImage &image) const {
    std::vector<std::uint32_t> pixels(image.size());
    for (std::size_t i = 0; i < image.size(); ++i) {
        pixels[i] = kNesPalette[image[i] % kNesPalette.size()];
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
    SDL_SetRenderTarget(renderer_.get(), canvas_.get());
    SDL_SetRenderDrawColor(renderer_.get(), clear.r, clear.g, clear.b, SDL_ALPHA_OPAQUE);
    SDL_RenderClear(renderer_.get());
}

void Renderer::fill_rect(int x, int y, int width, int height, Color color) {
    const SDL_FRect rect{static_cast<float>(x), static_cast<float>(y), static_cast<float>(width),
                         static_cast<float>(height)};
    SDL_SetRenderDrawColor(renderer_.get(), color.r, color.g, color.b, SDL_ALPHA_OPAQUE);
    SDL_RenderFillRect(renderer_.get(), &rect);
}

bool Renderer::save_screenshot(const std::string &path) {
    const SdlPtr<SDL_Surface> surface{SDL_RenderReadPixels(renderer_.get(), nullptr)};
    return surface && SDL_SaveBMP(surface.get(), path.c_str());
}

void Renderer::set_window(int scale, PixelAspect aspect, bool fullscreen) {
    aspect_ = aspect;
    SDL_SetWindowFullscreen(window_.get(), fullscreen);
    if (!fullscreen) {
        const Viewport size =
            compute_viewport(kScreenWidth * 2 * scale, kScreenHeight * scale, aspect);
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
    const Viewport view = compute_viewport(width, height, aspect_);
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
