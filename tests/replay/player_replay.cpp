// Replays traces of the original (tools/emu/probes/player_trace.lua) on the game's player
// movement and moving platforms and requires camera, position, state, speed in the air, sprite and
// facing of the player, his energy, and type, position and sprite of each platform, to match
// exactly. Enemies do not act yet: only their appearance is compared, one frame at a time.
//
//   gd_replay ASSET_PACK TRACE.csv...
//
// Frames where the original does something not implemented (loading, items, attacks, healing,
// dying) are skipped; comparison restarts when the player stands still again. Climbing into another
// area is followed: the original's loading frames are skipped.
#include "assets/asset_pack.hpp"
#include "game/damage.hpp"
#include "game/player.hpp"
#include "game/world.hpp"

#include <algorithm>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <map>
#include <optional>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace {

using gd::game::Medium;
using gd::game::Object;
using gd::game::Objects;
using gd::game::ObjectType;
using gd::game::Player;
using gd::game::PlayerState;

using Row = std::map<std::string, long>;

constexpr long kPlayingMode = 3; // The original's game state while a room is being played.

// The original's numbers for the states the game implements.
constexpr std::pair<long, PlayerState> kStates[]{
    {0, PlayerState::Standing},  {1, PlayerState::Walking},       {2, PlayerState::Jumping},
    {3, PlayerState::Crouching}, {5, PlayerState::Falling},       {6, PlayerState::Hurt},
    {7, PlayerState::Climbing},  {8, PlayerState::LeavingLadder}, {9, PlayerState::EnteringLadder},
};

constexpr std::pair<long, PlayerState> kWaterStates[]{
    {0, PlayerState::Standing}, {1, PlayerState::Walking}, {2, PlayerState::Swimming},
    {5, PlayerState::Sinking},  {7, PlayerState::Diving},  {8, PlayerState::Loading},
    {9, PlayerState::Emerging},
};

constexpr long kWater = 2; // The original's number for moving in water.

std::optional<PlayerState> state_of(long number, long medium) {
    if (medium == kWater) {
        for (const auto &[original, state] : kWaterStates) {
            if (original == number) {
                return state;
            }
        }
        return std::nullopt;
    }
    for (const auto &[original, state] : kStates) {
        if (original == number) {
            return state;
        }
    }
    return std::nullopt;
}

gd::InputFrame input_of(long bits) {
    using gd::Button;
    // Bit order of the original's controller byte.
    constexpr Button kOrder[]{Button::Right, Button::Left,   Button::Down, Button::Up,
                              Button::Start, Button::Select, Button::B,    Button::A};
    gd::InputFrame input;
    for (int bit = 0; bit < gd::kButtonCount; ++bit) {
        if ((bits >> bit & 1) != 0) {
            input.press(kOrder[bit]);
        }
    }
    return input;
}

std::vector<std::string> split(const std::string &line) {
    std::vector<std::string> fields;
    std::istringstream stream(line);
    for (std::string field; std::getline(stream, field, ',');) {
        if (!field.empty() && field.back() == '\r') {
            field.pop_back();
        }
        fields.push_back(field);
    }
    return fields;
}

// Empty when the file is missing or malformed.
std::vector<Row> read_trace(const char *path) {
    std::ifstream file(path);
    std::string line;
    std::getline(file, line);
    const std::vector<std::string> names = split(line);
    std::vector<Row> rows;
    while (std::getline(file, line)) {
        const std::vector<std::string> values = split(line);
        if (values.size() != names.size()) {
            return {};
        }
        Row row;
        for (std::size_t i = 0; i < names.size(); ++i) {
            row[names[i]] = std::stol(values[i]);
        }
        rows.push_back(std::move(row));
    }
    return rows;
}

int signed_speed(long value) {
    return static_cast<int>(value >= 0x8000 ? value - 0x10000 : value);
}

const gd::assets::Area *find_area(const gd::assets::AssetPack &pack, long layer, long index) {
    const auto found = std::find_if(pack.areas.begin(), pack.areas.end(), [=](const auto &area) {
        return area.layer == layer && area.index == index;
    });
    return found == pack.areas.end() ? nullptr : &*found;
}

