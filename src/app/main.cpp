#include "app/asset_loader.hpp"
#include "app/audio_output.hpp"
#include "app/menu.hpp"
#include "app/menu_view.hpp"
#include "app/program.hpp"
#include "app/rewind.hpp"
#include "app/room_viewer.hpp"
#include "app/save_slots.hpp"
#include "app/watch.hpp"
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
#include <set>
#include <string>
#include <string_view>
#include <utility>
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

// What a key or gamepad code is the shortcut of, if it is one of saving or loading.
std::optional<gd::Menu::Action> shortcut(int code,
                                         const std::array<int, gd::kShortcuts> &codes) {
    if (code == codes[static_cast<std::size_t>(gd::Shortcut::Save)]) {
        return gd::Menu::Action::Save;
    }
    if (code == codes[static_cast<std::size_t>(gd::Shortcut::Load)]) {
        return gd::Menu::Action::Load;
    }
    return std::nullopt;
}

// The gamepad's quick save and load: their own buttons, or with none the left stick held and a
// shoulder button pressed.
std::optional<gd::Menu::Action> quick_action(const SDL_Event &event, const gd::Settings &settings) {
    using Action = gd::Menu::Action;
    if (event.type != SDL_EVENT_GAMEPAD_BUTTON_DOWN) {
        return std::nullopt;
    }
    if (const auto own = shortcut(event.gbutton.button, settings.shortcut_pad)) {
        return own;
    }
    if (!SDL_GetGamepadButton(SDL_GetGamepadFromID(event.gbutton.which),
                              SDL_GAMEPAD_BUTTON_LEFT_STICK)) {
        return std::nullopt;
    }
    const auto &pad = settings.shortcut_pad;
    if (event.gbutton.button == SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER &&
        pad[static_cast<std::size_t>(gd::Shortcut::Save)] == gd::kNoButton) {
        return Action::Save;
    }
    if (event.gbutton.button == SDL_GAMEPAD_BUTTON_LEFT_SHOULDER &&
        pad[static_cast<std::size_t>(gd::Shortcut::Load)] == gd::kNoButton) {
        return Action::Load;
    }
    return std::nullopt;
}

// Alt+Enter: between the window and the full screen, anywhere in the program.
bool fullscreen_chord(const SDL_Event &event) {
    return event.type == SDL_EVENT_KEY_DOWN && (event.key.mod & SDL_KMOD_ALT) != 0 &&
           (event.key.key == SDLK_RETURN || event.key.key == SDLK_KP_ENTER);
}

// The triggers held, by gamepad and code.
using Triggers = std::set<std::pair<SDL_JoystickID, int>>;

// A trigger pulled is told as a gamepad button pressed, once: everything after takes it so.
void trigger_press(const SDL_Event &event, Triggers &triggers, std::vector<SDL_Event> &events) {
    const int code = gd::trigger_code(event.gaxis.axis);
    if (code == gd::kNoButton) {
        return;
    }
    const std::pair held{event.gaxis.which, code};
    if (!gd::trigger_held(event.gaxis.value)) {
        triggers.erase(held);
    } else if (triggers.insert(held).second) {
        SDL_Event press{};
        press.gbutton.type = SDL_EVENT_GAMEPAD_BUTTON_DOWN;
        press.gbutton.timestamp = event.gaxis.timestamp;
        press.gbutton.which = event.gaxis.which;
        press.gbutton.button = static_cast<Uint8>(code);
        events.push_back(press);
    }
}

