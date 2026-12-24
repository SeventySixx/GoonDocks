// Plays the buttons of a traced game of the original beside its trace, through loads, rooms and
// menus, and says where the two part. Made for the games of tools/emu/explore.py.
//
//   gd_lockstep PACK --jobs     lists the places a game can be started from
//   gd_lockstep PACK DIR        compares DIR/player.csv and DIR/game.csv
//
// The port starts from the first frame of play, with what the trace says the player carries, and
// is put back where the original is after each break (a load, a room, a death) if they parted.
// The frame counter is the original's. DIR/port.raw and DIR/port.idx get the port's pictures of
// the frames around every 32nd, DIR/port_sounds.txt what it asked to be heard.
#include "app/play_session.hpp"
#include "game/objects.hpp"
#include "game/world.hpp"

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

namespace {

using Row = std::map<std::string, long>;
constexpr long kFallen = 0xF000; // Rows from here on are below the screen.

constexpr long kShotEvery = 32;
constexpr std::size_t kSettled = 4; // Frames in a room before it is held to be shown.
constexpr int kStartLives = 9; // What tools/emu/probes/explore.lua gives.

std::vector<Row> read_csv(const std::string &path) {
    std::ifstream in(path);
    std::string line;
    std::getline(in, line);
    std::vector<std::string> names;
    std::stringstream header(line);
    for (std::string name; std::getline(header, name, ',');) {
        names.push_back(name);
    }
    std::vector<Row> rows;
    while (std::getline(in, line)) {
        std::stringstream values(line);
        Row row;
        for (const std::string &name : names) {
            std::string value;
            std::getline(values, value, ',');
            row[name] = std::atol(value.c_str());
        }
        rows.push_back(std::move(row));
    }
    return rows;
}

// Every screen of every area where one can stand, and every door.
void list_jobs(const gd::assets::AssetPack &pack) {
    for (const gd::assets::Area &area : pack.areas) {
        for (std::size_t screen = 0; screen < area.screens.size(); ++screen) {
            const gd::game::Player player = gd::spawn_player(pack, area, screen);
            const int column = (player.camera + player.x) / gd::game::kSubpixels;
            std::printf("area %d %d %d %d -1\n", area.layer, area.index, column / 16 * 16,
                        player.y / gd::game::kSubpixels);
        }
    }
    for (const gd::assets::Door &door : pack.interiors.doors) {
        std::printf("door %d %d %d %d %d\n", door.layer, door.area, (door.x + 19) / 16 * 16,
                    door.y + 16, door.room);
    }
}

gd::InputFrame buttons(long held) {
    constexpr std::pair<int, gd::Button> kBits[] = {
        {0x80, gd::Button::A},    {0x40, gd::Button::B},      {0x20, gd::Button::Select},
        {0x10, gd::Button::Start}, {0x08, gd::Button::Up},    {0x04, gd::Button::Down},
        {0x02, gd::Button::Left}, {0x01, gd::Button::Right}};
    gd::InputFrame input;
    for (const auto &[bit, button] : kBits) {
        if ((held & bit) != 0) {
            input.press(button);
        }
    }
    return input;
}

// Puts the port where the original is, between two frames of play.
bool take_up(gd::game::GameState &state, const gd::assets::AssetPack &pack, Row &row) {
    bool found = false;
    for (std::size_t i = 0; i < pack.areas.size(); ++i) {
        if (pack.areas[i].layer == row["layer"] && pack.areas[i].index == row["area"]) {
            state.area = i;
            found = true;
        }
    }
    if (!found) {
        return false;
    }
    state.visit.reset();
    state.door.reset();
    state.death.reset();
    state.pause.reset();
    state.ending.reset();
    state.frozen = false;
    state.loading = 0;
    state.theme = -1;
    state.intro_played = true;
    gd::game::Inventory &inventory = state.inventory;
    inventory.energy = static_cast<int>(row["health"]);
    inventory.energy_levels = static_cast<int>(row["levels"]);
    inventory.weapon = static_cast<int>(row["weapon"]);
    inventory.sub_weapon = static_cast<int>(row["subweapon"]);
    inventory.keys = static_cast<int>(row["keys"]);
    inventory.max_keys = static_cast<int>(row["maxkeys"]);
    inventory.ammo_1 = static_cast<int>(row["ammo1"]);
    inventory.max_ammo_1 = static_cast<int>(row["max1"]);
    inventory.ammo_2 = static_cast<int>(row["ammo2"]);
    inventory.max_ammo_2 = static_cast<int>(row["max2"]);
    inventory.shoes = static_cast<int>(row["speed"]);
    inventory.slingshot_shots = static_cast<int>(row["uses"]);
    inventory.has_slingshot = (row["items"] & 2) != 0;
    inventory.has_boomerang = (row["items"] & 4) != 0;
    inventory.equipment = static_cast<std::uint8_t>(row["gear"]);
    state.progress.prize_countdown = static_cast<int>(row["prize"]);
    state.progress.prize_cycle = static_cast<int>(row["cycle"]);
    state.player = {}; // Standing still, as after a load.
    state.player.facing_left = row["facing"] != 0;
    // Only the suit's spear sets this count: it runs on from whatever it was.
    state.player.water_attack_count = static_cast<std::uint8_t>(row["swing"]);
    if (row["state"] == 7) { // On a ladder, as when an area is entered by one.
        state.player.state = gd::game::PlayerState::Climbing;
    }
    state.player.camera = static_cast<int>(row["camera"]);
    state.player.x = static_cast<int>(row["x"]);
    state.player.y = static_cast<int>(row["y"]);
    state.player.medium = gd::game::medium_at(pack.areas[state.area],
                                              state.player.camera / gd::game::kSubpixels);
    // In water, an area entered through a gap begins with the player waiting to come out.
    if (state.player.medium == gd::game::Medium::Water && row["state"] == 8) {
        state.player.state = gd::game::PlayerState::Loading;
        state.player.timer = 14;
        state.player.speed_y = static_cast<std::int16_t>(row["vy"]);
    }
    state.clock.frame = static_cast<std::uint8_t>(row["clock"]);
    state.clock.random = static_cast<std::uint8_t>(row["rnd"]);
    // The area as just loaded: the original's first update of it is the next frame's.
    state.objects = gd::game::load_objects(pack.areas[state.area], state.player.camera, state.clock);
    state.area_entered = true;
    // The falling columns of the caves go on from where they were.
    for (std::size_t column = 0; column < state.objects.falling.size(); ++column) {
        const std::string which = std::to_string(column);
        state.objects.falling[column] = {static_cast<int>(row["fentry" + which]),
                                         static_cast<int>(row["ftimer" + which])};
    }
    state.objects.crushing = row["hazard"] != 0;
    state.objects.columns_camera = static_cast<int>(row["camera"]);
    state.objects.columns_x = static_cast<int>(row["x"]);
    // A bobbing platform goes on with the fraction of the row its slot last had.
    for (std::size_t slot = gd::game::kFirstPlatformSlot;
         slot < gd::game::kFirstPlatformSlot + gd::game::kPlatformSlots; ++slot) {
        state.objects.slots[slot].base_y =
            static_cast<int>(row["s" + std::to_string(slot) + "base"]);
    }
    // How long each slot waits was drawn when the original loaded, frames ago; and the hit
    // points of a slot stay from whoever held it before, until the next one has appeared.
    for (std::size_t slot = gd::game::kFirstDwellerSlot; slot < gd::game::kSlots; ++slot) {
        const std::string key = "e" + std::to_string(slot);
        state.objects.slots[slot].delay = static_cast<int>(row[key + "delay"]);
        state.objects.slots[slot].hit_points = static_cast<int>(row[key + "hp"]);
        state.objects.slots[slot].y_fraction = static_cast<int>(row[key + "yfrac"]);
        const auto word = [&](const char *high, const char *low) {
            return static_cast<int>(
                static_cast<std::int16_t>(row[key + high] * 256 + row[key + low]));
        };
        state.objects.slots[slot].speed_x = word("sxh", "sxl");
        state.objects.slots[slot].speed_y = word("syh", "syl");
        state.objects.slots[slot].direction = static_cast<int>(row[key + "dir"]);
    }
    return true;
}

int compare(const gd::assets::AssetPack &pack, const std::string &directory) {
    std::vector<Row> rows = read_csv(directory + "/player.csv");
    std::vector<Row> game = read_csv(directory + "/game.csv");
    const std::size_t count = std::min(rows.size(), game.size());
    // The program's state is $00; the game's, within it, $1C (the trace's "mode").
    const auto playing = [&](std::size_t i) { return game[i]["mode"] == 5 && rows[i]["mode"] == 3; };
    const auto inside = [&](std::size_t i) { return game[i]["mode"] == 5 && rows[i]["mode"] == 5; };

    std::size_t start = 0;
    while (start < count && !playing(start)) {
        ++start;
    }
    gd::PlaySession session(pack);
    gd::game::GameState &state = session.state();
    if (start == count || !take_up(state, pack, rows[start])) {
        std::printf("no play in the trace\n");
        return 2;
    }
    state.inventory.tools = 0xFF;
    state.inventory.lives = kStartLives;
    state.previous = buttons(rows[start]["held"]);

    std::ofstream pictures(directory + "/port.raw", std::ios::binary);
    std::ofstream index(directory + "/port.idx");
    std::ofstream heard(directory + "/port_sounds.txt");
    bool parted = false;
    int differences = 0;
    std::size_t compared = 0;
    for (std::size_t i = start + 1; i < count; ++i) {
        Row &row = rows[i];
        // When the original runs out of time it skips an update, and its frame counter stands.
        if (playing(i) && playing(i - 1) && row["clock"] == rows[i - 1]["clock"]) {
            continue;
        }
        // The counters the logic of this frame is to see: the step adds one to the frame, and
        // the frame and one to the random number.
        state.clock.frame = static_cast<std::uint8_t>(row["clock"] - 1);
        state.clock.random = static_cast<std::uint8_t>(row["rnd"] - row["clock"] - 1);
        session.step(buttons(row["held"]));
        const long frame = static_cast<long>(row["frame"]);
        for (const auto &request : state.sounds.requests) {
            heard << frame << ' ' << static_cast<int>(request.id) << '\n';
        }
        if ((frame + 2) % kShotEvery <= 2) {
            const auto picture = session.image();
            pictures.write(reinterpret_cast<const char *>(picture.data()),
                           static_cast<std::streamsize>(picture.size()));
            index << frame << '\n';
        }
        // Loads, rooms and deaths are not the same length to the frame: after one, the port is
        // put where the original is.
        if (playing(i) && !playing(i - 1)) {
            const int lives = state.inventory.lives;
            const std::uint8_t tools = state.inventory.tools;
            parted = !take_up(state, pack, row);
            state.inventory.lives = lives;
            state.inventory.tools = tools;
            state.previous = buttons(row["held"]);
            continue;
        }
        if (parted || !(playing(i) || inside(i))) {
            continue;
        }
        const gd::assets::Area &area = pack.areas[state.area];
        const gd::game::Player &player = state.player;
        if (const char *dump = std::getenv("DUMP"); dump != nullptr && frame >= std::atol(dump) &&
                                                    frame < std::atol(dump) + 8) {
            std::printf("frame %ld player ours %d %d %d original %ld %ld %ld\n", frame,
                        player.x, player.y, state.inventory.energy, row["x"], row["y"],
                        row["health"]);
            std::printf("  state ours %d vy %d vx %d original %ld vy %ld vx %ld held %ld\n",
                        static_cast<int>(player.state), player.speed_y & 0xFFFF,
                        player.speed_x & 0xFFFF, row["state"], row["vy"], row["vx"], row["held"]);
            for (std::size_t slot = 5; slot < 16; ++slot) {
                const gd::game::Object &object = state.objects.slots[slot];
                const std::string key = (slot < 8 ? "s" : "e") + std::to_string(slot);
                if (static_cast<int>(object.type) != 0 || row[key + "type"] != 0) {
                    std::printf("  slot %zu ours type %d x %d y %d; original type %ld x %ld y %ld\n",
                                slot, static_cast<int>(object.type), object.x, object.y,
                                row[key + "type"], row[key + "x"], row[key + "y"]);
                }
            }
        }
        // A row the next one repeats was taken before the original had finished the frame.
        if (playing(i) && i + 1 < count && rows[i + 1]["clock"] == row["clock"]) {
            continue;
        }
        // Where the slots first hold something else.
        if (std::getenv("SLOTS") != nullptr && !parted && !state.death && playing(i) &&
            playing(i - 1)) {
            for (std::size_t slot = 5; slot < 16; ++slot) {
                const gd::game::Object &object = state.objects.slots[slot];
                const std::string key = (slot < 8 ? "s" : "e") + std::to_string(slot);
                const int type = static_cast<int>(object.type);
                // The original sets bit 7 of the type while what it holds flashes from a hit.
                if (type != (row[key + "type"] & 0x7F) ||
                    // An enemy that has just appeared gets its hit points on its first update.
                    (slot >= 8 && type != 0 && type != 64 &&
                     rows[i - 2][key + "type"] == row[key + "type"] &&
                     object.hit_points != row[key + "hp"]) ||
                    (type != 0 && ((object.x & 0xFFFF) != (row[key + "x"] & 0xFFFF) ||
                                   object.y != row[key + "y"]))) {
                    std::printf("slots %ld slot %zu ours %d %d %d original %ld %ld %ld hp %d %ld\n",
                                frame, slot, type, object.x, object.y, row[key + "type"],
                                row[key + "x"], row[key + "y"], object.hit_points,
                                slot >= 8 ? row[key + "hp"] : 0L);
                    parted = true;
                }
            }
        }
        std::string what;
        if (playing(i) && playing(i - 1)) {
            ++compared;
            if (area.layer != row["layer"] || area.index != row["area"]) {
                what = "area";
            } else if (player.camera != row["camera"] || player.x != row["x"] ||
                       // Fallen out of the screen, its row is not to be seen.
                       (player.y != row["y"] && (player.y < kFallen || row["y"] < kFallen))) {
                what = "place";
            } else if (state.inventory.energy != row["health"]) {
                what = "energy";
            } else if (state.inventory.keys != row["keys"]) {
                what = "keys";
            } else if (state.visit) {
                what = "not playing";
            }
        } else if (i >= kSettled && inside(i) && inside(i - kSettled)) {
            ++compared;
            if (!state.visit && !state.door) {
                what = "not in the room";
            } else if (state.inventory.energy != row["health"]) {
                what = "energy";
            } else if (state.inventory.keys != row["keys"]) {
                what = "keys";
            }
        }
        if (!what.empty()) {
            std::printf("differs at frame %ld (%s): ours %d:%d camera %d x %d y %d energy %d keys %d"
                        "; original %ld:%ld camera %ld x %ld y %ld energy %ld keys %ld, sub %ld\n",
                        frame, what.c_str(), area.layer, area.index, player.camera, player.x,
                        player.y, state.inventory.energy, state.inventory.keys, row["layer"],
                        row["area"], row["camera"], row["x"], row["y"], row["health"],
                        row["keys"], row["mode"]);
            ++differences;
            parted = true;
        }
    }
    std::printf("%zu frames compared, %d differences\n", compared, differences);
    return differences == 0 ? 0 : 1;
}

} // namespace

int main(int argc, char **argv) {
    if (argc != 3) {
        std::fprintf(stderr, "usage: gd_lockstep ASSET_PACK --jobs|DIRECTORY\n");
        return 2;
    }
    std::ifstream file(argv[1], std::ios::binary);
    const std::vector<std::uint8_t> data(std::istreambuf_iterator<char>(file), {});
    const auto loaded = gd::assets::deserialize(data);
    if (!loaded.pack) {
        std::fprintf(stderr, "cannot read %s\n", argv[1]);
        return 2;
    }
    if (std::string(argv[2]) == "--jobs") {
        list_jobs(*loaded.pack);
        return 0;
    }
    return compare(*loaded.pack, argv[2]);
}
