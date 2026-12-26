#include "retrofx/filters.hpp"

#include "shaders.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>

namespace retrofx {
namespace {

struct Code {
    const char *id;
    std::span<const unsigned char> dxil;
    std::span<const unsigned char> spirv;
};

#define RETROFX_CODE(id, file) {id, code::file##_dxil, code::file##_spirv}
const Code kCode[]{RETROFX_CODE("scale2x", scale2x),        RETROFX_CODE("composite", composite),
                   RETROFX_CODE("sharp", sharp_bilinear),   RETROFX_CODE("scanlines", scanlines),
                   RETROFX_CODE("lcd", lcd),                RETROFX_CODE("crt", crt_lottes),
                   RETROFX_CODE("mask", crt_mask),          RETROFX_CODE("aberration", aberration),
                   RETROFX_CODE("curved", curved_screen)};
// Those a game starts by itself.
const Code kEvents[]{RETROFX_CODE("vhs", vhs_rewind)};
#undef RETROFX_CODE

// The one filter that is no shader: it keeps a picture of its own and blends into it.
constexpr const char *kTrail = "persistence";

// The layout of the shaders' constants.
struct Uniforms {
    float source[2];
    float native[2];
    float output[2];
    float unused[2];
    float parameters[kMaxParameters];
};

struct Shader {
    SDL_GPUShader *shader = nullptr;
    SDL_GPURenderState *state = nullptr;
};

struct Target {
    SDL_Texture *texture = nullptr;
    int width = 0;
    int height = 0;
};

} // namespace

struct Filters::State {
    SDL_Renderer *renderer = nullptr;
    SDL_GPUDevice *device = nullptr;
    std::vector<Shader> shaders; // By effect; empty state where one could not be made.
    std::vector<Target> targets; // By pass.
    std::vector<Shader> events;  // As kEvents.
    Target event_target;
    Target trail;           // What still glows.
    Uint64 trail_at = 0;    // When it was last drawn.

    Shader load(const Code &code) const {
        Shader result;
        SDL_GPUShaderCreateInfo info{};
        const SDL_GPUShaderFormat formats = SDL_GetGPUShaderFormats(device);
        if ((formats & SDL_GPU_SHADERFORMAT_SPIRV) != 0) {
            info.format = SDL_GPU_SHADERFORMAT_SPIRV;
            info.code = code.spirv.data();
            info.code_size = code.spirv.size();
        } else if ((formats & SDL_GPU_SHADERFORMAT_DXIL) != 0) {
            info.format = SDL_GPU_SHADERFORMAT_DXIL;
            info.code = code.dxil.data();
            info.code_size = code.dxil.size();
        } else {
            return result;
        }
        info.entrypoint = "main";
        info.stage = SDL_GPU_SHADERSTAGE_FRAGMENT;
        info.num_samplers = 1;
        info.num_uniform_buffers = 1;
        result.shader = SDL_CreateGPUShader(device, &info);
        if (result.shader != nullptr) {
            SDL_GPURenderStateCreateInfo state{};
            state.fragment_shader = result.shader;
            result.state = SDL_CreateGPURenderState(renderer, &state);
        }
        return result;
    }

    SDL_Texture *target(std::size_t pass, int width, int height) {
        if (targets.size() <= pass) {
            targets.resize(pass + 1);
        }
        return sized(targets[pass], width, height);
    }

    SDL_Texture *sized(Target &target, int width, int height) const {
        if (target.width != width || target.height != height) {
            SDL_DestroyTexture(target.texture);
            target = {SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32,
                                        SDL_TEXTUREACCESS_TARGET, width, height),
                      width, height};
        }
        return target.texture;
    }