bool comparable(const Row &row) {
    constexpr long kAttackButton = 0x40;
    // A dive goes past the rows that are otherwise playable.
    const bool in_rows = row.at("slip") == kWater ? row.at("y") < 0xE000 || row.at("state") >= 7
                                                  : row.at("y") >= 0x2800 && row.at("y") < 0xD500;
    return state_of(row.at("state"), row.at("slip")) && (row.at("pressed") & kAttackButton) == 0 &&
           row.at("mode") == kPlayingMode && row.at("speed") == 0 && row.at("x") >= 0x1000 &&
           in_rows;
}

// The column on screen of a slot; the flag says it is a screen away.
int object_column(long x, long flags) {
    const int low = static_cast<int>(x >> 8);
    return (flags & 1) == 0 ? low : low >= 128 ? low - 256 : low + 256;
}

std::string slot_field(std::size_t slot, const char *name) {
    return "s" + std::to_string(slot) + name;
}

gd::game::Clock clock_of(const Row &row) {
    return {static_cast<std::uint8_t>(row.at("clock")),
            static_cast<std::uint8_t>(row.at("random"))};
}

// The enemy slots and the reading of their lists, as they were at the end of a frame.
void load_enemies(Objects &objects, const Row &row) {
    for (std::size_t i = gd::game::kFirstDwellerSlot; i < gd::game::kSlots; ++i) {
        const auto at = [&](const char *name) {
            return static_cast<int>(row.at("e" + std::to_string(i) + name));
        };
        const long x = at("x");
        const int type = at("type") & 0x7F;
        objects.slots[i] =
            Object{.type = static_cast<ObjectType>(type),
                   .x = object_column(x, at("flags")) * 256 + static_cast<int>(x & 0xFF),
                   .y = at("y"),
                   // Bit 7 of the position\'s flags hides the enemy.
                   .flags = static_cast<std::uint8_t>((at("flags") & 0x80) != 0 ? 0 : at("kind")),
                   .delay = static_cast<std::int8_t>(at("delay"))};
    }
    objects.scrolled = static_cast<std::int8_t>(row.at("scrolled"));
    objects.cursor = static_cast<int>(row.at("cursor") & 0x7F);
    objects.rightwards = (row.at("cursor") & 0x80) != 0;
    objects.checked_camera = static_cast<int>(row.at("checked"));
}

struct Appearances {
    std::size_t seen = 0;
    std::size_t wrong = 0;
};

// Replays one frame of the enemy slots from the original's state and compares which slots fill up.
void compare_appearances(const gd::assets::AssetPack &pack, const gd::assets::Area &area,
                         const Row &previous, const Row &row, const char *path,
                         Appearances &result) {
    Objects objects;
    objects.camera = static_cast<int>(previous.at("camera")) / gd::game::kSubpixels;
    load_enemies(objects, previous);
    const Objects before = objects;
    gd::game::step_objects(objects, pack, area,
                           {static_cast<int>(row.at("camera")), static_cast<int>(row.at("x")),
                            static_cast<int>(row.at("y"))},
                           clock_of(row));
    for (std::size_t i = gd::game::kFirstDwellerSlot; i < gd::game::kSlots; ++i) {
        if (before.slots[i].type != ObjectType::None) {
            continue;
        }
        const long theirs = row.at("e" + std::to_string(i) + "type") & 0x7F;
        const long ours = static_cast<long>(objects.slots[i].type);
        // Enemies' behaviour creates others, which are not in the lists for that slot.
        const bool dweller = i < gd::game::kFirstIntruderSlot;
        const auto &list = dweller ? area.dwellers : area.intruders;
        const std::size_t first =
            dweller ? gd::game::kFirstDwellerSlot : gd::game::kFirstIntruderSlot;
        const bool listed = std::any_of(list.begin(), list.end(), [&](const auto &spawn) {
            return spawn.type == theirs && first + spawn.slot == i;
        });
        if (ours == 0 && (theirs == 0 || !listed)) {
            continue;
        }
        ++result.seen;
        const int column = object_column(row.at("e" + std::to_string(i) + "x"),
                                         row.at("e" + std::to_string(i) + "flags"));
        const long their_row = row.at("e" + std::to_string(i) + "y");
        // This one moves itself elsewhere as soon as it appears.
        constexpr long kRelocating = 7;
        if (theirs != ours || (theirs != kRelocating && ((objects.slots[i].x >> 8) != column ||
                                                         objects.slots[i].y != their_row))) {
            if (++result.wrong <= 3) {
                std::fprintf(stderr,
                             "%s: enemy differs at frame %ld slot %zu: ours type %ld column %d "
                             "row %d, original type %ld column %d row %ld\n",
                             path, row.at("frame"), i, ours, objects.slots[i].x >> 8,
                             objects.slots[i].y, theirs, column, their_row);
            }
        }
    }
}

