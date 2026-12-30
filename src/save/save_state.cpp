#include "save/save_state.hpp"

#include <array>
#include <charconv>
#include <cstdint>
#include <fstream>
#include <iterator>
#include <map>
#include <system_error>
#include <type_traits>
#include <vector>

// Every structure is taken apart with a structured binding that must name all of its members: one
// added to the game stops the build here until it is decided how to save it. The names given to
// the values are the format: they are not to change.
namespace gd::save {
namespace {

// Longer lists than any the game makes are taken as damage.
constexpr std::size_t kMostElements = 4096;
constexpr std::uintmax_t kMostBytes = 1024 * 1024;

class Writer {
public:
    static constexpr bool kReading = false;

    template <typename T> void number(const std::string &name, T &value) {
        text_ += name + '=' + std::to_string(static_cast<long long>(value)) + '\n';
    }
    [[nodiscard]] std::string &text() { return text_; }

private:
    std::string text_;
};

class Reader {
public:
    static constexpr bool kReading = true;

    explicit Reader(std::string_view text) {
        while (!text.empty()) {
            const std::size_t end = text.find('\n');
            std::string_view line = text.substr(0, end);
            text.remove_prefix(end == std::string_view::npos ? text.size() : end + 1);
            const std::size_t equals = line.find('=');
            if (equals != std::string_view::npos) {
                values_.emplace(line.substr(0, equals), line.substr(equals + 1));
            }
        }
    }

