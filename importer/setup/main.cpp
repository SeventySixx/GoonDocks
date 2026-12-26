// goondocks-setup: the window where the user drops the ROM, watches it being unpacked and starts
// the game. [ROM] imports at once; --output DIR chooses where; --frames N and --screenshot FILE
// are for tests.
#include "assets/asset_pack.hpp"
#include "config/asset_location.hpp"
#include "install.hpp"
#include "platform/process.hpp"
#include "platform/sdl_handles.hpp"
#include "ui/art.hpp"

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace {

namespace fs = std::filesystem;
using namespace gd::ui;
using gd::import::from_utf8;
using gd::import::to_utf8;

// The import takes a fraction of a second: its steps are shown at a pace that can be read, two
// seconds and a half each.
constexpr Uint64 kTicksPerStep = 150; // Sixtieths of a second.
constexpr SDL_FRect kBox{72, 116, 368, 192};
constexpr SDL_FRect kPlay{192, 315, 128, 28};

enum class Stage { Waiting, Unpacking, Ready, Failed };

struct Setup {
    fs::path directory; // Where the assets go.
    Stage stage = Stage::Waiting;
    bool already = false;           // Ready because of an earlier run.
    std::vector<std::string> steps; // Of the last import,
    std::string error;              // and why it failed.
    Uint64 began = 0;               // When it began to be shown.
};

// The file browser may answer from another thread.
struct Chosen {
    std::mutex mutex;
    std::optional<std::string> path;
    std::string error;
};

void SDLCALL on_chosen(void *data, const char *const *files, int) {
    Chosen &chosen = *static_cast<Chosen *>(data);
    const std::scoped_lock lock(chosen.mutex);
    if (files == nullptr) {
        chosen.error = std::string("cannot open the file browser: ") + SDL_GetError();
    } else if (files[0] != nullptr) {
        chosen.path = files[0];
    }
}

// Whether a pack this version of the game can read is there already.
bool has_assets(const fs::path &directory) {
    const std::string path = to_utf8(directory / gd::assets::kPackFileName);
    std::size_t size = 0;
    const std::unique_ptr<void, decltype(&SDL_free)> data(SDL_LoadFile(path.c_str(), &size),
                                                          &SDL_free);
    return data && gd::assets::deserialize(
                       {static_cast<const std::uint8_t *>(data.get()), size})
                       .pack.has_value();
}

void unpack(Setup &setup, const std::string &rom, Uint64 tick) {
    setup.steps.clear();
    const gd::import::InstallResult result = gd::import::install(
        from_utf8(rom), setup.directory,
        [&setup](std::string_view step) { setup.steps.emplace_back(step); });
    setup.error = result.error;
    setup.already = false;
    setup.began = tick;
    setup.stage = Stage::Unpacking;
}

// Splits a message into lines that fit the parchment.
std::vector<std::string> wrap(std::string_view message, std::size_t width) {
    std::vector<std::string> lines;
    while (!message.empty() && lines.size() < 6) {
        std::size_t end = std::min(width, message.size());
        if (end < message.size()) {
            const std::size_t space = message.rfind(' ', end);
            if (space != std::string_view::npos && space > 0) {
                end = space;
            }
        }
        lines.emplace_back(message.substr(0, end));
        message.remove_prefix(end);
        while (message.starts_with(' ')) {
            message.remove_prefix(1);
        }
    }
    return lines;
}

void draw_box(SDL_Renderer *renderer, const Setup &setup, Uint64 tick, bool lit) {
    constexpr float kMiddle = kWidth / 2.0F;
    const bool busy = setup.stage == Stage::Unpacking;
    frame(renderer, kBox, lit && !busy);
    if (busy) {
        text(renderer, kMiddle, kBox.y + 24, 1.5F, kInk, "Unpacking your ROM");
        const std::size_t shown = std::min<std::size_t>(
            static_cast<std::size_t>((tick - setup.began) / kTicksPerStep) + 1, setup.steps.size());
        for (std::size_t i = 0; i < shown; ++i) {
            const bool last = i + 1 == shown;
            text(renderer, kMiddle, kBox.y + 44 + static_cast<float>(i) * 12, 1,
                 last ? kInk : kFadedInk, setup.steps[i]);
        }
        // The bar moves all the time, so that a step being read does not look like a halt.
        const float done = std::min(1.0F, static_cast<float>(tick - setup.began) /
                                              static_cast<float>(kTicksPerStep *
                                                                 setup.steps.size()));
        fill(renderer, kBox.x + 48, kBox.y + kBox.h - 34, kBox.w - 96, 12, kInk);
        fill(renderer, kBox.x + 50, kBox.y + kBox.h - 32, kBox.w - 100, 8, kBone);
        fill(renderer, kBox.x + 50, kBox.y + kBox.h - 32, (kBox.w - 100) * done, 8, kBlood);
        return;
    }
    cartridge(renderer, kMiddle - 30, kBox.y + 20);
    if (setup.stage == Stage::Failed) {
        text(renderer, kMiddle, kBox.y + 100, 1.5F, kBlood, "That did not work");
        const std::vector<std::string> lines = wrap(setup.error, 40);
        for (std::size_t i = 0; i < lines.size(); ++i) {
            text(renderer, kMiddle, kBox.y + 118 + static_cast<float>(i) * 10, 1, kInk, lines[i]);
        }
        text(renderer, kMiddle, kBox.y + kBox.h - 24, 1, kFadedInk,
             "drop another file, or click to browse");
        return;
    }
    const bool ready = setup.stage == Stage::Ready;
    text(renderer, kMiddle, kBox.y + 104, 1.5F, kInk,
         !ready          ? "Drag your ROM here"
         : setup.already ? "The game is ready!"
                         : "Treasure unpacked!");
    text(renderer, kMiddle, kBox.y + 128, 1, kFadedInk,
         ready ? "press PLAY to set off" : "or click to browse: .nes, zip, rar, 7z");
    text(renderer, kMiddle, kBox.y + 156, 1, kFadedInk,
         ready ? "drop your ROM here to import it again" : "The Goonies II - NES, USA version");
}

void draw(SDL_Renderer *renderer, SDL_Texture *picture, const Setup &setup, Uint64 tick,
          SDL_FPoint pointer, bool dragging) {
    constexpr float kMiddle = kWidth / 2.0F;
    background(renderer, tick);
    logo(renderer, picture, 56, 8, 400);
    // Flush with the left edge of the frame and its bolts.
    constexpr std::string_view kOwner = "\xC2\xA9 2026 SeventySixx";
    const float half = static_cast<float>(kOwner.size() - 1) * // The sign takes two bytes.
                       SDL_DEBUG_TEXT_FONT_CHARACTER_SIZE / 2;
    text(renderer, kBox.x - 2 + half, 101, 1, kDim, kOwner);
    draw_box(renderer, setup, tick, dragging || SDL_PointInRectFloat(&pointer, &kBox));
    button(renderer, kPlay, setup.stage == Stage::Ready,
           SDL_PointInRectFloat(&pointer, &kPlay), "PLAY");
    constexpr const char *kNotice[]{
        "GoonDocks is a fan project to preserve the NES game.",
        "It is not affiliated with or endorsed by Konami,",
        "Warner Bros. or Nintendo; names and game content belong",
        "to their owners. It contains no game data: you need",
        "a dump of your own cartridge."};
    float y = 348;
    for (const char *line : kNotice) {
        text(renderer, kMiddle, y, 1, kDim, line);
        y += 10;
    }
}

bool start_game(const Setup &setup, const fs::path &base) {
#ifdef SDL_PLATFORM_WINDOWS
    const std::string game = to_utf8(base / "goondocks.exe");
#else
    const std::string game = to_utf8(base / "goondocks");
#endif
    return gd::continue_as({game, "--assets", to_utf8(setup.directory)});
}

} // namespace