Objects objects_of(const Row &row) {
    Objects objects;
    objects.camera = static_cast<int>(row.at("camera")) / gd::game::kSubpixels;
    objects.first = static_cast<int>(row.at("first"));
    objects.last = static_cast<int>(row.at("last"));
    for (std::size_t i = gd::game::kFirstPlatformSlot;
         i < gd::game::kFirstPlatformSlot + gd::game::kPlatformSlots; ++i) {
        const auto at = [&](const char *name) {
            return static_cast<int>(row.at(slot_field(i, name)));
        };
        const long x = row.at(slot_field(i, "x"));
        const long flags = row.at(slot_field(i, "flags"));
        objects.slots[i] = Object{.type = static_cast<ObjectType>(at("type")),
                                  .state = static_cast<std::uint8_t>(at("state")),
                                  .entry = static_cast<std::uint8_t>(at("entry")),
                                  .x = object_column(x, flags) * 256 + static_cast<int>(x & 0xFF),
                                  .y = at("y"),
                                  .base_y = at("base"),
                                  .center_y = at("center"),
                                  .speed_x = signed_speed(at("ovx")),
                                  .speed_y = signed_speed(at("ovy")),
                                  .timer = at("timer"),
                                  .direction = at("dir"),
                                  .cooldown = at("cooldown"),
                                  .ridden = at("ridden") != 0,
                                  .hidden = flags != 0,
                                  .animation = {.id = gd::game::AnimationId::Platform,
                                                .pose = at("pose"),
                                                .delay = at("delay") & 0x7F,
                                                .frozen = (at("delay") & 0x80) != 0,
                                                .sprite = static_cast<std::uint8_t>(at("sprite"))}};
    }
    return objects;
}

// Empty when the platforms match, or else what differs.
std::string compare_objects(const Objects &objects, const Row &row) {
    for (std::size_t i = gd::game::kFirstPlatformSlot;
         i < gd::game::kFirstPlatformSlot + gd::game::kPlatformSlots; ++i) {
        const Object &ours = objects.slots[i];
        const long type = row.at(slot_field(i, "type"));
        const long x = row.at(slot_field(i, "x"));
        const long flags = row.at(slot_field(i, "flags"));
        const long theirs = object_column(x, flags) * 256L + (x & 0xFF);
        const bool there = type != 0 && type != static_cast<long>(ObjectType::Removed);
        if (static_cast<long>(ours.type) != type ||
            (there && (ours.x != theirs || ours.y != row.at(slot_field(i, "y")) ||
                       ours.animation.sprite != row.at(slot_field(i, "sprite"))))) {
            return "slot " + std::to_string(i) + ": ours type " +
                   std::to_string(static_cast<int>(ours.type)) + " x " + std::to_string(ours.x) +
                   " y " + std::to_string(ours.y) + ", original type " + std::to_string(type) +
                   " x " + std::to_string(theirs) + " y " +
                   std::to_string(row.at(slot_field(i, "y")));
        }
    }
    return {};
}

// Nothing is left over from earlier frames: two identical frames standing on the ground.
bool settled(const Row &previous, const Row &row) {
    constexpr const char *kSame[]{"state", "mode", "camera", "x", "y", "layer", "area"};
    return row.at("state") == 0 &&
           std::all_of(std::begin(kSame), std::end(kSame),
                       [&](const char *name) { return previous.at(name) == row.at(name); });
}

struct Result {
    bool ok = false;
    std::size_t compared = 0;
};