    // What was there fades by half every `half_life` milliseconds, whatever the display's rate,
    // and the new picture is laid over it, the brighter of the two winning. Null if the renderer
    // cannot blend so.
    SDL_Texture *persist(SDL_Texture *picture, int width, int height, float half_life) {
        const bool fresh = trail.width != width || trail.height != height;
        if (sized(trail, width, height) == nullptr) {
            return nullptr;
        }
        const SDL_BlendMode take_away = SDL_ComposeCustomBlendMode(
            SDL_BLENDFACTOR_ONE, SDL_BLENDFACTOR_ONE, SDL_BLENDOPERATION_REV_SUBTRACT,
            SDL_BLENDFACTOR_ZERO, SDL_BLENDFACTOR_ONE, SDL_BLENDOPERATION_ADD);
        const SDL_BlendMode brighter = SDL_ComposeCustomBlendMode(
            SDL_BLENDFACTOR_ONE, SDL_BLENDFACTOR_ONE, SDL_BLENDOPERATION_MAXIMUM,
            SDL_BLENDFACTOR_ONE, SDL_BLENDFACTOR_ONE, SDL_BLENDOPERATION_MAXIMUM);
        const Uint64 now = SDL_GetTicksNS();
        const float passed = static_cast<float>(now - trail_at) / 1.0e6F;
        trail_at = now;
        const float left = fresh ? 0.0F : std::exp2(-passed / std::max(half_life, 1.0F));

        SDL_SetRenderTarget(renderer, trail.texture);
        SDL_BlendMode draw_before = SDL_BLENDMODE_NONE;
        SDL_GetRenderDrawBlendMode(renderer, &draw_before);
        SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_MOD);
        SDL_SetRenderDrawColorFloat(renderer, left, left, left, 1.0F);
        SDL_RenderFillRect(renderer, nullptr);
        // One step more, or rounding would leave the faintest ghosts for ever.
        bool able = SDL_SetRenderDrawBlendMode(renderer, take_away);
        SDL_SetRenderDrawColor(renderer, 1, 1, 1, SDL_ALPHA_OPAQUE);
        SDL_RenderFillRect(renderer, nullptr);
        SDL_SetRenderDrawBlendMode(renderer, draw_before);

        SDL_BlendMode before = SDL_BLENDMODE_NONE;
        SDL_GetTextureBlendMode(picture, &before);
        able = SDL_SetTextureBlendMode(picture, brighter) && able;
        SDL_SetTextureScaleMode(picture, SDL_SCALEMODE_NEAREST);
        SDL_RenderTexture(renderer, picture, nullptr, nullptr);
        SDL_SetTextureBlendMode(picture, before);
        return able ? trail.texture : nullptr;
    }
};

Filters::Filters(SDL_Renderer *renderer) : state_(std::make_unique<State>()) {
    state_->renderer = renderer;
    state_->device = SDL_GetGPURendererDevice(renderer);
    if (state_->device == nullptr) {
        return;
    }
    for (const Effect &effect : effects()) {
        Shader shader;
        for (const Code &code : kCode) {
            if (std::strcmp(code.id, effect.id) == 0) {
                shader = state_->load(code);
            }
        }
        if (shader.state == nullptr && std::strcmp(effect.id, kTrail) != 0) {
            SDL_LogWarn(SDL_LOG_CATEGORY_RENDER, "retrofx: no %s filter: %s", effect.id,
                        SDL_GetError());
        }
        state_->shaders.push_back(shader);
    }
    for (const Code &code : kEvents) {
        state_->events.push_back(state_->load(code));
        if (state_->events.back().state == nullptr) {
            SDL_LogWarn(SDL_LOG_CATEGORY_RENDER, "retrofx: no %s effect: %s", code.id,
                        SDL_GetError());
        }
    }
}

Filters::~Filters() {
    for (const Target &target : state_->targets) {
        SDL_DestroyTexture(target.texture);
    }
    SDL_DestroyTexture(state_->event_target.texture);
    SDL_DestroyTexture(state_->trail.texture);
    for (const auto *shaders : {&state_->shaders, &state_->events}) {
        for (const Shader &shader : *shaders) {
            SDL_DestroyGPURenderState(shader.state);
            if (shader.shader != nullptr) {
                SDL_ReleaseGPUShader(state_->device, shader.shader);
            }
        }
    }
}

bool Filters::available() const {
    return std::any_of(state_->shaders.begin(), state_->shaders.end(),
                       [](const Shader &shader) { return shader.state != nullptr; });
}

