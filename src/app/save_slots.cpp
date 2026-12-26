#include "app/save_slots.hpp"

#include "app/play_session.hpp"
#include "config/settings.hpp"
#include "save/save_state.hpp"

#include <SDL3/SDL.h>

#include <cstdio>

namespace gd {
namespace {

std::string to_utf8(const std::filesystem::path &path) {
    const std::u8string text = path.u8string();
    return {text.begin(), text.end()};
}

} // namespace

std::string slot_name(int slot) {
    return slot == kAutoSlot ? "Autosave" : "Slot " + std::to_string(slot);
}

std::filesystem::path slot_file(const std::filesystem::path &directory, int slot) {
    return directory /
           (slot == kAutoSlot ? std::string("autosave.sav") : "save" + std::to_string(slot) + ".sav");
}

std::string save_game(const std::filesystem::path &path, const Program &session,
                      const assets::AssetPack &pack, int slot) {
    const std::string name = slot_name(slot);
    const auto snapshot = session.snapshot();
    if (!snapshot) {
        return "No game to save";
    }
    if (!save::write_file(path, save::write(*snapshot, pack))) {
        std::fprintf(stderr, "Cannot write %s\n", to_utf8(path).c_str());
        return name + ": cannot save";
    }
    return name + " saved";
}

std::string load_game(const std::filesystem::path &path, Program &session,
                      const assets::AssetPack &pack, int slot, bool &loaded) {
    const std::string name = slot_name(slot);
    loaded = false;
    const auto text = save::read_file(path);
    if (!text) {
        return name + " is empty";
    }
    const save::ReadResult read = save::read(*text, pack);
    if (!read.snapshot) {
        std::fprintf(stderr, "Cannot load %s: %s\n", to_utf8(path).c_str(), read.error.c_str());
        return name + ": cannot load"; // Why is said on the error output.
    }
    session.restore(*read.snapshot);
    loaded = true;
    return name + " loaded";
}

std::optional<SavePreview> preview_save(std::string_view text, const assets::AssetPack &pack) {
    save::ReadResult read = save::read(text, pack);
    if (!read.snapshot) {
        return std::nullopt;
    }
    read.snapshot->game.loading = 0; // The dark of a load would show nothing.
    PlaySession session(pack);
    session.restore(*read.snapshot);
    const assets::Area &area = pack.areas[read.snapshot->game.area];
    // The areas have no names: layer and number.
    std::string place = "Area " + std::to_string(area.layer) + "-" + std::to_string(area.index);
    return SavePreview{session.image(), std::move(place)};
}

std::string written_at(const std::filesystem::path &path) {
    SDL_PathInfo info{};
    SDL_DateTime when{};
    if (!SDL_GetPathInfo(to_utf8(path).c_str(), &info) ||
        !SDL_TimeToDateTime(info.modify_time, &when, true)) {
        return {};
    }
    char text[40];
    std::snprintf(text, sizeof text, "%04d-%02d-%02d %02d:%02d", when.year, when.month, when.day,
                  when.hour, when.minute);
    return text;
}

} // namespace gd
