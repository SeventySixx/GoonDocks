// goondocks-import ROM [--output DIR]: converts the user's ROM into the game's asset pack.
#include "config/asset_location.hpp"
#include "install.hpp"
#include "platform/sdl_handles.hpp"

#include <SDL3/SDL_main.h>

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <optional>
#include <string_view>

int main(int argc, char *argv[]) {
    namespace fs = std::filesystem;
    using gd::import::from_utf8;
    std::optional<fs::path> rom_path;
    std::optional<fs::path> requested_output;
    for (int i = 1; i < argc; ++i) {
        const std::string_view argument = argv[i];
        if (argument == "--output" && i + 1 < argc) {
            requested_output = from_utf8(argv[++i]);
        } else if (!rom_path && !argument.starts_with("--")) {
            rom_path = from_utf8(argument);
        } else {
            rom_path.reset();
            break;
        }
    }
    if (!rom_path) {
        std::fprintf(stderr, "Usage: goondocks-import ROM [--output DIRECTORY]\n");
        return 2;
    }

    const char *base = SDL_GetBasePath();
    // Asking for the user directory creates it: not when the output is given.
    const std::unique_ptr<char, decltype(&SDL_free)> user(
        requested_output ? nullptr : SDL_GetPrefPath("", "GoonDocks"), &SDL_free);
    if (!requested_output && (base == nullptr || !user)) {
        std::fprintf(stderr, "Error: cannot determine where to write; use --output\n");
        return 1;
    }
    const fs::path directory = gd::choose_output_directory(
        requested_output, from_utf8(base ? base : ""), from_utf8(user ? user.get() : ""));
    const gd::import::InstallResult result = gd::import::install(*rom_path, directory);
    if (!result.error.empty()) {
        // RecompLauncher reads this from a preparation step, and asks for another file.
        if (result.rom_refused && std::getenv("RECOMPLAUNCHER") != nullptr) {
            std::printf("wrong-input game %s\n", result.error.c_str());
        }
        std::fprintf(stderr, "Error: %s\n", result.error.c_str());
        return 1;
    }
    std::printf("Imported %s into %s\n", result.summary.c_str(),
                gd::import::to_utf8(result.pack).c_str());
    return 0;
}