SDL_Texture *Filters::apply(SDL_Texture *source, int shown_width, int shown_height,
                            const Chain &chain) {
    if (!available() || !chain.active() || shown_width <= 0 || shown_height <= 0) {
        return source;
    }
    float native_width = 0;
    float native_height = 0;
    SDL_GetTextureSize(source, &native_width, &native_height);
    SDL_Renderer *renderer = state_->renderer;
    SDL_Texture *const previous = SDL_GetRenderTarget(renderer);
    SDL_ScaleMode source_mode = SDL_SCALEMODE_NEAREST;
    SDL_GetTextureScaleMode(source, &source_mode);

    SDL_Texture *picture = source;
    int width = static_cast<int>(native_width);
    int height = static_cast<int>(native_height);
    bool shown_size = false; // Once a pass works at the size shown, the later ones do too.
    std::size_t pass = 0;
    for (const Item &item : chain.items()) {
        const Effect &effect = effects()[static_cast<std::size_t>(item.effect)];
        const Shader &shader = state_->shaders[static_cast<std::size_t>(item.effect)];
        const bool trail = std::strcmp(effect.id, kTrail) == 0;
        if (!item.enabled || (!trail && shader.state == nullptr)) {
            continue;
        }
        shown_size = shown_size || effect.scale == 0;
        const int next_width = shown_size ? shown_width
                                          : std::max(width, static_cast<int>(native_width) *
                                                                effect.scale);
        const int next_height = shown_size ? shown_height
                                           : std::max(height, static_cast<int>(native_height) *
                                                                  effect.scale);
        if (trail) {
            if (SDL_Texture *glow =
                    state_->persist(picture, next_width, next_height, item.values[0])) {
                picture = glow;
                width = next_width;
                height = next_height;
            }
            continue;
        }
        SDL_Texture *target = state_->target(pass++, next_width, next_height);
        if (target == nullptr) {
            break;
        }
        Uniforms uniforms{{static_cast<float>(width), static_cast<float>(height)},
                          {native_width, native_height},
                          {static_cast<float>(next_width), static_cast<float>(next_height)},
                          {},
                          {}};
        std::copy(item.values.begin(), item.values.end(), uniforms.parameters);
        SDL_SetRenderTarget(renderer, target);
        SDL_SetTextureScaleMode(picture,
                                effect.linear ? SDL_SCALEMODE_LINEAR : SDL_SCALEMODE_NEAREST);
        SDL_SetGPURenderStateFragmentUniforms(shader.state, 0, &uniforms, sizeof uniforms);
        SDL_SetGPURenderState(renderer, shader.state);
        SDL_RenderTexture(renderer, picture, nullptr, nullptr);
        SDL_SetGPURenderState(renderer, nullptr);
        picture = target;
        width = next_width;
        height = next_height;
    }
    SDL_SetTextureScaleMode(source, source_mode);
    if (picture != source) {
        // What did not reach the size shown is enlarged in whole pixels.
        SDL_SetTextureScaleMode(picture, SDL_SCALEMODE_NEAREST);
    }
    SDL_SetRenderTarget(renderer, previous);
    return picture;
}

SDL_Texture *Filters::apply_effect(std::string_view id, SDL_Texture *source, int shown_width,
                                   int shown_height, std::span<const float> parameters) {
    if (shown_width <= 0 || shown_height <= 0) {
        return source;
    }
    for (std::size_t i = 0; i < state_->events.size(); ++i) {
        const Shader &shader = state_->events[i];
        if (id != kEvents[i].id || shader.state == nullptr) {
            continue;
        }
        SDL_Texture *target = state_->sized(state_->event_target, shown_width, shown_height);
        if (target == nullptr) {
            break;
        }
        float width = 0;
        float height = 0;
        SDL_GetTextureSize(source, &width, &height);
        Uniforms uniforms{{width, height},
                          {width, height},
                          {static_cast<float>(shown_width), static_cast<float>(shown_height)},
                          {},
                          {}};
        std::copy_n(parameters.begin(),
                    std::min(parameters.size(), static_cast<std::size_t>(kMaxParameters)),
                    uniforms.parameters);
        SDL_Renderer *renderer = state_->renderer;
        SDL_Texture *const previous = SDL_GetRenderTarget(renderer);
        SDL_ScaleMode mode = SDL_SCALEMODE_NEAREST;
        SDL_GetTextureScaleMode(source, &mode);
        SDL_SetRenderTarget(renderer, target);
        SDL_SetTextureScaleMode(source, SDL_SCALEMODE_NEAREST);
        SDL_SetGPURenderStateFragmentUniforms(shader.state, 0, &uniforms, sizeof uniforms);
        SDL_SetGPURenderState(renderer, shader.state);
        SDL_RenderTexture(renderer, source, nullptr, nullptr);
        SDL_SetGPURenderState(renderer, nullptr);
        SDL_SetTextureScaleMode(source, mode);
        SDL_SetRenderTarget(renderer, previous);
        return target;
    }
    return source;
}

} // namespace retrofx
