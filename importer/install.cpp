#include "install.hpp"

#include "rom.hpp"

#include <fstream>

namespace gd::import {
namespace {

namespace fs = std::filesystem;

// Large enough for any dump of the supported cartridge; avoids reading unrelated huge files.
constexpr std::uintmax_t kMaxRomFileSize = 1024 * 1024;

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

InstallResult fail(std::string message) {
    InstallResult result;
    result.error = std::move(message);
    return result;
}

InstallResult refuse(std::string message) {
    InstallResult result = fail(std::move(message));
    result.rom_refused = true;
    return result;
}

} // namespace

fs::path from_utf8(std::string_view text) {
    return fs::path(std::u8string(text.begin(), text.end()));
}

std::string to_utf8(const fs::path &path) {
    const std::u8string text = path.u8string();
    return {text.begin(), text.end()};
}

InstallResult install(const fs::path &rom_path, const fs::path &directory,
                      const Progress &progress) {
    const auto tell = [&progress](std::string_view what) {
        if (progress) {
            progress(what);
        }
    };
    tell("Reading the cartridge");
    const auto file = read_file(rom_path);
    if (!file) {
        return refuse("cannot read " + to_utf8(rom_path));
    }
    const RomResult rom = identify_rom(*file);
    if (!rom.rom) {
        return refuse(rom.error);
    }
    const ConvertResult converted = convert(*rom.rom, progress);
    if (!converted.pack) {
        return fail(converted.error);
    }
    tell("Saving the game files");
    std::error_code error;
    fs::create_directories(directory, error);
    InstallResult result;
    result.pack = directory / assets::kPackFileName;
    if (!write_file(result.pack, assets::serialize(*converted.pack))) {
        return fail("cannot write " + to_utf8(result.pack));
    }
    result.summary = std::to_string(converted.pack->graphics_sets.size()) + " graphics sets, " +
                     std::to_string(converted.pack->palettes.size()) + " palettes and " +
                     std::to_string(converted.pack->areas.size()) + " areas";
    return result;
}

} // namespace gd::import
