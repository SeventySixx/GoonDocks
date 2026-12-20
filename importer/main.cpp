// goondocks-import ROM [--output DIR]: converts the user's ROM into the game's asset pack.
#include "config/asset_location.hpp"
#include "convert.hpp"
#include "platform/sdl_handles.hpp"
#include "rom.hpp"

#include <SDL3/SDL_main.h>

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string_view>

namespace {

namespace fs = std::filesystem;

// Large enough for any dump of the supported cartridge; avoids reading unrelated huge files.
constexpr std::uintmax_t kMaxRomFileSize = 1024 * 1024;

// SDL provides arguments and paths as UTF-8 on every platform.
fs::path from_utf8(std::string_view text) {
    return fs::path(std::u8string(text.begin(), text.end()));
}

std::string to_utf8(const fs::path &path) {
    const std::u8string text = path.u8string();
    return {text.begin(), text.end()};
}

int fail(const std::string &message) {
    std::fprintf(stderr, "Error: %s\n", message.c_str());
    return 1;
}

std::optional<std::vector<std::uint8_t>> read_file(const fs::path &path) {
    std::error_code error;
    const auto size = fs::file_size(path, error);
    if (error || size > kMaxRomFileSize) {
        return std::nullopt;
    }
    std::vector<std::uint8_t> data(static_cast<std::size_t>(size));
    std::ifstream file(path, std::ios::binary);
    file.read(reinterpret_cast<char *>(data.data()), static_cast<std::streamsize>(data.size()));
    if (!file) {
        return std::nullopt;
    }
    return data;
}

// Writes through a temporary file so that a failure never leaves a partial pack behind.
bool write_file(const fs::path &path, const std::vector<std::uint8_t> &data) {
    fs::path temporary = path;
    temporary += ".tmp";
    std::error_code error;
    {
        std::ofstream file(temporary, std::ios::binary | std::ios::trunc);
        file.write(reinterpret_cast<const char *>(data.data()),
                   static_cast<std::streamsize>(data.size()));
        if (!file.flush()) {
            fs::remove(temporary, error);
            return false;
        }
    }
    fs::rename(temporary, path, error);
    if (error) {
        fs::remove(temporary, error);
        return false;
    }
    return true;
}

} // namespace

int main(int argc, char *argv[]) {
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

    const auto file = read_file(*rom_path);
    if (!file) {
        return fail("cannot read " + to_utf8(*rom_path));
    }
    const gd::import::RomResult rom = gd::import::identify_rom(*file);
    if (!rom.rom) {
        return fail(rom.error);
    }
    const gd::import::ConvertResult converted = gd::import::convert(*rom.rom);
    if (!converted.pack) {
        return fail(converted.error);
    }

    const char *base = SDL_GetBasePath();
    const std::unique_ptr<char, decltype(&SDL_free)> user(SDL_GetPrefPath("", "GoonDocks"),
                                                          &SDL_free);
    if (!requested_output && (base == nullptr || !user)) {
        return fail("cannot determine where to write; use --output");
    }
    const fs::path directory = gd::choose_output_directory(
        requested_output, from_utf8(base ? base : ""), from_utf8(user ? user.get() : ""));
    std::error_code error;
    fs::create_directories(directory, error);
    const fs::path target = directory / gd::assets::kPackFileName;
    if (!write_file(target, gd::assets::serialize(*converted.pack))) {
        return fail("cannot write " + to_utf8(target));
    }
    std::printf("Imported %zu graphics sets, %zu palettes and %zu areas into %s\n",
                converted.pack->graphics_sets.size(), converted.pack->palettes.size(),
                converted.pack->areas.size(), to_utf8(target).c_str());
    return 0;
}