// Returns false when the user asks to quit.
bool process_events(Gamepads &gamepads, Triggers &triggers, std::vector<SDL_Event> &events) {
    events.clear();
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
        if (event.type == SDL_EVENT_QUIT) {
            return false;
        }
        events.push_back(event);
        if (event.type == SDL_EVENT_GAMEPAD_AXIS_MOTION) {
            trigger_press(event, triggers, events);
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

// Going back in time is held, not pressed.
bool rewind_held(const Gamepads &gamepads, const gd::Settings &settings) {
    constexpr auto kRewind = static_cast<std::size_t>(gd::Shortcut::Rewind);
    int key_count = 0;
    const bool *keys = SDL_GetKeyboardState(&key_count);
    const int key = settings.shortcut_keys[kRewind];
    if (key > 0 && key < key_count && keys[key]) {
        return true;
    }
    const int button = settings.shortcut_pad[kRewind];
    return button != gd::kNoButton && std::ranges::any_of(gamepads, [button](const auto &gamepad) {
               return gd::read_gamepad(gamepad.get()).buttons[static_cast<std::size_t>(button)];
           });
}

// A hit, felt. A gamepad without motors takes no notice.
void rumble(const Gamepads &gamepads) {
    for (const auto &gamepad : gamepads) {
        SDL_RumbleGamepad(gamepad.get(), 0x9000, 0xC000, 220);
    }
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
    if (options.widescreen || !live_input) {
        settings.widescreen = options.widescreen;
    }
    if (!options.palette.empty()) {
        settings.colors = gd::color_set(options.palette);
    }
    if (!options.filters.empty()) {
        settings.filters = retrofx::Chain::parse(options.filters);
    }
    gd::Renderer renderer(settings.window_scale, settings.pixel_aspect, settings.widescreen);
    if (!renderer.ok()) {
        std::fprintf(stderr, "Renderer creation failed: %s\n", SDL_GetError());
        return 1;
    }

    renderer.set_colors(settings.colors);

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
        renderer.set_window(settings.window_scale, settings.pixel_aspect, true,
                            settings.widescreen);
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
    bool slot_notice = false; // What is shown is the card of the slot just chosen.
    const auto tell = [&](std::string words) {
        notice = std::move(words);
        notice_frames = kNoticeFrames;
        slot_notice = false;
    };

    // The card of the slot in use, made when it is first wanted and again when it may have changed.
    const std::filesystem::path saves = file.write.parent_path(); // Saves lie with the settings.
    std::optional<gd::SlotCard> card;
    gd::SdlPtr<SDL_Texture> card_picture;
    int card_slot = -1; // None: to be made.
    const auto slot_card = [&]() -> const gd::SlotCard * {
        if (!live_input || !session) {
            return nullptr;
        }
        if (card_slot != settings.save_slot) {
            card_slot = settings.save_slot;
            const auto path = gd::slot_file(saves, card_slot);
            card = gd::SlotCard{gd::slot_name(card_slot), "Empty", {}, nullptr};
            card_picture.reset();
            if (const auto text = gd::save::read_file(path)) {
                card->when = gd::written_at(path);
                if (const auto preview = gd::preview_save(*text, *assets.pack)) {
                    card->place = preview->place;
                    card_picture = renderer.picture(preview->image);
                    card->picture = card_picture.get();
                } else {
                    card->place = "Cannot be loaded";
                }
            }
        }
        return &*card;
    };

    gd::Rewind rewind;
    gd::Watch watch;
    bool rewound = false; // The game is being taken back.
    int wound = 0;        // Steps for which it has been, without a break.
    bool away = false;    // Another window has the focus: the game waits.
    // The game has been put where it was not going: nothing before is to be compared with it.
    const auto start_over = [&] {
        rewind.clear();
        watch.reset();
    };

    Gamepads gamepads;
    gd::PressEcho echo;
    gd::FixedTimestep timestep;
    gd::InputFrame input;
    int simulated_steps = 0;
    Uint64 previous = SDL_GetTicksNS();

    std::vector<SDL_Event> events;
    Triggers triggers;
    bool running = true;
    while (running && process_events(gamepads, triggers, events)) {
        for (const SDL_Event &event : events) {
            using Action = gd::Menu::Action;
            Action action = Action::None;
            if (event.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN &&
                echo.repeats(event.gbutton.which, event.gbutton.button, event.gbutton.timestamp)) {
                continue;
            }
            if (live_input && event.type == SDL_EVENT_WINDOW_FOCUS_LOST) {
                away = true;
            } else if (live_input && event.type == SDL_EVENT_WINDOW_FOCUS_GAINED && away) {
                away = false;
                releasing = true; // What brought the window back is not for the game.
            }
            if (fullscreen_chord(event)) {
                if (!event.key.repeat) {
                    settings.fullscreen = !settings.fullscreen;
                    renderer.set_window(settings.window_scale, settings.pixel_aspect,
                                        settings.fullscreen, settings.widescreen);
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
            const bool new_key =
                event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat && !menu.waiting();
            const SDL_Keycode pressed_key = new_key ? event.key.key : SDLK_UNKNOWN;
            if (pressed_key == SDLK_F6 || pressed_key == SDLK_F7) {
                settings.turn_slot(pressed_key == SDLK_F7 ? 1 : -1);
                if (live_input) {
                    save_settings(file, settings);
                }
                tell(gd::slot_name(settings.save_slot));
                slot_notice = true;
                continue;
            }
            const auto quick =
                menu.is_open() ? std::nullopt : quick_action(event, settings);
            // In the menu its own keys come first.
            const auto key_action = new_key && !(menu.is_open() && menu_command(event))
                                        ? shortcut(event.key.scancode, settings.shortcut_keys)
                                        : std::nullopt;
            if (key_action) {
                action = *key_action;
            } else if (quick) {
                action = *quick;
            } else if ((f1 || menu_chord(event)) && !menu.waiting()) {
                if (menu.is_open()) {
                    action = Action::Close;
                } else {
                    menu.open();
                    card_slot = -1;
                }
            } else if (menu.is_open()) {
                const gd::Settings before = settings;
                action = menu_event(event, menu, settings, renderer);
                if (action == Action::Changed) {
                    if (settings.window_scale != before.window_scale ||
                        settings.fullscreen != before.fullscreen ||
                        settings.pixel_aspect != before.pixel_aspect ||
                        settings.widescreen != before.widescreen) {
                        renderer.set_window(settings.window_scale, settings.pixel_aspect,
                                            settings.fullscreen, settings.widescreen);
                    }
                    renderer.set_filters(settings.filters);
                    renderer.set_colors(settings.colors);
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
                start_over();
            }
            const bool quick_save = action == Action::Save || action == Action::Load;
            // A reproducible run has no saves of its own.
            if (quick_save && live_input && session) {
                const int slot = settings.save_slot;
                const auto path = gd::slot_file(saves, slot);
                if (action == Action::Save && slot == gd::kAutoSlot) {
                    tell("The game writes this one");
                } else if (action == Action::Save) {
                    tell(gd::save_game(path, *session, *assets.pack, slot));
                    card_slot = -1;
                } else {
                    bool loaded = false;
                    tell(gd::load_game(path, *session, *assets.pack, slot, loaded));
                    if (loaded) { // Nothing of what was being heard goes on.
                        audio.reset();
                        start_audio();
                        start_over();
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

        const bool rewinding = live_input && rewind_held(gamepads, settings);
        if (!rewinding) {
            rewind.release();
        }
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
            if (menu.is_open() || away) {
                // The game waits, silent.
            } else if (viewer) {
                viewer->step(input);
            } else if (rewinding && !rewind.spent() && session &&
                       session->playing_state() != nullptr) {
                // Back through the last seconds; at their beginning the game goes on by itself.
                if (const auto earlier = rewind.back()) {
                    session->restore(*earlier);
                    rewound = true;
                }
                if (audio) {
                    audio->rewind();
                }
                ++wound;
            } else if (session) {
                session->set_view_width(renderer.width());
                if (rewound) { // The music starts again from where the game now is.
                    rewound = false;
                    if (audio) {
                        audio->restart();
                    }
                    watch.reset();
                }
                session->step(input);
                if (audio) {
                    audio->step(session->sounds(), session->frozen(), session->restricts_sounds());
                }
                if (live_input) {
                    if (const auto snapshot = session->snapshot()) {
                        rewind.record(*snapshot);
                    } else {
                        rewind.clear();
                    }
                    const gd::Watch::News news = watch.look(session->playing_state());
                    if (news.hit && settings.rumble) {
                        rumble(gamepads);
                    }
                    if (news.new_area && settings.autosave) { // Said only if it fails, on the error output.
                        (void)gd::save_game(gd::slot_file(saves, gd::kAutoSlot), *session,
                                            *assets.pack, gd::kAutoSlot);
                        card_slot = -1;
                    }
                }
            }
            ++simulated_steps;
            notice_frames = notice_frames > 0 ? notice_frames - 1 : 0;
        }

        const bool winding = rewinding && !rewind.spent() && !menu.is_open() && !away &&
                             session && session->playing_state() != nullptr;
        if (!winding) {
            wound = 0;
        }
        renderer.set_rewinding(winding ? std::optional(static_cast<float>(wound) / 60.0F)
                                       : std::nullopt);
        renderer.begin_frame({16, 16, 32});
        if (viewer) {
            renderer.draw_image(viewer->image());
        } else if (session) {
            renderer.draw_image(session->image(renderer.width()));
        } else {
            draw_test_screen(renderer, input);
        }

        const bool last_frame = options.frame_limit && simulated_steps >= *options.frame_limit;
        // Without the menu or filters the picture is the logical frame; with them, the window.
        const bool whole_window =
            menu.is_open() || away || winding || notice_frames > 0 || settings.filters.active();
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
            const gd::SlotCard *shown =
                menu.tab() == gd::Menu::Tab::General ? slot_card() : nullptr;
            renderer.compose(gd::ui::kWidth, gd::ui::kHeight, [&](SDL_Renderer *target) {
                gd::draw_menu(target, logo.get(), menu, settings, renderer.filters_available(),
                              shown);
            }, !gd::see_through(menu, settings));
        } else if (away) {
            renderer.compose(gd::ui::kWidth, gd::ui::kHeight,
                             [](SDL_Renderer *target) { gd::draw_notice(target, "Paused"); });
        } else if (const gd::SlotCard *shown =
                       notice_frames > 0 && slot_notice ? slot_card() : nullptr) {
            renderer.compose(gd::ui::kWidth, gd::ui::kHeight,
                             [&](SDL_Renderer *target) { gd::draw_slot_notice(target, *shown); },
                             false);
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
