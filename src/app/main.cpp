#include "app/asset_loader.hpp"
#include "app/audio_output.hpp"
#include "app/menu.hpp"
#include "app/menu_view.hpp"
#include "app/program.hpp"
#include "app/room_viewer.hpp"
#include "config/asset_location.hpp"
#include "config/command_line.hpp"
#include "config/settings.hpp"
#include "core/fixed_timestep.hpp"
#include "core/screen.hpp"
#include "input/input_mapping.hpp"
#include "platform/process.hpp"
#include "render/renderer.hpp"
#include "save/save_state.hpp"
#include "ui/art.hpp"

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <system_error>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace {

using Gamepads = std::vector<gd::SdlPtr<SDL_Gamepad>>;

std::filesystem::path from_utf8(const char *text) {
    const std::string_view view = text != nullptr ? text : "";
    return std::filesystem::path(std::u8string(view.begin(), view.end()));
}

// The settings file sits with the assets: beside the program if it can, so that a portable
// folder stays portable.
struct SettingsFile {
    static constexpr const char *kName = "settings.ini";
    std::filesystem::path read;  // Empty: none yet.
    std::filesystem::path write;
};

SettingsFile settings_file() {
    // Under RecompLauncher what the game keeps goes in the folder it names for it.
    if (const char *data = SDL_getenv("RECOMPLAUNCHER_DATA")) {
        const auto path = from_utf8(data) / SettingsFile::kName;
        std::error_code error;
        const bool saved = std::filesystem::is_regular_file(path, error);
        return {saved ? path : std::filesystem::path{}, path};
    }
    const std::unique_ptr<char, decltype(&SDL_free)> user(SDL_GetPrefPath("", "GoonDocks"),
                                                          &SDL_free);
    const auto base = from_utf8(SDL_GetBasePath());
    const auto home = from_utf8(user.get());
    const auto found = gd::find_asset_file(std::nullopt, base, home, SettingsFile::kName);
    return {found.value_or(std::filesystem::path{}),
            gd::choose_output_directory(std::nullopt, base, home) / SettingsFile::kName};
}

std::string to_utf8(const std::filesystem::path &path) {
    const std::u8string text = path.u8string();
    return {text.begin(), text.end()};
}

gd::Settings load_settings(const SettingsFile &file) {
    if (file.read.empty()) {
        return {};
    }
    std::size_t size = 0;
    const std::unique_ptr<void, decltype(&SDL_free)> data(
        SDL_LoadFile(to_utf8(file.read).c_str(), &size), &SDL_free);
    return data ? gd::parse_settings({static_cast<const char *>(data.get()), size})
                : gd::Settings{};
}

void save_settings(const SettingsFile &file, const gd::Settings &settings) {
    const std::string text = gd::write_settings(settings);
    if (!SDL_SaveFile(to_utf8(file.write).c_str(), text.data(), text.size())) {
        std::fprintf(stderr, "Cannot save the settings: %s\n", SDL_GetError());
    }
}

std::optional<gd::Menu::Command> menu_command(const SDL_Event &event) {
    using Command = gd::Menu::Command;
    if (event.type == SDL_EVENT_KEY_DOWN) {
        switch (event.key.key) {
        case SDLK_UP:
            return Command::Up;
        case SDLK_DOWN:
            return Command::Down;
        case SDLK_LEFT:
            return Command::Left;
        case SDLK_RIGHT:
            return Command::Right;
        case SDLK_RETURN:
        case SDLK_SPACE:
            return Command::Accept;
        case SDLK_ESCAPE:
            return Command::Back;
        case SDLK_TAB:
            return (event.key.mod & SDL_KMOD_SHIFT) != 0 ? Command::PreviousTab : Command::NextTab;
        default:
            break;
        }
    } else if (event.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN) {
        switch (event.gbutton.button) {
        case SDL_GAMEPAD_BUTTON_DPAD_UP:
            return Command::Up;
        case SDL_GAMEPAD_BUTTON_DPAD_DOWN:
            return Command::Down;
        case SDL_GAMEPAD_BUTTON_DPAD_LEFT:
            return Command::Left;
        case SDL_GAMEPAD_BUTTON_DPAD_RIGHT:
            return Command::Right;
        case SDL_GAMEPAD_BUTTON_SOUTH:
            return Command::Accept;
        case SDL_GAMEPAD_BUTTON_EAST:
            return Command::Back;
        case SDL_GAMEPAD_BUTTON_LEFT_SHOULDER:
            return Command::PreviousTab;
        case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER:
            return Command::NextTab;
        default:
            break;
        }
    }
    return std::nullopt;
}

// What one event does to the menu.
gd::Menu::Action menu_event(const SDL_Event &event, gd::Menu &menu, gd::Settings &settings,
                            const gd::Renderer &renderer) {
    using Action = gd::Menu::Action;
    if (menu.waiting()) {
        if (event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat) {
            if (event.key.key == SDLK_ESCAPE || event.key.key == SDLK_F1) {
                menu.cancel();
            } else if (!menu.waiting_for_pad()) {
                return menu.assign(static_cast<int>(event.key.scancode), settings);
            }
        } else if (event.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN && menu.waiting_for_pad()) {
            return menu.assign(event.gbutton.button, settings);
        }
        return Action::None;
    }
    if (const auto command = menu_command(event)) {
        return menu.handle(*command, settings);
    }
    const bool click = event.type == SDL_EVENT_MOUSE_BUTTON_DOWN &&
                       event.button.button == SDL_BUTTON_LEFT;
    if (click || event.type == SDL_EVENT_MOUSE_MOTION) {
        const float x = click ? event.button.x : event.motion.x;
        const float y = click ? event.button.y : event.motion.y;
        const SDL_FPoint at = renderer.overlay_point(x, y, gd::ui::kWidth, gd::ui::kHeight);
        const gd::MenuHit hit = gd::menu_hit(menu, at);
        if (hit.row) {
            menu.point(*hit.row, hit.column);
            if (click) {
                return menu.handle(gd::Menu::Command::Accept, settings);
            }
        } else if (hit.tab && click) {
            menu.show(*hit.tab);
        }
    }
    return Action::None;
}

// Both sticks pressed at once: the gamepad's F1. True on the press that completes the pair.
bool menu_chord(const SDL_Event &event) {
    if (event.type != SDL_EVENT_GAMEPAD_BUTTON_DOWN) {
        return false;
    }
    const auto button = static_cast<SDL_GamepadButton>(event.gbutton.button);
    if (button != SDL_GAMEPAD_BUTTON_LEFT_STICK && button != SDL_GAMEPAD_BUTTON_RIGHT_STICK) {
        return false;
    }
    const SDL_GamepadButton other = button == SDL_GAMEPAD_BUTTON_LEFT_STICK
                                        ? SDL_GAMEPAD_BUTTON_RIGHT_STICK
                                        : SDL_GAMEPAD_BUTTON_LEFT_STICK;
    return SDL_GetGamepadButton(SDL_GetGamepadFromID(event.gbutton.which), other);
}

// The gamepad's quick save and load: the left stick held, and a shoulder button pressed.
std::optional<gd::Menu::Action> quick_chord(const SDL_Event &event) {
    using Action = gd::Menu::Action;
    if (event.type != SDL_EVENT_GAMEPAD_BUTTON_DOWN ||
        !SDL_GetGamepadButton(SDL_GetGamepadFromID(event.gbutton.which),
                              SDL_GAMEPAD_BUTTON_LEFT_STICK)) {
        return std::nullopt;
    }
    if (event.gbutton.button == SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER) {
        return Action::Save;
    }
    if (event.gbutton.button == SDL_GAMEPAD_BUTTON_LEFT_SHOULDER) {
        return Action::Load;
    }
    return std::nullopt;
}

// Quick saves lie with the settings.
std::filesystem::path slot_file(const SettingsFile &file, int slot) {
    return file.write.parent_path() / ("save" + std::to_string(slot) + ".sav");
}

// Both return what to tell the player.
std::string save_game(const std::filesystem::path &path, const gd::Program &session,
                      const gd::assets::AssetPack &pack, int slot) {
    const std::string name = "Slot " + std::to_string(slot);
    const auto snapshot = session.snapshot();
    if (!snapshot) {
        return "No game to save";
    }
    if (!gd::save::write_file(path, gd::save::write(*snapshot, pack))) {
        std::fprintf(stderr, "Cannot write %s\n", to_utf8(path).c_str());
        return name + ": cannot save";
    }
    return name + " saved";
}

// `loaded` says whether the game has changed.
std::string load_game(const std::filesystem::path &path, gd::Program &session,
                      const gd::assets::AssetPack &pack, int slot, bool &loaded) {
    const std::string name = "Slot " + std::to_string(slot);
    loaded = false;
    const auto text = gd::save::read_file(path);
    if (!text) {
        return name + " is empty";
    }
    const gd::save::ReadResult read = gd::save::read(*text, pack);
    if (!read.snapshot) {
        std::fprintf(stderr, "Cannot load %s: %s\n", to_utf8(path).c_str(), read.error.c_str());
        return name + ": cannot load"; // Why is said on the error output.
    }
    session.restore(*read.snapshot);
    loaded = true;
    return name + " loaded";
}

// Alt+Enter: between the window and the full screen, anywhere in the program.
bool fullscreen_chord(const SDL_Event &event) {
    return event.type == SDL_EVENT_KEY_DOWN && (event.key.mod & SDL_KMOD_ALT) != 0 &&
           (event.key.key == SDLK_RETURN || event.key.key == SDLK_KP_ENTER);
}

// Returns false when the user asks to quit.
bool process_events(Gamepads &gamepads, std::vector<SDL_Event> &events) {
    events.clear();
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
        if (event.type == SDL_EVENT_QUIT) {
            return false;
        }
        events.push_back(event);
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

gd::InputFrame read_input(const Gamepads &gamepads, const gd::Settings &settings) {
    const gd::Bindings bindings{settings.keys, settings.pad};
    int key_count = 0;
    const bool *keys = SDL_GetKeyboardState(&key_count);
    gd::InputFrame frame =
        gd::map_keyboard({keys, static_cast<std::size_t>(key_count)}, bindings);
    for (const auto &gamepad : gamepads) {
        frame |= gd::map_gamepad(gd::read_gamepad(gamepad.get()), bindings);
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

// Starts the setup window that lies next to the game. False if there is none or it cannot run.
bool start_setup() {
#ifdef _WIN32
    constexpr std::string_view kSetup = "goondocks-setup.exe";
#else
    constexpr std::string_view kSetup = "goondocks-setup";
#endif
    const std::string program = to_utf8(from_utf8(SDL_GetBasePath()) / kSetup);
    return gd::continue_as({program});
}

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
    // A reproducible run takes nothing from what the player saved, and saves nothing.
    const SettingsFile file = live_input ? settings_file() : SettingsFile{};
    gd::Settings settings = load_settings(file);
    if (options.scale_given || !live_input) {
        settings.window_scale = options.window_scale;
    }
    if (options.aspect_given || !live_input) {
        settings.pixel_aspect = options.pixel_aspect;
    }
    if (!options.filters.empty()) {
        settings.filters = retrofx::Chain::parse(options.filters);
    }
    gd::Renderer renderer(settings.window_scale, settings.pixel_aspect);
    if (!renderer.ok()) {
        std::fprintf(stderr, "Renderer creation failed: %s\n", SDL_GetError());
        return 1;
    }

    const gd::LoadedAssets assets = gd::load_assets(options.assets_directory);
    // A player without (usable) assets is taken to the setup window, which starts the game again.
    if (!assets.pack && live_input && options.assets_directory.empty() && start_setup()) {
        return 0;
    }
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

    if (settings.fullscreen) {
        renderer.set_window(settings.window_scale, settings.pixel_aspect, true);
    }

    std::optional<gd::AudioOutput> audio;
    const auto start_audio = [&] {
        if (audio_ready && session) {
            if (!audio.emplace(assets.pack->sound).ok()) {
                std::fprintf(stderr, "No sound: %s\n", SDL_GetError());
            }
            audio->set_volume(settings.muted ? 0 : settings.volume);
        }
    };
    start_audio();
    renderer.set_filters(settings.filters);

    gd::SdlPtr<SDL_Texture> logo;
    if (const gd::SdlPtr<SDL_Surface> surface{
            SDL_LoadPNG(to_utf8(from_utf8(SDL_GetBasePath()) / "logo.png").c_str())}) {
        logo.reset(SDL_CreateTextureFromSurface(renderer.handle(), surface.get()));
    }
    gd::Menu menu;
    if (options.menu_tab) {
        menu.open();
        menu.show(static_cast<gd::Menu::Tab>(*options.menu_tab % gd::Menu::kTabs));
        menu.point(0, 0);
    }
    // After the menu, the game takes no button until all have been let go.
    bool releasing = false;
    // What was done last with a quick save, and for how many more frames it is shown.
    constexpr int kNoticeFrames = 120;
    std::string notice;
    int notice_frames = 0;
    const auto tell = [&](std::string words) {
        notice = std::move(words);
        notice_frames = kNoticeFrames;
    };

    Gamepads gamepads;
    gd::PressEcho echo;
    gd::FixedTimestep timestep;
    gd::InputFrame input;
    int simulated_steps = 0;
    Uint64 previous = SDL_GetTicksNS();

    std::vector<SDL_Event> events;
    bool running = true;
    while (running && process_events(gamepads, events)) {
        for (const SDL_Event &event : events) {
            using Action = gd::Menu::Action;
            Action action = Action::None;
            if (event.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN &&
                echo.repeats(event.gbutton.which, event.gbutton.button, event.gbutton.timestamp)) {
                continue;
            }
            if (fullscreen_chord(event)) {
                if (!event.key.repeat) {
                    settings.fullscreen = !settings.fullscreen;
                    renderer.set_window(settings.window_scale, settings.pixel_aspect,
                                        settings.fullscreen);
                    if (live_input) {
                        save_settings(file, settings);
                    }
                    releasing = true; // Its Enter is not the game's Start.
                }
                continue;
            }
            const bool f1 = event.type == SDL_EVENT_KEY_DOWN && event.key.key == SDLK_F1 &&
                            !event.key.repeat;
            // The keys of the quick saves; rebinding keeps them to itself.
            const SDL_Keycode pressed_key =
                event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat && !menu.waiting()
                    ? event.key.key
                    : SDLK_UNKNOWN;
            if (pressed_key == SDLK_F6 || pressed_key == SDLK_F7) {
                const int by = pressed_key == SDLK_F7 ? 1 : gd::kSaveSlots - 1;
                settings.save_slot = (settings.save_slot - 1 + by) % gd::kSaveSlots + 1;
                if (live_input) {
                    save_settings(file, settings);
                }
                tell("Save slot " + std::to_string(settings.save_slot));
                continue;
            }
            const auto quick = menu.is_open() ? std::nullopt : quick_chord(event);
            if (pressed_key == SDLK_F5) {
                action = Action::Save;
            } else if (pressed_key == SDLK_F9) {
                action = Action::Load;
            } else if (quick) {
                action = *quick;
            } else if ((f1 || menu_chord(event)) && !menu.waiting()) {
                if (menu.is_open()) {
                    action = Action::Close;
                } else {
                    menu.open();
                }
            } else if (menu.is_open()) {
                const gd::Settings before = settings;
                action = menu_event(event, menu, settings, renderer);
                if (action == Action::Changed) {
                    if (settings.window_scale != before.window_scale ||
                        settings.fullscreen != before.fullscreen ||
                        settings.pixel_aspect != before.pixel_aspect) {
                        renderer.set_window(settings.window_scale, settings.pixel_aspect,
                                            settings.fullscreen);
                    }
                    renderer.set_filters(settings.filters);
                    if (audio) {
                        audio->set_volume(settings.muted ? 0 : settings.volume);
                    }
                    if (live_input) {
                        save_settings(file, settings);
                    }
                }
            }
            if (action == Action::Quit) {
                running = false;
            } else if (action == Action::Title && assets.pack && session) {
                session.emplace(*assets.pack, options.layer, options.area, options.screen);
                audio.reset();
                start_audio();
            }
            const bool quick_save = action == Action::Save || action == Action::Load;
            // A reproducible run has no saves of its own.
            if (quick_save && live_input && session) {
                const auto path = slot_file(file, settings.save_slot);
                if (action == Action::Save) {
                    tell(save_game(path, *session, *assets.pack, settings.save_slot));
                } else {
                    bool loaded = false;
                    tell(load_game(path, *session, *assets.pack, settings.save_slot, loaded));
                    if (loaded) { // Nothing of what was being heard goes on.
                        audio.reset();
                        start_audio();
                    }
                }
            }
            if (action == Action::Close || action == Action::Title ||
                (quick_save && menu.is_open())) {
                menu.close();
                releasing = true;
            }
        }

        const Uint64 now = SDL_GetTicksNS();
        // With a frame limit, run one step per iteration so that runs are reproducible.
        const int steps =
            options.frame_limit ? 1 : timestep.advance(std::chrono::nanoseconds(now - previous));
        previous = now;

        for (int i = 0; i < steps; ++i) {
            if (live_input) {
                input = read_input(gamepads, settings);
                if (releasing) {
                    releasing = input != gd::InputFrame{};
                    input = {};
                }
            } else {
                input = {};
                for (const auto &press : options.presses) {
                    if (press.step == simulated_steps) {
                        input.press(press.button);
                    }
                }
            }
            if (menu.is_open()) {
                // The game waits, silent.
            } else if (viewer) {
                viewer->step(input);
            } else if (session) {
                session->step(input);
                if (audio) {
                    audio->step(session->sounds(), session->frozen(), session->restricts_sounds());
                }
            }
            ++simulated_steps;
            notice_frames = notice_frames > 0 ? notice_frames - 1 : 0;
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
        // Without the menu or filters the picture is the logical frame; with them, the window.
        const bool whole_window =
            menu.is_open() || notice_frames > 0 || settings.filters.active();
        const auto screenshot = [&] {
            if (last_frame && !options.screenshot_path.empty() &&
                !renderer.save_screenshot(options.screenshot_path)) {
                std::fprintf(stderr, "Screenshot failed: %s\n", SDL_GetError());
                return false;
            }
            return true;
        };
        if (!whole_window && !screenshot()) {
            return 1;
        }
        if (menu.is_open()) {
            renderer.compose(gd::ui::kWidth, gd::ui::kHeight, [&](SDL_Renderer *target) {
                gd::draw_menu(target, logo.get(), menu, settings, renderer.filters_available());
            }, !gd::see_through(menu, settings));
        } else if (notice_frames > 0) {
            renderer.compose(gd::ui::kWidth, gd::ui::kHeight,
                             [&](SDL_Renderer *target) { gd::draw_notice(target, notice); }, false);
        } else {
            renderer.compose();
        }
        if (whole_window && !screenshot()) {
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
