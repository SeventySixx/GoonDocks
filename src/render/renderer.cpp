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
    renderer_.reset(SDL_CreateRenderer(window_.get(), nullptr));
    if (!renderer_) {
        return;
    }
    vsync_ = SDL_SetRenderVSync(renderer_.get(), 1);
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

void Renderer::present() {
    SDL_SetRenderTarget(renderer_.get(), nullptr);
    SDL_SetRenderDrawColor(renderer_.get(), 0, 0, 0, SDL_ALPHA_OPAQUE);
    SDL_RenderClear(renderer_.get());

    int width = 0;
    int height = 0;
    SDL_GetCurrentRenderOutputSize(renderer_.get(), &width, &height);
    const Viewport view = compute_viewport(width, height, aspect_);
    const SDL_FRect target{static_cast<float>(view.x), static_cast<float>(view.y),
                           static_cast<float>(view.width), static_cast<float>(view.height)};
    SDL_RenderTexture(renderer_.get(), canvas_.get(), nullptr, &target);
    SDL_RenderPresent(renderer_.get());
}

} // namespace gd