Result replay(const gd::assets::AssetPack &pack, const char *path) {
    const std::vector<Row> rows = read_trace(path);
    if (rows.empty()) {
        std::fprintf(stderr, "%s: cannot read the trace\n", path);
        return {};
    }
    std::optional<Player> player;
    Objects objects;
    std::size_t rides = 0;
    std::size_t hits = 0;
    Appearances appearances;
    const gd::assets::Area *area = nullptr;
    std::size_t compared = 0;
    std::size_t crossings = 0;
    bool loading = false; // The original is loading the area the player climbed into.
    // Enemies are compared on every frame of play, whatever happens to the player.
    for (std::size_t i = 1; i < rows.size(); ++i) {
        const Row &row = rows[i];
        const Row &previous = rows[i - 1];
        const bool playing = row.at("mode") == kPlayingMode && previous.at("mode") == kPlayingMode;
        if (playing && row.at("frame") == previous.at("frame") + 1 && row.at("placed") == 0 &&
            previous.at("placed") == 0 && row.at("layer") == previous.at("layer") &&
            row.at("area") == previous.at("area")) {
            if (const auto *here = find_area(pack, row.at("layer"), row.at("area"))) {
                compare_appearances(pack, *here, previous, row, path, appearances);
            }
        }
    }
    for (std::size_t i = 1; i < rows.size(); ++i) {
        const Row &row = rows[i];
        const Row &previous = rows[i - 1];
        if (loading) {
            if (row.at("mode") != kPlayingMode) {
                continue;
            }
            loading = false;
            if (row.at("layer") != area->layer || row.at("area") != area->index ||
                row.at("camera") != player->camera || row.at("x") != player->x ||
                row.at("y") != player->y) {
                std::fprintf(stderr,
                             "%s: arrives differently at frame %ld\n"
                             "  ours:     area %d:%d camera %d x %d y %d\n"
                             "  original: area %ld:%ld camera %ld x %ld y %ld\n",
                             path, row.at("frame"), area->layer, area->index, player->camera,
                             player->x, player->y, row.at("layer"), row.at("area"),
                             row.at("camera"), row.at("x"), row.at("y"));
                return {};
            }
            ++crossings;
            continue;
        }
        // On the frame the original starts loading, the player is still ours to move.
        const long climbing_out = row.at("slip") == kWater ? 8 : 7;
        const bool leaving = player && row.at("state") == climbing_out &&
                             row.at("mode") != kPlayingMode && previous.at("mode") == kPlayingMode;
        if (leaving) {
            const gd::game::AreaExit exit =
                gd::game::step_player(*player, pack, *area, objects, input_of(row.at("held")),
                                      input_of(row.at("pressed")));
            const auto next = gd::game::cross_area(
                pack, static_cast<std::size_t>(area - pack.areas.data()), exit, *player);
            if (next) {
                area = &pack.areas[*next];
                objects = gd::game::load_objects(*area, player->camera);
                loading = true;
            } else {
                player.reset();
            }
            continue;
        }
        const bool same_run =
            player && comparable(row) && row.at("placed") == 0 &&
            // Healing and the falling hazards are not implemented.
            row.at("health") <= previous.at("health") &&
            (previous.at("hazard") == 0 || row.at("health") == previous.at("health")) &&
            row.at("layer") == area->layer && row.at("area") == area->index;
        if (!same_run) {
            player.reset();
            // A probe can move the original somewhere else; it says so.
            const bool placed = row.at("placed") != 0;
            if (comparable(row) && (placed || settled(previous, row))) {
                area = find_area(pack, row.at("layer"), row.at("area"));
                if (area != nullptr) {
                    player =
                        Player{.camera = static_cast<int>(row.at("camera")),
                               .x = static_cast<int>(row.at("x")),
                               .y = static_cast<int>(row.at("y")),
                               .speed_x = signed_speed(row.at("vx")),
                               .speed_y = signed_speed(row.at("vy")),
                               .facing_left = row.at("facing") != 0,
                               .medium = static_cast<Medium>(row.at("slip")),
                               // Standing restarts its single pose every frame.
                               .animation = {.pose = 1,
                                             .frozen = true,
                                             .sprite = static_cast<std::uint8_t>(row.at("pose"))}};
                    objects = objects_of(row);
                    player->energy = static_cast<int>(row.at("health"));
                    player->safety = static_cast<int>(row.at("safety"));
                    if (placed) {
                        player->state = *state_of(row.at("state"), row.at("slip"));
                    }
                }
            }
            continue;
        }
        static_cast<void>(gd::game::step_player(
            *player, pack, *area, objects, input_of(row.at("held")), input_of(row.at("pressed"))));
        gd::game::step_objects(objects, pack, *area, {player->camera, player->x, player->y},
                               clock_of(row));
        // The enemies do not act yet: take them as the original has them after this frame.
        load_enemies(objects, row);
        gd::game::touch_enemies(*player, objects, pack, clock_of(row));
        if (player->energy != row.at("health") || player->safety != row.at("safety") ||
            (player->safety > 0 && player->blink != row.at("blink"))) {
            std::fprintf(stderr,
                         "%s: hurt differs at frame %ld: ours energy %d safety %d blink %d, "
                         "original %ld %ld %ld\n",
                         path, row.at("frame"), player->energy, player->safety, player->blink,
                         row.at("health"), row.at("safety"), row.at("blink"));
            return {};
        }
        hits += player->safety == 60 ? 1 : 0;
        if (player->energy == 0) {
            player.reset(); // Dying is not implemented.
            ++compared;
            continue;
        }
        if (const std::string difference = compare_objects(objects, row); !difference.empty()) {
            std::fprintf(stderr, "%s: platforms differ at frame %ld (area %ld:%ld)\n  %s\n", path,
                         row.at("frame"), row.at("layer"), row.at("area"), difference.c_str());
            return {};
        }
        const auto ridden = [](const Object &object) {
            return object.ridden && object.type != ObjectType::None;
        };
        rides += std::any_of(objects.slots.begin(), objects.slots.end(), ridden) ? 1 : 0;
        // Out of water the original keeps the last vertical speed after landing: compare it in the
        // air only. In water it matters on the ground too.
        const bool airborne = player->medium == Medium::Water ||
                              player->state == PlayerState::Jumping ||
                              player->state == PlayerState::Falling;
        if (player->camera != row.at("camera") || player->x != row.at("x") ||
            player->y != row.at("y") ||
            player->state != state_of(row.at("state"), row.at("slip")) ||
            player->animation.sprite != row.at("pose") ||
            player->facing_left != (row.at("facing") != 0) ||
            (airborne && player->speed_y != signed_speed(row.at("vy"))) ||
            (player->medium == Medium::Water && player->speed_x != signed_speed(row.at("vx")))) {
            std::fprintf(
                stderr,
                "%s: diverges at frame %ld (area %ld:%ld)\n"
                "  ours:     camera %d x %d y %d speed_y %d sprite %d left %d\n"
                "  original: camera %ld x %ld y %ld speed_y %d sprite %ld left %ld state %ld\n",
                path, row.at("frame"), row.at("layer"), row.at("area"), player->camera, player->x,
                player->y, player->speed_y, player->animation.sprite, player->facing_left,
                row.at("camera"), row.at("x"), row.at("y"), signed_speed(row.at("vy")),
                row.at("pose"), row.at("facing"), row.at("state"));
            return {};
        }
        ++compared;
    }
    std::printf("%s: %zu of %zu frames match, %zu on a platform, %zu area changes, "
                "%zu of %zu enemies appear wrongly, %zu hits\n",
                path, compared, rows.size(), rides, crossings, appearances.wrong, appearances.seen,
                hits);
    return {appearances.wrong == 0, compared};
}

} // namespace

int main(int argc, char *argv[]) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: gd_replay ASSET_PACK TRACE.csv...\n");
        return 2;
    }
    std::ifstream file(argv[1], std::ios::binary);
    const std::vector<std::uint8_t> data(std::istreambuf_iterator<char>(file), {});
    const gd::assets::LoadResult loaded = gd::assets::deserialize(data);
    if (!loaded.pack) {
        std::fprintf(stderr, "%s: %s\n", argv[1], loaded.error.c_str());
        return 2;
    }
    bool ok = true;
    std::size_t compared = 0;
    for (int i = 2; i < argc; ++i) {
        const Result result = replay(*loaded.pack, argv[i]);
        ok = ok && result.ok;
        compared += result.compared;
    }
    std::printf("%zu frames compared\n", compared);
    return ok && compared > 0 ? 0 : 1;
}
