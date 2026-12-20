#include "config/command_line.hpp"
#include "core/fixed_timestep.hpp"
#include "core/screen.hpp"
#include "input/input_mapping.hpp"
#include "render/renderer.hpp"

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <string_view>
#include <vector>

namespace {

using Gamepads = std::vector<gd::SdlPtr<SDL_Gamepad>>;

// Returns false when the user asks to quit.
bool process_events(Gamepads &gamepads) {
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
        if (event.type == SDL_EVENT_QUIT) {
            return false;
        }
        if (event.type == SDL_EVENT_GAMEPAD_ADDED) {
            if (SDL_Gamepad *gamepad = SDL_OpenGamepad(event.gdevice.which)) {
                gamepads.emplace_back(gamepad);
            }
        } else if (event.type == SDL_EVENT_GAMEPAD_REMOVED) {
            std::erase_if(gamepads, [&event](const auto &gamepad) {
                return SDL_GetGamepadID(gamepad.get()) == event.gdevice.which;
            });
        }
    }
    return true;
}

gd::InputFrame read_input(const Gamepads &gamepads) {
    int key_count = 0;
    const bool *keys = SDL_GetKeyboardState(&key_count);
    gd::InputFrame frame = gd::map_keyboard({keys, static_cast<std::size_t>(key_count)});
    for (const auto &gamepad : gamepads) {
        frame |= gd::map_gamepad(gd::read_gamepad(gamepad.get()));
    }
    return frame;
}

// Milestone 0 placeholder: a border marking the logical screen and one box per button.
void draw_test_screen(gd::Renderer &renderer, gd::InputFrame input) {
    constexpr gd::Color kBorder{200, 200, 200};
    constexpr gd::Color kIdle{60, 60, 80};
    constexpr gd::Color kHeld{240, 180, 40};
    constexpr int kBox = 20;
    constexpr int kSpacing = 28;
    constexpr int kRowWidth = gd::kButtonCount * kSpacing - (kSpacing - kBox);
    constexpr int kLeft = (gd::kScreenWidth - kRowWidth) / 2;

    renderer.fill_rect(0, 0, gd::kScreenWidth, 1, kBorder);
    renderer.fill_rect(0, gd::kScreenHeight - 1, gd::kScreenWidth, 1, kBorder);
    renderer.fill_rect(0, 0, 1, gd::kScreenHeight, kBorder);
    renderer.fill_rect(gd::kScreenWidth - 1, 0, 1, gd::kScreenHeight, kBorder);

    for (int i = 0; i < gd::kButtonCount; ++i) {
        const bool held = input.held(static_cast<gd::Button>(i));
        renderer.fill_rect(kLeft + i * kSpacing, (gd::kScreenHeight - kBox) / 2, kBox, kBox,
                           held ? kHeld : kIdle);
    }
}

} // namespace

int main(int argc, char *argv[]) {
    const std::vector<std::string_view> arguments(argv + std::min(argc, 1), argv + argc);
    const gd::ParseResult parsed = gd::parse_command_line(arguments);
    if (!parsed.options) {
        std::fprintf(stderr, "%s\n", parsed.error.c_str());
        return 2;
    }
    const gd::LaunchOptions &options = *parsed.options;

    const gd::SdlSession sdl(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD);
    if (!sdl.ok()) {
        std::fprintf(stderr, "SDL initialization failed: %s\n", SDL_GetError());
        return 1;
    }
    gd::Renderer renderer(options.window_scale, options.pixel_aspect);
    if (!renderer.ok()) {
        std::fprintf(stderr, "Renderer creation failed: %s\n", SDL_GetError());
        return 1;
    }

    Gamepads gamepads;
    gd::FixedTimestep timestep;
    gd::InputFrame input;
    int simulated_steps = 0;
    Uint64 previous = SDL_GetTicksNS();

    while (process_events(gamepads)) {
        const Uint64 now = SDL_GetTicksNS();
        // With a frame limit, run one step per iteration so that runs are reproducible.
        const int steps = options.frame_limit
                              ? 1
                              : timestep.advance(std::chrono::nanoseconds(now - previous));
        previous = now;

        for (int i = 0; i < steps; ++i) {
            input = read_input(gamepads);
            ++simulated_steps;
        }

        renderer.begin_frame({16, 16, 32});
        draw_test_screen(renderer, input);

        const bool last_frame = options.frame_limit && simulated_steps >= *options.frame_limit;
        if (last_frame && !options.screenshot_path.empty() &&
            !renderer.save_screenshot(options.screenshot_path)) {
            std::fprintf(stderr, "Screenshot failed: %s\n", SDL_GetError());
            return 1;
        }
        renderer.present();
        if (last_frame) {
            break;
        }
        if (!renderer.vsync()) {
            SDL_DelayNS(SDL_NS_PER_MS);
        }
    }
    return 0;
}