    // Leaves the value as it is if the name is not there or does not hold a number.
    template <typename T> void number(const std::string &name, T &value) {
        const auto found = values_.find(name);
        if (found == values_.end()) {
            return;
        }
        const std::string &digits = found->second;
        long long read = 0;
        const auto [end, error] =
            std::from_chars(digits.data(), digits.data() + digits.size(), read);
        if (error == std::errc{} && end == digits.data() + digits.size()) {
            value = static_cast<T>(read);
        }
    }
    [[nodiscard]] std::string_view word(const std::string &name) const {
        const auto found = values_.find(name);
        return found == values_.end() ? std::string_view{} : found->second;
    }

private:
    std::map<std::string, std::string, std::less<>> values_;
};

template <typename Archive, typename T>
void field(Archive &archive, const std::string &name, T &value);
template <typename Archive, typename T>
void field(Archive &archive, const std::string &name, std::optional<T> &value);
template <typename Archive, typename T, std::size_t N>
void field(Archive &archive, const std::string &name, std::array<T, N> &values);
template <typename Archive, typename T>
void field(Archive &archive, const std::string &name, std::vector<T> &values);

template <typename Archive>
void fields(Archive &a, const std::string &p, InputFrame &object) {
    std::uint8_t bits = object.bits();
    a.number(p + "buttons", bits);
    object = InputFrame::from_bits(bits);
}

template <typename Archive> void fields(Archive &a, const std::string &p, game::Clock &object) {
    auto &[frame, random] = object;
    field(a, p + "frame", frame);
    field(a, p + "random", random);
}

template <typename Archive>
void fields(Archive &a, const std::string &p, game::AnimationState &object) {
    auto &[id, pose, delay, frozen, sprite] = object;
    field(a, p + "id", id);
    field(a, p + "pose", pose);
    field(a, p + "delay", delay);
    field(a, p + "frozen", frozen);
    field(a, p + "sprite", sprite);
}

template <typename Archive> void fields(Archive &a, const std::string &p, game::Player &object) {
    auto &[camera, x, y, speed_x, speed_y, timer, safety, blink, attack_timer, water_attack_count,
           stroke_delay, state, previous, facing_left, medium, animation] = object;
    field(a, p + "camera", camera);
    field(a, p + "x", x);
    field(a, p + "y", y);
    field(a, p + "speed_x", speed_x);
    field(a, p + "speed_y", speed_y);
    field(a, p + "timer", timer);
    field(a, p + "safety", safety);
    field(a, p + "blink", blink);
    field(a, p + "attack_timer", attack_timer);
    field(a, p + "water_attack_count", water_attack_count);
    field(a, p + "stroke_delay", stroke_delay);
    field(a, p + "state", state);
    field(a, p + "previous", previous);
    field(a, p + "facing_left", facing_left);
    field(a, p + "medium", medium);
    field(a, p + "animation", animation);
}

template <typename Archive> void fields(Archive &a, const std::string &p, game::Object &object) {
    auto &[type, state, entry, x, y, base_y, center_y, speed_x, speed_y, timer, direction,
           cooldown, ridden, hidden, concealed, unwritten, flags, hit_points, y_fraction, gravity,
           fall_limit, aux, shot, phase, mark, stun, blink, struck, delay, animation] = object;
    field(a, p + "type", type);
    field(a, p + "state", state);
    field(a, p + "entry", entry);
    field(a, p + "x", x);
    field(a, p + "y", y);
    field(a, p + "base_y", base_y);
    field(a, p + "center_y", center_y);
    field(a, p + "speed_x", speed_x);
    field(a, p + "speed_y", speed_y);
    field(a, p + "timer", timer);
    field(a, p + "direction", direction);
    field(a, p + "cooldown", cooldown);
    field(a, p + "ridden", ridden);
    field(a, p + "hidden", hidden);
    field(a, p + "concealed", concealed);
    field(a, p + "unwritten", unwritten);
    field(a, p + "flags", flags);
    field(a, p + "hit_points", hit_points);
    field(a, p + "y_fraction", y_fraction);
    field(a, p + "gravity", gravity);
    field(a, p + "fall_limit", fall_limit);
    field(a, p + "aux", aux);
    field(a, p + "shot", shot);
    field(a, p + "phase", phase);
    field(a, p + "mark", mark);
    field(a, p + "stun", stun);
    field(a, p + "blink", blink);
    field(a, p + "struck", struck);
    field(a, p + "delay", delay);
    field(a, p + "animation", animation);
}

template <typename Archive> void fields(Archive &a, const std::string &p, game::Arm &object) {
    auto &[type, removed, state, x, y, speed_x, speed_y, timer, left, up, drag, lift, flags,
           animation] = object;
    field(a, p + "type", type);
    field(a, p + "removed", removed);
    field(a, p + "state", state);
    field(a, p + "x", x);
    field(a, p + "y", y);
    field(a, p + "speed_x", speed_x);
    field(a, p + "speed_y", speed_y);
    field(a, p + "timer", timer);
    field(a, p + "left", left);
    field(a, p + "up", up);
    field(a, p + "drag", drag);
    field(a, p + "lift", lift);
    field(a, p + "flags", flags);
    field(a, p + "animation", animation);
}

template <typename Archive> void fields(Archive &a, const std::string &p, game::Yoyo &object) {
    auto &[stage, x, y, timer, facing_left, animation] = object;
    field(a, p + "stage", stage);
    field(a, p + "x", x);
    field(a, p + "y", y);
    field(a, p + "timer", timer);
    field(a, p + "facing_left", facing_left);
    field(a, p + "animation", animation);
}

template <typename Archive>
void fields(Archive &a, const std::string &p, game::FallingColumn &object) {
    auto &[entry, timer] = object;
    field(a, p + "entry", entry);
    field(a, p + "timer", timer);
}

// The requests of the last frame's sounds are not kept: they have been heard.
template <typename Archive> void fields(Archive &a, const std::string &p, game::Objects &object) {
    auto &[yoyo, shots, arms, opened, falling, columns_camera, columns_x, columns_speed,
           columns_scroll, columns_figures, crushing, drop_countdown, slots, first, last, camera,
           scroll, scrolled, cursor, rightwards, checked_camera, sounds] = object;
    field(a, p + "yoyo", yoyo);
    field(a, p + "shots", shots);
    field(a, p + "arms", arms);
    field(a, p + "opened", opened);
    field(a, p + "falling", falling);
    field(a, p + "columns_camera", columns_camera);
    field(a, p + "columns_x", columns_x);
    field(a, p + "columns_speed", columns_speed);
    field(a, p + "columns_scroll", columns_scroll);
    field(a, p + "columns_figures", columns_figures);
    field(a, p + "crushing", crushing);
    field(a, p + "drop_countdown", drop_countdown);
    field(a, p + "slots", slots);
    field(a, p + "first", first);
    field(a, p + "last", last);
    field(a, p + "camera", camera);
    field(a, p + "scroll", scroll);
    field(a, p + "scrolled", scrolled);
    field(a, p + "cursor", cursor);
    field(a, p + "rightwards", rightwards);
    field(a, p + "checked_camera", checked_camera);
}

template <typename Archive>
void fields(Archive &a, const std::string &p, game::Inventory &object) {
    auto &[energy, energy_levels, lives, weapon, sub_weapon, keys, max_keys, ammo_1, max_ammo_1,
           ammo_2, max_ammo_2, shoes, slingshot_shots, has_slingshot, has_boomerang, tools,
           equipment, key_holders, bomb_boxes, fire_boxes, locator, rescued, healer_hit,
           lives_had] = object;
    field(a, p + "energy", energy);
    field(a, p + "energy_levels", energy_levels);
    field(a, p + "lives", lives);
    field(a, p + "weapon", weapon);
    field(a, p + "sub_weapon", sub_weapon);
    field(a, p + "keys", keys);
    field(a, p + "max_keys", max_keys);
    field(a, p + "ammo_1", ammo_1);
    field(a, p + "max_ammo_1", max_ammo_1);
    field(a, p + "ammo_2", ammo_2);
    field(a, p + "max_ammo_2", max_ammo_2);
    field(a, p + "shoes", shoes);
    field(a, p + "slingshot_shots", slingshot_shots);
    field(a, p + "has_slingshot", has_slingshot);
    field(a, p + "has_boomerang", has_boomerang);
    field(a, p + "tools", tools);
    field(a, p + "equipment", equipment);
    field(a, p + "key_holders", key_holders);
    field(a, p + "bomb_boxes", bomb_boxes);
    field(a, p + "fire_boxes", fire_boxes);
    field(a, p + "locator", locator);
    field(a, p + "rescued", rescued);
    field(a, p + "healer_hit", healer_hit);
    field(a, p + "lives_had", lives_had);
}

template <typename Archive>
void fields(Archive &a, const std::string &p, game::Progress &object) {
    auto &[prize_countdown, prize_cycle, warned] = object;
    field(a, p + "prize_countdown", prize_countdown);
    field(a, p + "prize_cycle", prize_cycle);
    field(a, p + "warned", warned);
}

template <typename Archive>
void fields(Archive &a, const std::string &p, assets::Cell &object) {
    auto &[offset, value] = object;
    field(a, p + "offset", offset);
    field(a, p + "value", value);
}

template <typename Archive>
void fields(Archive &a, const std::string &p, assets::TwinkleSprite &object) {
    auto &[id, x, y] = object;
    field(a, p + "id", id);
    field(a, p + "x", x);
    field(a, p + "y", y);
}

template <typename Archive>
void fields(Archive &a, const std::string &p, game::Typewriter &object) {
    auto &[page, line, column, wait, silence, done, struck, cells] = object;
    field(a, p + "page", page);
    field(a, p + "line", line);
    field(a, p + "column", column);
    field(a, p + "wait", wait);
    field(a, p + "silence", silence);
    field(a, p + "done", done);
    field(a, p + "struck", struck);
    field(a, p + "cells", cells);
}

template <typename Archive>
void fields(Archive &a, const std::string &p, game::GameOver &object) {
    auto &[stage, typing, password] = object;
    field(a, p + "stage", stage);
    field(a, p + "typing", typing);
    field(a, p + "password", password);
}

template <typename Archive> void fields(Archive &a, const std::string &p, game::Death &object) {
    auto &[stage, timer, over] = object;
    field(a, p + "stage", stage);
    field(a, p + "timer", timer);
    field(a, p + "over", over);
}

template <typename Archive> void fields(Archive &a, const std::string &p, game::Ending &object) {
    auto &[stage, typing, walking, x, y, walk] = object;
    field(a, p + "stage", stage);
    field(a, p + "typing", typing);
    field(a, p + "walking", walking);
    field(a, p + "x", x);
    field(a, p + "y", y);
    field(a, p + "walk", walk);
}

template <typename Archive>
void fields(Archive &a, const std::string &p, game::DoorScene &object) {
    auto &[out, frame, room, x, y, loaded] = object;
    field(a, p + "out", out);
    field(a, p + "frame", frame);
    field(a, p + "room", room);
    field(a, p + "x", x);
    field(a, p + "y", y);
    field(a, p + "loaded", loaded);
}

template <typename Archive> void fields(Archive &a, const std::string &p, game::Pause &object) {
    auto &[row, choice, other_map, sounds, frame, closing, redrawn] = object;
    field(a, p + "row", row);
    field(a, p + "choice", choice);
    field(a, p + "other_map", other_map);
    field(a, p + "frame", frame);
    field(a, p + "closing", closing);
    field(a, p + "redrawn", redrawn);
}

template <typename Archive> void fields(Archive &a, const std::string &p, game::Finale &object) {
    auto &[stage, frame, doors, next, delay, starred, star, star_frames, sprites, bird,
           watcher] = object;
    field(a, p + "stage", stage);
    field(a, p + "frame", frame);
    field(a, p + "doors", doors);
    field(a, p + "next", next);
    field(a, p + "delay", delay);
    field(a, p + "starred", starred);
    field(a, p + "star", star);
    field(a, p + "star_frames", star_frames);
    field(a, p + "sprites", sprites);
    field(a, p + "bird", bird);
    field(a, p + "watcher", watcher);
}

template <typename Archive> void fields(Archive &a, const std::string &p, game::Visit &object) {
    auto &[room, character, mode, asked, frames, changing, command, message, typed, wait,
           has_item, found_again, item, item_sprite, occupant_sprite, flags, locked, lit, secret,
           ladder_spot, ladder, up_open, diving, patch, patch_place, hits, hammer, tool_page,
           tool_slot, cursor_x, cursor_y, finale, tune, sounds] = object;
    field(a, p + "room", room);
    field(a, p + "character", character);
    field(a, p + "mode", mode);
    field(a, p + "asked", asked);
    field(a, p + "frames", frames);
    field(a, p + "changing", changing);
    field(a, p + "command", command);
    field(a, p + "message", message);
    field(a, p + "typed", typed);
    field(a, p + "wait", wait);
    field(a, p + "has_item", has_item);
    field(a, p + "found_again", found_again);
    field(a, p + "item", item);
    field(a, p + "item_sprite", item_sprite);
    field(a, p + "occupant_sprite", occupant_sprite);
    field(a, p + "flags", flags);
    field(a, p + "locked", locked);
    field(a, p + "lit", lit);
    field(a, p + "secret", secret);
    field(a, p + "ladder_spot", ladder_spot);
    field(a, p + "ladder", ladder);
    field(a, p + "up_open", up_open);
    field(a, p + "diving", diving);
    field(a, p + "patch", patch);
    field(a, p + "patch_place", patch_place);
    field(a, p + "hits", hits);
    field(a, p + "hammer", hammer);
    field(a, p + "tool_page", tool_page);
    field(a, p + "tool_slot", tool_slot);
    field(a, p + "cursor_x", cursor_x);
    field(a, p + "cursor_y", cursor_y);
    field(a, p + "finale", finale);
    field(a, p + "tune", tune);
}

// The area is not here: it goes by its layer and number, which do not depend on the pack.
template <typename Archive>
void fields(Archive &a, const std::string &p, game::GameState &object) {
    auto &[player, objects, inventory, progress, clock, area, visit, door, death, ending, pause,
           previous, up_used, frozen, loading, demo, theme, music, intro_played, area_entered,
           sounds, view_width] = object; // The width in sight is the window's: not saved.
    static_cast<void>(view_width);
    field(a, p + "player", player);
    field(a, p + "objects", objects);
    field(a, p + "inventory", inventory);
    field(a, p + "progress", progress);
    field(a, p + "clock", clock);
    field(a, p + "visit", visit);
    field(a, p + "door", door);
    field(a, p + "death", death);
    field(a, p + "ending", ending);
    field(a, p + "pause", pause);
    field(a, p + "previous", previous);
    field(a, p + "up_used", up_used);
    field(a, p + "frozen", frozen);
    field(a, p + "loading", loading);
    field(a, p + "demo", demo);
    field(a, p + "theme", theme);
    field(a, p + "music", music);
    field(a, p + "intro_played", intro_played);
    field(a, p + "area_entered", area_entered);
}

template <typename Archive, typename T>
void field(Archive &archive, const std::string &name, T &value) {
    if constexpr (std::is_enum_v<T>) {
        auto number = static_cast<std::underlying_type_t<T>>(value);
        archive.number(name, number);
        value = static_cast<T>(number);
    } else if constexpr (std::is_integral_v<T>) {
        archive.number(name, value);
    } else {
        fields(archive, name + '.', value);
    }
}

template <typename Archive, typename T>
void field(Archive &archive, const std::string &name, std::optional<T> &value) {
    bool present = value.has_value();
    archive.number(name, present);
    if (!present) {
        value.reset();
        return;
    }
    if (!value) {
        value.emplace();
    }
    field(archive, name + ".it", *value);
}

template <typename Archive, typename T, std::size_t N>
void field(Archive &archive, const std::string &name, std::array<T, N> &values) {
    for (std::size_t i = 0; i < N; ++i) {
        field(archive, name + '.' + std::to_string(i), values[i]);
    }
}

template <typename Archive, typename T>
void field(Archive &archive, const std::string &name, std::vector<T> &values) {
    std::size_t size = values.size();
    archive.number(name + ".size", size);
    if constexpr (Archive::kReading) {
        values.resize(size <= kMostElements ? size : 0);
    }
    for (std::size_t i = 0; i < values.size(); ++i) {
        field(archive, name + '.' + std::to_string(i), values[i]);
    }
}

// FNV-1a: enough to tell a text that was cut or changed.
std::string checksum(std::string_view text) {
    std::uint64_t hash = 0xCBF29CE484222325ULL;
    for (const char character : text) {
        hash = (hash ^ static_cast<unsigned char>(character)) * 0x100000001B3ULL;
    }
    return std::to_string(hash);
}

std::string to_hex(const assets::SourceHash &hash) {
    constexpr const char *kDigits = "0123456789abcdef";
    std::string text;
    for (const std::uint8_t byte : hash) {
        text += kDigits[byte >> 4];
        text += kDigits[byte & 0x0F];
    }
    return text;
}

// An area's place in the pack, by its layer and number.
std::optional<std::size_t> find_area(const assets::AssetPack &pack, int layer, int index) {
    for (std::size_t i = 0; i < pack.areas.size(); ++i) {
        if (pack.areas[i].layer == layer && pack.areas[i].index == index) {
            return i;
        }
    }
    return std::nullopt;
}

template <typename Archive>
void places(Archive &archive, int &layer, int &index, int &start_layer, int &start_index,
            std::size_t &screen) {
    field(archive, "area.layer", layer);
    field(archive, "area.index", index);
    field(archive, "start.layer", start_layer);
    field(archive, "start.index", start_index);
    field(archive, "start.screen", screen);
}

} // namespace

std::string write(const Snapshot &snapshot, const assets::AssetPack &pack) {
    Snapshot copy = snapshot; // The archive takes its values by reference.
    const assets::Area &area = pack.areas.at(copy.game.area);
    const assets::Area &start = pack.areas.at(copy.start_area);
    int layer = area.layer;
    int index = area.index;
    int start_layer = start.layer;
    int start_index = start.index;

    Writer writer;
    writer.text() = "goondocks-save=" + std::to_string(kFormatVersion) + "\nrom=" +
                    to_hex(pack.source_hash) + '\n';
    places(writer, layer, index, start_layer, start_index, copy.screen);
    field(writer, "game", copy.game);
    field(writer, "leaving", copy.leaving);
    return writer.text() + "check=" + checksum(writer.text()) + '\n';
}

ReadResult read(std::string_view text, const assets::AssetPack &pack) {
    const auto refuse = [](std::string why) { return ReadResult{std::nullopt, std::move(why)}; };
    const std::size_t end = text.rfind("check=");
    if (!text.starts_with("goondocks-save=") || end == std::string_view::npos) {
        return refuse("not a GoonDocks save");
    }
    Reader reader(text);
    if (reader.word("check") != checksum(text.substr(0, end))) {
        return refuse("the save is damaged");
    }
    int version = 0;
    reader.number("goondocks-save", version);
    if (version > kFormatVersion) {
        return refuse("the save is from a newer GoonDocks");
    }
    if (reader.word("rom") != to_hex(pack.source_hash)) {
        return refuse("the save is of another cartridge");
    }

    Snapshot snapshot;
    int layer = -1;
    int index = -1;
    int start_layer = -1;
    int start_index = -1;
    places(reader, layer, index, start_layer, start_index, snapshot.screen);
    const auto area = find_area(pack, layer, index);
    const auto start = find_area(pack, start_layer, start_index);
    if (!area || !start || snapshot.screen >= pack.areas[*start].screens.size()) {
        return refuse("the save names a place that does not exist");
    }
    field(reader, "game", snapshot.game);
    field(reader, "leaving", snapshot.leaving);
    snapshot.game.area = *area;
    snapshot.start_area = *start;
    return {std::move(snapshot), {}};
}

bool write_file(const std::filesystem::path &path, std::string_view text) {
    std::filesystem::path temporary = path;
    temporary += ".tmp";
    std::filesystem::path backup = path;
    backup += ".bak";
    std::error_code error;
    std::filesystem::create_directories(path.parent_path(), error);
    {
        std::ofstream file(temporary, std::ios::binary | std::ios::trunc);
        file.write(text.data(), static_cast<std::streamsize>(text.size()));
        if (!file.flush()) {
            std::filesystem::remove(temporary, error);
            return false;
        }
    }
    if (std::filesystem::exists(path, error)) {
        std::filesystem::rename(path, backup, error);
    }
    std::filesystem::rename(temporary, path, error);
    return !error;
}

std::optional<std::string> read_file(const std::filesystem::path &path) {
    std::error_code error;
    const auto size = std::filesystem::file_size(path, error);
    if (error || size > kMostBytes) {
        return std::nullopt;
    }
    std::ifstream file(path, std::ios::binary);
    std::string text(std::istreambuf_iterator<char>(file), {});
    return file.bad() ? std::nullopt : std::optional(std::move(text));
}

} // namespace gd::save