int main(int argc, char *argv[]) {
    std::optional<std::string> rom;
    std::optional<fs::path> requested_output;
    std::string screenshot;
    long frames = 0;
    for (int i = 1; i < argc; ++i) {
        const std::string_view argument = argv[i];
        if (argument == "--output" && i + 1 < argc) {
            requested_output = from_utf8(argv[++i]);
        } else if (argument == "--screenshot" && i + 1 < argc) {
            screenshot = argv[++i];
        } else if (argument == "--frames" && i + 1 < argc) {
            frames = std::strtol(argv[++i], nullptr, 10);
        } else if (!rom && !argument.starts_with("--")) {
            rom = std::string(argument);
        } else {
            std::fprintf(stderr, "Usage: goondocks-setup [ROM] [--output DIRECTORY]\n");
            return 2;
        }
    }

    // Windows lets a program in the background only flash in the task bar: ask for more. And
    // where the focus cannot be had, the click that brings it counts too.
    SDL_SetHint(SDL_HINT_FORCE_RAISEWINDOW, "1");
    SDL_SetHint(SDL_HINT_MOUSE_FOCUS_CLICKTHROUGH, "1");
    const gd::SdlSession sdl(SDL_INIT_VIDEO);
    if (!sdl.ok()) {
        std::fprintf(stderr, "SDL initialization failed: %s\n", SDL_GetError());
        return 1;
    }
    SDL_Window *raw_window = nullptr;
    SDL_Renderer *raw_renderer = nullptr;
    const bool created = SDL_CreateWindowAndRenderer("GoonDocks", 2 * kWidth, 2 * kHeight,
                                                     SDL_WINDOW_RESIZABLE, &raw_window,
                                                     &raw_renderer);
    const gd::SdlPtr<SDL_Window> window(raw_window);
    const gd::SdlPtr<SDL_Renderer> renderer(raw_renderer);
    if (!created) {
        std::fprintf(stderr, "Cannot open the window: %s\n", SDL_GetError());
        return 1;
    }
    SDL_SetRenderLogicalPresentation(renderer.get(), kWidth, kHeight,
                                     SDL_LOGICAL_PRESENTATION_LETTERBOX);
    SDL_SetRenderDrawBlendMode(renderer.get(), SDL_BLENDMODE_BLEND);
    SDL_SetRenderVSync(renderer.get(), 1);

    const char *base_path = SDL_GetBasePath();
    const fs::path base = from_utf8(base_path ? base_path : "");
    const std::unique_ptr<char, decltype(&SDL_free)> user(SDL_GetPrefPath("", "GoonDocks"),
                                                          &SDL_free);
    // The pictures sit next to the program; without them the screen still works.
    gd::SdlPtr<SDL_Texture> picture;
    if (gd::SdlPtr<SDL_Surface> surface{SDL_LoadPNG(to_utf8(base / "logo.png").c_str())}) {
        picture.reset(SDL_CreateTextureFromSurface(renderer.get(), surface.get()));
    }
    if (gd::SdlPtr<SDL_Surface> icon{SDL_LoadPNG(to_utf8(base / "icon.png").c_str())}) {
        SDL_SetWindowIcon(window.get(), icon.get());
    }

    Setup setup;
    setup.directory = gd::choose_output_directory(requested_output, base,
                                                  from_utf8(user ? user.get() : ""));
    if (has_assets(setup.directory)) {
        setup.stage = Stage::Ready;
        setup.already = true;
    }

    Chosen chosen;
    SDL_FPoint pointer{-1, -1};
    bool dragging = false;
    bool running = true;
    for (long frame_count = 0; running; ++frame_count) {
        // With a frame limit, time is counted in frames so that runs are reproducible.
        const Uint64 tick =
            frames > 0 ? static_cast<Uint64>(frame_count) : SDL_GetTicks() * 60 / 1000;
        bool browse = false;
        bool play = false;
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            SDL_ConvertEventToRenderCoordinates(renderer.get(), &event);
            const bool busy = setup.stage == Stage::Unpacking;
            if (event.type == SDL_EVENT_QUIT) {
                running = false;
            } else if (event.type == SDL_EVENT_MOUSE_MOTION) {
                pointer = {event.motion.x, event.motion.y};
            } else if (event.type == SDL_EVENT_DROP_BEGIN) {
                dragging = true;
            } else if (event.type == SDL_EVENT_DROP_COMPLETE) {
                dragging = false;
            } else if (event.type == SDL_EVENT_DROP_FILE && !busy) {
                rom = event.drop.data;
            } else if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN &&
                       event.button.button == SDL_BUTTON_LEFT) {
                const SDL_FPoint at{event.button.x, event.button.y};
                browse = !busy && SDL_PointInRectFloat(&at, &kBox);
                play = setup.stage == Stage::Ready && SDL_PointInRectFloat(&at, &kPlay);
            } else if (event.type == SDL_EVENT_KEY_DOWN && event.key.key == SDLK_RETURN && !busy) {
                (setup.stage == Stage::Ready ? play : browse) = true;
            }
        }
        if (browse) {
            static constexpr SDL_DialogFileFilter kFilters[]{{"NES ROM or archive", "nes;zip;rar;7z;gz;tgz;bz2;xz;tar"},
                                                             {"All files", "*"}};
            SDL_ShowOpenFileDialog(on_chosen, &chosen, window.get(), kFilters, 2, nullptr, false);
        }
        {
            const std::scoped_lock lock(chosen.mutex);
            if (chosen.path) {
                rom = std::move(chosen.path);
                chosen.path.reset();
            }
            if (!chosen.error.empty()) {
                setup.error = std::move(chosen.error);
                chosen.error.clear();
                setup.stage = Stage::Failed;
            }
        }
        if (rom) {
            unpack(setup, *rom, tick);
            rom.reset();
        }
        if (setup.stage == Stage::Unpacking &&
            tick - setup.began >= kTicksPerStep * setup.steps.size()) {
            setup.stage = setup.error.empty() ? Stage::Ready : Stage::Failed;
            // The ROM was dropped or chosen from another window, which may still have the focus:
            // take it back, so that the first Enter or click starts the game.
            SDL_RaiseWindow(window.get());
        }
        if (play) {
            if (start_game(setup, base)) {
                break;
            }
            setup.error = std::string("cannot start the game: ") + SDL_GetError();
            setup.stage = Stage::Failed;
        }

        SDL_SetRenderDrawColor(renderer.get(), 0, 0, 0, 255);
        SDL_RenderClear(renderer.get());
        draw(renderer.get(), picture.get(), setup, tick, pointer, dragging);
        const bool last_frame = frames > 0 && frame_count + 1 >= frames;
        if (last_frame && !screenshot.empty()) {
            const gd::SdlPtr<SDL_Surface> shot(SDL_RenderReadPixels(renderer.get(), nullptr));
            if (!shot || !SDL_SaveBMP(shot.get(), screenshot.c_str())) {
                std::fprintf(stderr, "Screenshot failed: %s\n", SDL_GetError());
                return 1;
            }
        }
        SDL_RenderPresent(renderer.get());
        if (last_frame) {
            break;
        }
        SDL_Delay(5);
    }
    return 0;
}
