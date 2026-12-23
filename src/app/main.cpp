#include "app/asset_loader.hpp"
#include "app/audio_output.hpp"
#include "app/program.hpp"
#include "app/room_viewer.hpp"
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
#include <optional>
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

template <typename Mode> bool select_room(Mode &mode, const gd::LaunchOptions &options) {
    if (mode.select(options.layer, options.area, options.screen)) {
        return true;
    }
    std::fprintf(stderr, "no such room: area %d:%d screen %d\n", options.layer, options.area,
                 options.screen);
    return false;
}

// Shown when no assets have been imported: a border marking the logical screen and one box per
// button.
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

    // A frame-limited run must be reproducible, so it never reads the input devices.
    const bool live_input = !options.frame_limit;
    const gd::SdlSession sdl(SDL_INIT_VIDEO | (live_input ? SDL_INIT_GAMEPAD : 0));
    if (!sdl.ok()) {
        std::fprintf(stderr, "SDL initialization failed: %s\n", SDL_GetError());
        return 1;
    }
    // A missing sound device leaves the game silent, not unable to start.
    const bool audio_ready = live_input && SDL_InitSubSystem(SDL_INIT_AUDIO);
    gd::Renderer renderer(options.window_scale, options.pixel_aspect);
    if (!renderer.ok()) {
        std::fprintf(stderr, "Renderer creation failed: %s\n", SDL_GetError());
        return 1;
    }

    const gd::LoadedAssets assets = gd::load_assets(options.assets_directory);
    if (!assets.error.empty()) {
        std::fprintf(stderr, "%s\n", assets.error.c_str());
        // Without an explicit directory, a missing pack only disables the room viewer.
        if (assets.found || !options.assets_directory.empty()) {
            return 1;
        }
    }
    std::optional<gd::RoomViewer> viewer;
    std::optional<gd::Program> session;
    if (assets.pack) {
        if (options.view_only) {
            if (!select_room(viewer.emplace(*assets.pack), options)) {
                return 2;
            }
        } else {
            session.emplace(*assets.pack, options.layer, options.area, options.screen);
            // A chosen place skips the title (and tells at once if there is no such place).
            if (options.direct && !session->play_now()) {
                std::fprintf(stderr, "no such room: area %d:%d screen %d\n", options.layer,
                             options.area, options.screen);
                return 2;
            }
        }
    }

    std::optional<gd::AudioOutput> audio;
    if (audio_ready && session) {
        if (!audio.emplace(assets.pack->sound).ok()) {
            std::fprintf(stderr, "No sound: %s\n", SDL_GetError());
        }
    }

    Gamepads gamepads;
    gd::FixedTimestep timestep;
    gd::InputFrame input;
    int simulated_steps = 0;
    Uint64 previous = SDL_GetTicksNS();

    while (process_events(gamepads)) {
        const Uint64 now = SDL_GetTicksNS();
        // With a frame limit, run one step per iteration so that runs are reproducible.
        const int steps =
            options.frame_limit ? 1 : timestep.advance(std::chrono::nanoseconds(now - previous));
        previous = now;

        for (int i = 0; i < steps; ++i) {
            if (live_input) {
                input = read_input(gamepads);
            } else {
                input = {};
                for (const auto &press : options.presses) {
                    if (press.step == simulated_steps) {
                        input.press(press.button);
                    }
                }
            }
            if (viewer) {
                viewer->step(input);
            } else if (session) {
                session->step(input);
                if (audio) {
                    audio->step(session->sounds(), session->frozen(), session->restricts_sounds());
                }
            }
            ++simulated_steps;
        }

        renderer.begin_frame({16, 16, 32});
        if (viewer) {
            renderer.draw_image(viewer->image());
        } else if (session) {
            renderer.draw_image(session->image());
        } else {
            draw_test_screen(renderer, input);
        }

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
