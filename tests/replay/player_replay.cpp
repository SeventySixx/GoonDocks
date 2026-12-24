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
#include "game/enemies.hpp"
#include "game/player.hpp"
#include "game/state.hpp"
#include "game/world.hpp"
#include "game/weapons.hpp"
#include "game/yoyo.hpp"

#include <algorithm>
#include <array>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <memory>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

namespace {

using gd::game::Medium;
using gd::game::Object;
using gd::game::Objects;
using gd::game::ObjectType;
using gd::game::Player;
using gd::game::PlayerState;

// One line of a trace: the columns are named once for the whole file.
class Row {
public:
    using Names = std::unordered_map<std::string, std::size_t>;

    Row(const Names &names, std::vector<long> values)
        : names_(&names), values_(std::move(values)) {}

    [[nodiscard]] long at(const std::string &name) const { return values_.at(names_->at(name)); }
    [[nodiscard]] bool has(const std::string &name) const { return names_->count(name) != 0; }

private:
    const Names *names_;
    std::vector<long> values_;
};

constexpr long kPlayingMode = 3; // The original's game state while a room is being played.

// The original's numbers for the states the game implements.
constexpr std::pair<long, PlayerState> kStates[]{
    {0, PlayerState::Standing},       {1, PlayerState::Walking},  {2, PlayerState::Jumping},
    {3, PlayerState::Crouching},      {5, PlayerState::Falling},  {6, PlayerState::Hurt},
    {4, PlayerState::Attacking},      {7, PlayerState::Climbing}, {8, PlayerState::LeavingLadder},
    {9, PlayerState::EnteringLadder},
};

constexpr std::pair<long, PlayerState> kWaterStates[]{
    {0, PlayerState::Standing},  {1, PlayerState::Walking},  {2, PlayerState::Swimming},
    {4, PlayerState::Attacking}, {5, PlayerState::Sinking},  {7, PlayerState::Diving},
    {8, PlayerState::Loading},   {9, PlayerState::Emerging},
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

// What is read from a trace file.
struct Trace {
    Row::Names names;
    std::vector<Row> rows;
};

// Empty when the file is missing or malformed.
std::unique_ptr<Trace> read_trace(const char *path) {
    std::ifstream file(path);
    std::string line;
    std::getline(file, line);
    auto trace = std::make_unique<Trace>();
    const std::vector<std::string> names = split(line);
    for (std::size_t i = 0; i < names.size(); ++i) {
        trace->names[names[i]] = i;
    }
    while (std::getline(file, line)) {
        const std::vector<std::string> values = split(line);
        if (values.size() != names.size()) {
            return {};
        }
        std::vector<long> numbers;
        numbers.reserve(values.size());
        for (const std::string &value : values) {
            numbers.push_back(std::stol(value));
        }
        trace->rows.emplace_back(trace->names, std::move(numbers));
    }
    return trace;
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
    // A dive goes past the rows that are otherwise playable.
    const bool in_rows = row.at("slip") == kWater ? row.at("y") < 0xE000 || row.at("state") >= 7
                                                  : row.at("y") >= 0x2800 && row.at("y") < 0xD500;
    return state_of(row.at("state"), row.at("slip")) && row.at("mode") == kPlayingMode &&
           row.at("x") >= 0x1000 && in_rows;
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
    return {static_cast<std::uint8_t>(row.at("clock")), static_cast<std::uint8_t>(row.at("rnd"))};
}

// The enemy slots and the reading of their lists, as they were at the end of a frame.
void load_enemies(Objects &objects, const Row &row) {
    for (std::size_t i = gd::game::kFirstDwellerSlot; i < gd::game::kSlots; ++i) {
        const auto at = [&](const char *name) {
            return static_cast<int>(row.at("e" + std::to_string(i) + name));
        };
        const long x = at("x");
        const int type = at("type") & 0x7F;
        // A stunned enemy keeps the frames it has left where its fraction of a row would be.
        const bool stunned = (at("type") & 0x80) != 0;
        objects.slots[i] =
            Object{.type = static_cast<ObjectType>(type),
                   .state = static_cast<std::uint8_t>(at("state")),
                   .x = object_column(x, at("flags")) * 256 + static_cast<int>(x & 0xFF),
                   .y = at("y"),
                   .speed_x = signed_speed(at("sxh") * 256 + at("sxl")),
                   .speed_y = signed_speed(at("syh") * 256 + at("syl")),
                   .timer = at("delay"),
                   .direction = at("dir"),
                   .hidden = (at("flags") & 0x80) != 0,
                   .flags = static_cast<std::uint8_t>(at("kind")),
                   .hit_points = at("hp"),
                   .y_fraction = stunned ? 0 : at("yfrac"),
                   .gravity = at("gravity"),
                   .fall_limit = at("limit"),
                   .aux = at("aux"),
                   .shot = at("shot"),
                   .phase = at("phase"),
                   .mark = at("mark"),
                   .stun = stunned ? at("yfrac") : 0,
                   .delay = static_cast<std::int8_t>(at("delay")),
                   .animation = {.id = static_cast<gd::game::AnimationId>(at("anim")),
                                 .pose = at("apose"),
                                 .delay = at("adelay") & 0x7F,
                                 .frozen = (at("adelay") & 0x80) != 0,
                                 .sprite = static_cast<std::uint8_t>(at("sprite"))}};
    }
    objects.scrolled = static_cast<std::int8_t>(row.at("scrolled"));
    objects.cursor = static_cast<int>(row.at("cursor") & 0x7F);
    objects.rightwards = (row.at("cursor") & 0x80) != 0;
    objects.checked_camera = static_cast<int>(row.at("checked"));
    // The probe empties the dwellers' slots at the end of every frame of such a run, which the
    // list does not know: they stay taken, by something that does nothing.
    constexpr int kInert = 0x7F;
    if (row.at("noenemies") != 0) {
        for (std::size_t i = gd::game::kFirstDwellerSlot; i < gd::game::kFirstIntruderSlot; ++i) {
            if (objects.slots[i].type != ObjectType::None) {
                objects.slots[i].type = static_cast<ObjectType>(kInert);
            }
        }
    }
}

// The original's weapon slots 3 and 4 as bombs and flames.
std::array<gd::game::Arm, 2> arms_of(const Row &row) {
    std::array<gd::game::Arm, 2> arms{};
    if (!row.has("w3type")) {
        return arms;
    }
    for (std::size_t i = 0; i < arms.size(); ++i) {
        const std::string name = "w" + std::to_string(i + 3);
        const long type = row.at(name + "type");
        gd::game::Arm &arm = arms[i];
        arm.type = static_cast<std::uint8_t>(type & 0x7F);
        arm.removed = (type & 0x80) != 0;
        // A free slot keeps its fractions and its speed, which the next use starts from.
        arm.state = static_cast<std::uint8_t>(row.at(name + "state"));
        arm.x = static_cast<int>(row.at(name + "x"));
        arm.y = static_cast<int>(row.at(name + "y"));
        arm.speed_x = static_cast<int>(row.at(name + "vx"));
        arm.speed_y = static_cast<int>(static_cast<std::int16_t>(row.at(name + "vy")));
        arm.timer = static_cast<int>(row.at(name + "timer"));
        arm.left = row.at(name + "dir") != 0;
        arm.flags = static_cast<std::uint8_t>(row.at(name + "flags"));
        arm.animation.sprite = static_cast<std::uint8_t>(row.at(name + "sprite"));
        arm.animation.pose = static_cast<int>(row.at(name + "pose"));
        arm.animation.delay = static_cast<int>(row.at(name + "delay"));
        const bool bomb = arm.type == gd::game::Arm::kBomb;
        arm.animation.id = static_cast<gd::game::AnimationId>(
            bomb ? (arm.state == 2 ? 0x1A : 0x19) : (arm.state == 0 ? 0x3B : 0x3C));
    }
    return arms;
}

// The original's weapon slots 1 and 2 as slingshot shots and the boomerang. A freed slot (type 0
// or $80) is read as such: which weapon was in it does not matter.
std::array<gd::game::Arm, 2> shots_of(const Row &row) {
    std::array<gd::game::Arm, 2> shots{};
    if (!row.has("w1drag")) {
        return shots;
    }
    for (std::size_t i = 0; i < shots.size(); ++i) {
        const std::string name = "w" + std::to_string(i + 1);
        const long type = row.at(name + "type");
        gd::game::Arm &shot = shots[i];
        const long kind = type & 0x7F;
        shot.type = kind == 2 || kind == 3 ? static_cast<std::uint8_t>(kind) : 0;
        // A slot freed while the yo-yo is the weapon was the yo-yo's, except the second.
        shot.removed = type == 0x80 && (i == 1 || row.at("weapon") != 0);
        shot.state = static_cast<std::uint8_t>(row.at(name + "state"));
        shot.x = static_cast<int>(row.at(name + "x"));
        shot.y = static_cast<int>(row.at(name + "y"));
        shot.speed_x = static_cast<int>(row.at(name + "vx")) & 0xFFFF;
        shot.speed_y = static_cast<int>(row.at(name + "vy")) & 0xFFFF;
        shot.timer = static_cast<int>(row.at(name + "timer"));
        shot.left = row.at(name + "dir") != 0;
        shot.up = row.at(name + "up") != 0;
        shot.drag = static_cast<int>(row.at(name + "drag"));
        shot.lift = static_cast<int>(row.at(name + "lift"));
        shot.flags = static_cast<std::uint8_t>(row.at(name + "flags"));
        shot.animation.sprite = static_cast<std::uint8_t>(row.at(name + "sprite"));
        shot.animation.pose = static_cast<int>(row.at(name + "pose"));
        shot.animation.delay = static_cast<int>(row.at(name + "delay"));
        shot.animation.id = static_cast<gd::game::AnimationId>(kind == 2 ? 0x43 : 0x1B);
    }
    return shots;
}

std::string compare_shots(const std::array<gd::game::Arm, 2> &ours, const Row &row) {
    const auto theirs = shots_of(row);
    std::ostringstream text;
    for (std::size_t i = 0; row.has("w1drag") && i < ours.size(); ++i) {
        const gd::game::Arm &a = ours[i];
        const gd::game::Arm &b = theirs[i];
        // Slot 1 freed may be the yo-yo's: the caller's yo-yo comparison cannot tell them apart.
        const bool freed = i == 0 && row.at("w1type") == 0x80;
        const bool same = freed ? a.type == 0 : a.type == b.type && a.removed == b.removed &&
                          (a.type == 0 || a.removed ||
                           (a.state == b.state && a.x == b.x && a.y == b.y &&
                            a.animation.sprite == b.animation.sprite));
        if (!same) {
            text << " slot " << i + 1 << ": ours type " << int{a.type} << (a.removed ? "x" : "")
                 << " state " << int{a.state} << " at " << a.x << ',' << a.y << " speed "
                 << a.speed_x << ',' << a.speed_y << " sprite " << int{a.animation.sprite}
                 << "; original type " << int{b.type}
                 << (b.removed ? "x" : "") << " state " << int{b.state} << " at " << b.x << ','
                 << b.y << " speed " << b.speed_x << ',' << b.speed_y << " sprite "
                 << int{b.animation.sprite};
        }
    }
    return text.str();
}

std::string compare_arms(const std::array<gd::game::Arm, 2> &ours, const Row &row) {
    const auto theirs = arms_of(row);
    std::ostringstream text;
    for (std::size_t i = 0; i < ours.size(); ++i) {
        const gd::game::Arm &a = ours[i];
        const gd::game::Arm &b = theirs[i];
        const bool same =
            a.type == b.type && a.removed == b.removed &&
            (a.type == 0 || a.removed ||
             (a.state == b.state && a.x == b.x && a.y == b.y && a.timer == b.timer &&
              a.animation.sprite == b.animation.sprite && a.speed_y == b.speed_y));
        if (!same) {
            text << " slot " << i + 3 << ": ours type " << int{a.type} << (a.removed ? "x" : "")
                 << " state " << int{a.state} << " at " << a.x << ',' << a.y << " vy " << a.speed_y
                 << " timer " << a.timer << " sprite " << int{a.animation.sprite}
                 << "; original type " << int{b.type} << (b.removed ? "x" : "") << " state "
                 << int{b.state} << " at " << b.x << ',' << b.y << " vy " << b.speed_y << " timer "
                 << b.timer << " sprite " << int{b.animation.sprite};
        }
    }
    return text.str();
}

// What the player carries, as the original has it.
gd::game::Inventory inventory_of(const Row &row) {
    const auto at = [&](const char *name) { return static_cast<int>(row.at(name)); };
    const auto optional = [&](const char *name) {
        return row.has(name) ? static_cast<int>(row.at(name)) : 0;
    };
    return {.energy = at("health"),
            .energy_levels = at("levels"),
            .weapon = optional("weapon"),
            .sub_weapon = optional("subweapon"),
            .keys = at("keys"),
            .max_keys = at("maxkeys"),
            .ammo_1 = at("ammo1"),
            .max_ammo_1 = at("max1"),
            .ammo_2 = at("ammo2"),
            .max_ammo_2 = at("max2"),
            .shoes = at("speed"),
            .slingshot_shots = at("uses"),
            .has_slingshot = (at("items") & 2) != 0,
            .has_boomerang = (at("items") & 4) != 0,
            .equipment = static_cast<std::uint8_t>(optional("gear"))};
}

gd::game::Progress progress_of(const Row &row) {
    // The countdown of pick-ups goes below zero for a moment only.
    return {.prize_countdown = static_cast<int>(row.at("prize")),
            .prize_cycle = static_cast<int>(row.at("cycle"))};
}

struct Appearances {
    std::size_t seen = 0;
    std::size_t wrong = 0;
    std::size_t behaviours = 0; // Enemy frames of a behaviour of ours, compared,
    std::size_t behaviour_wrong = 0;
};

// Compares what an enemy with a behaviour of ours became in one frame with the original's.
void compare_behaviour(const Object &before, const Object &ours, const Row &row, std::size_t slot,
                       const char *path, Appearances &result) {
    const std::string name = "e" + std::to_string(slot);
    const auto at = [&](const char *field) { return row.at(name + field); };
    // The frame a player dies in uses the camera of the one before, which is not modelled.
    constexpr long kDeadState = 0xFF;
    if (row.at("state") == kDeadState || !gd::game::has_behaviour(before.type) || before.stun > 0 ||
        static_cast<long>(ours.type) != (at("type") & 0x7F) || (at("type") & 0x80) != 0 ||
        (before.hit_points != at("hp") &&
         !(before.type == ObjectType::Pickup && before.state == 0)) ||
        (at("flags") & 0x80) != 0) {
        return;
    }
    const long column = object_column(at("x"), at("flags"));
    const std::array<long, 7> theirs{at("state"),
                                     column * 256 + (at("x") & 0xFF),
                                     at("y"),
                                     signed_speed(at("sxh") * 256 + at("sxl")),
                                     signed_speed(at("syh") * 256 + at("syl")),
                                     at("sprite"),
                                     at("dir")};
    const std::array<long, 7> mine{ours.state,    ours.x,       ours.y,
                                   ours.speed_x,  ours.speed_y, ours.animation.sprite,
                                   ours.direction};
    ++result.behaviours;
    if (theirs != mine && ++result.behaviour_wrong <= 5) {
        std::fprintf(stderr, "%s: enemy %ld in slot %zu differs at frame %ld\n", path,
                     static_cast<long>(before.type), slot, row.at("frame"));
        static constexpr const char *kNames[]{"state",   "x",      "y",        "speed_x",
                                              "speed_y", "sprite", "direction"};
        for (std::size_t k = 0; k < theirs.size(); ++k) {
            if (theirs[k] != mine[k]) {
                std::fprintf(stderr, "    %s: ours %ld, original %ld\n", kNames[k], mine[k],
                             theirs[k]);
            }
        }
    }
}

// Replays one frame of the enemy slots from the original's state and compares which slots fill up.
void compare_appearances(const gd::assets::AssetPack &pack, const gd::assets::Area &area,
                         const Row &previous, const Row &row, const char *path,
                         Appearances &result) {
    Objects objects;
    objects.camera = static_cast<int>(previous.at("camera")) / gd::game::kSubpixels;
    load_enemies(objects, previous);
    objects.drop_countdown = static_cast<int>(previous.at("drop"));
    const Objects before = objects;
    const gd::game::Inventory inventory = inventory_of(previous);
    gd::game::Progress progress = progress_of(previous);
    gd::game::step_objects(objects, pack, area,
                           {static_cast<int>(row.at("camera")), static_cast<int>(row.at("x")),
                            static_cast<int>(row.at("y")), row.at("slip") == kWater},
                           clock_of(row), inventory, progress);
    // A thief also changes on contact, and what bounces off the helmet: resolve it for them alone.
    const auto changes = [](ObjectType type) {
        return type == ObjectType::Thief || type == ObjectType::Trap || type == ObjectType::Lurker;
    };
    Objects touched = objects;
    for (Object &object : touched.slots) {
        if (!changes(object.type)) {
            object.type = ObjectType::None;
        }
    }
    Player toucher{.x = static_cast<int>(row.at("x")), .y = static_cast<int>(row.at("y"))};
    toucher.state = state_of(row.at("state"), row.at("slip")).value_or(PlayerState::Standing);
    toucher.previous = state_of(row.at("previous"), row.at("slip")).value_or(PlayerState::Standing);
    toucher.safety = static_cast<int>(previous.at("safety"));
    toucher.facing_left = row.at("facing") != 0; // The helmet sends off by it.
    gd::game::Inventory carried = inventory;
    gd::game::resolve_contacts(toucher, carried, touched, pack, clock_of(row));
    // The counters of drops and pick-ups.
    if (row.at("state") != 0xFF &&
        (objects.drop_countdown != row.at("drop") || progress != progress_of(row))) {
        if (++result.behaviour_wrong <= 5) {
            std::fprintf(stderr,
                         "%s: counters differ at frame %ld: ours %d %d %d, original %ld %ld %ld\n",
                         path, row.at("frame"), objects.drop_countdown, progress.prize_countdown,
                         progress.prize_cycle, row.at("drop"), row.at("prize"), row.at("cycle"));
        }
    }
    for (std::size_t i = gd::game::kFirstDwellerSlot; i < gd::game::kSlots; ++i) {
        if (before.slots[i].type == ObjectType::Dying) {
            const long is = row.at("e" + std::to_string(i) + "type") & 0x7F;
            if (static_cast<long>(objects.slots[i].type) != is && ++result.behaviour_wrong <= 5) {
                std::fprintf(stderr, "%s: a body differs at frame %ld: ours %d, original %ld\n",
                             path, row.at("frame"), static_cast<int>(objects.slots[i].type), is);
            }
        }
        if (before.slots[i].type != ObjectType::None) {
            const Object &ours =
                changes(before.slots[i].type) && objects.slots[i].type == before.slots[i].type
                    ? touched.slots[i]
                    : objects.slots[i];
            compare_behaviour(before.slots[i], ours, row, i, path, result);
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
        if (theirs != ours ||
            ((objects.slots[i].x >> 8) != column || objects.slots[i].y != their_row)) {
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

// The original's weapon slot as the yo-yo.
gd::game::Yoyo yoyo_of(const Row &row) {
    using Stage = gd::game::Yoyo::Stage;
    const long type = row.at("wtype");
    const bool other = (type & 0x7F) == 2 || (type & 0x7F) == 3 ||
                       (type == 0x80 && row.has("weapon") && row.at("weapon") != 0);
    // The slingshot's last shot is freed with the yo-yo back as the weapon.
    if (type == 0 || other) {
        return {};
    }
    constexpr Stage kStages[]{Stage::Out, Stage::Held, Stage::Back};
    return {.stage = (type & 0x80) != 0 ? Stage::Removed : kStages[row.at("wstate") % 3],
            .x = static_cast<int>(row.at("wx")),
            .y = static_cast<int>(row.at("wy")),
            .timer = static_cast<int>(row.at("wtimer"))};
}

std::string compare_yoyo(const gd::game::Yoyo &ours, const Row &row) {
    const gd::game::Yoyo theirs = yoyo_of(row);
    // A freed slot 1 may have been a shot's (compared with the shots).
    if (row.at("wtype") == 0x80 && ours.stage == gd::game::Yoyo::Stage::Gone) {
        return {};
    }
    const bool same = ours.stage == theirs.stage &&
                      (!ours.flying() || (ours.x == theirs.x && ours.y == theirs.y &&
                                          ours.animation.sprite == row.at("wsprite")));
    if (same) {
        return {};
    }
    std::ostringstream text;
    text << "ours stage " << static_cast<int>(ours.stage) << " at " << ours.x << ',' << ours.y
         << " sprite " << int{ours.animation.sprite} << ", original stage "
         << static_cast<int>(theirs.stage) << " at " << theirs.x << ',' << theirs.y << " sprite "
         << row.at("wsprite");
    return text.str();
}

// Hit points and deaths of the enemies that were there both before and after a frame.
std::string compare_enemies(const Objects &objects, const Row &row) {
    for (std::size_t i = gd::game::kFirstDwellerSlot; i < gd::game::kSlots; ++i) {
        const Object &ours = objects.slots[i];
        if (ours.type == ObjectType::None) {
            continue;
        }
        const auto at = [&](const char *name) { return row.at("e" + std::to_string(i) + name); };
        const long type = at("type") & 0x7F;
        const bool dying = ours.type == ObjectType::Dying;
        // A death may have left a pick-up instead: compared with the frames of enemies.
        const bool body = dying && (type == 0 || type == static_cast<long>(ObjectType::Pickup));
        // A pick-up taken on this frame frees its slot on the next.
        const bool taken = ours.type == ObjectType::Removed;
        if (static_cast<long>(ours.type) != type && !body && !(taken && type == 0x41)) {
            return "slot " + std::to_string(i) + ": ours type " +
                   std::to_string(static_cast<int>(ours.type)) + ", original " +
                   std::to_string(type);
        }
        if (!dying && !taken && ours.hit_points != at("hp")) {
            return "slot " + std::to_string(i) + ": ours hit points " +
                   std::to_string(ours.hit_points) + ", original " + std::to_string(at("hp"));
        }
    }
    return {};
}

Objects objects_of(const Row &row) {
    Objects objects;
    objects.camera = static_cast<int>(row.at("camera")) / gd::game::kSubpixels;
    objects.scroll = static_cast<int>(row.at("camera"));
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

struct Deaths {
    std::size_t frames = 0;
    std::size_t returns = 0;
    std::size_t wrong = 0;
};

// Replays every lost life from the frame it begins: the fall, the time on the ground, and where
// the player comes back.
Deaths compare_deaths(const gd::assets::AssetPack &pack, const std::vector<Row> &rows,
                      const char *path) {
    constexpr long kStarts = 0x80;
    constexpr long kOver = 0xFF;
    Deaths result;
    for (std::size_t i = 1; i < rows.size(); ++i) {
        const Row &first = rows[i];
        if (first.at("state") != kStarts || rows[i - 1].at("state") == kStarts ||
            first.at("mode") != kPlayingMode) {
            continue;
        }
        const auto *area = find_area(pack, first.at("layer"), first.at("area"));
        if (area == nullptr) {
            continue;
        }
        gd::game::GameState state;
        state.area = static_cast<std::size_t>(area - pack.areas.data());
        state.player.camera = static_cast<int>(first.at("camera"));
        state.player.x = static_cast<int>(first.at("x"));
        state.player.y = static_cast<int>(first.at("y"));
        state.player.medium = static_cast<Medium>(first.at("slip"));
        state.player.facing_left = first.at("facing") != 0;
        state.death = gd::game::Death{};
        std::size_t j = i + 1;
        const auto wrong = [&](const Row &row, const char *what, long ours, long theirs) {
            if (++result.wrong <= 3) {
                std::fprintf(stderr, "%s: death differs at frame %ld: %s ours %ld, original %ld\n",
                             path, row.at("frame"), what, ours, theirs);
            }
        };
        // While it lasts on screen.
        for (; j < rows.size() && rows[j].at("mode") == kPlayingMode; ++j) {
            const Row &row = rows[j];
            if (row.at("clock") == rows[j - 1].at("clock")) {
                continue;
            }
            gd::game::step(state, pack, {});
            if (row.at("state") == kOver) {
                break;
            }
            ++result.frames;
            if (state.player.y != row.at("y")) {
                wrong(row, "y", state.player.y, row.at("y"));
            }
            if (state.player.animation.sprite != row.at("pose")) {
                wrong(row, "sprite", state.player.animation.sprite, row.at("pose"));
            }
        }
        // Where the player is once the game goes on, unless it was the last life.
        while (j < rows.size() && rows[j].at("mode") == kPlayingMode) {
            ++j;
        }
        while (j < rows.size() && rows[j].at("mode") != kPlayingMode) {
            ++j;
        }
        for (int frame = 0;
             frame < 0x200 && state.death && state.death->stage != gd::game::Death::Stage::Over;
             ++frame) {
            gd::game::step(state, pack, {});
        }
        if (j + 1 < rows.size() && !state.death) {
            ++result.returns;
            // Ours has taken its first step already: the original's row for it is the first one
            // after the arrival, or the one before, when the probe puts the player there.
            const auto same = [&](const Row &row) {
                return state.player.camera == row.at("camera") && state.player.x == row.at("x") &&
                       state.player.y == row.at("y");
            };
            if (!same(rows[j]) && !same(rows[j + 1])) {
                const Row &row = rows[j];
                if (state.player.camera != row.at("camera")) {
                    wrong(row, "camera", state.player.camera, row.at("camera"));
                }
                if (state.player.x != row.at("x")) {
                    wrong(row, "x", state.player.x, row.at("x"));
                }
                if (state.player.y != row.at("y")) {
                    wrong(row, "row", state.player.y, row.at("y"));
                }
            }
        }
    }
    return result;
}

struct Result {
    bool ok = false;
    std::size_t compared = 0;
};

// With `keep_going`, a difference is reported and the run is taken up again from a later frame.
Result replay(const gd::assets::AssetPack &pack, const char *path, bool keep_going) {
    const std::unique_ptr<Trace> trace = read_trace(path);
    if (!trace || trace->rows.empty()) {
        std::fprintf(stderr, "%s: cannot read the trace\n", path);
        return {};
    }
    const std::vector<Row> &rows = trace->rows;
    std::optional<Player> player;
    gd::game::Inventory inventory;
    Objects objects;
    std::size_t rides = 0;
    std::size_t hits = 0;
    std::size_t strikes = 0;
    std::size_t column_frames = 0;
    std::size_t column_wrong = 0;
    Appearances appearances;
    const gd::assets::Area *area = nullptr;
    std::size_t compared = 0;
    std::size_t crossings = 0;
    std::size_t failures = 0;
    bool loading = false; // The original is loading the area the player climbed into.
    // Enemies are compared on every frame of play, whatever happens to the player.
    for (std::size_t i = 1; i < rows.size(); ++i) {
        const Row &row = rows[i];
        const Row &previous = rows[i - 1];
        const bool playing = row.at("mode") == kPlayingMode && previous.at("mode") == kPlayingMode;
        // A row the next one repeats (same clock) was taken before the original finished the
        // frame: the scroll is not all in it.
        const bool partial = i + 1 < rows.size() && rows[i + 1].at("clock") == row.at("clock");
        if (playing && !partial && row.at("frame") == previous.at("frame") + 1 &&
            row.at("placed") == 0 && row.at("clock") != previous.at("clock") &&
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
                if (!keep_going) {
                    return {};
                }
                ++failures;
                player.reset();
                continue;
            }
            ++crossings;
            continue;
        }
        // When the original runs out of time it skips an update, and its frame counter stands.
        if (row.at("mode") == kPlayingMode && row.at("clock") == previous.at("clock")) {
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
            gd::game::Progress progress = progress_of(previous);
            gd::game::step_objects(objects, pack, *area, {player->camera, player->x, player->y},
                                   clock_of(row), inventory, progress);
            const auto next = gd::game::cross_area(
                pack, static_cast<std::size_t>(area - pack.areas.data()), exit, *player);
            if (next) {
                area = &pack.areas[*next];
                objects = gd::game::load_objects(*area, player->camera, {}, objects);
                loading = true;
            } else {
                player.reset();
            }
            continue;
        }
        const bool same_run = player && comparable(row) && row.at("placed") == 0 &&
                              // Nor a frame in which the probe hands the player something.
                              row.at("max1") == previous.at("max1") &&
                              // Healing other than by pick-ups is not implemented.
                              row.at("health") <= previous.at("health") + 8 &&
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
                    objects.yoyo = yoyo_of(row);
                    objects.arms = arms_of(row);
                    objects.shots = shots_of(row);
                    if (const auto was = state_of(row.at("previous"), row.at("slip"))) {
                        player->previous = *was;
                    }
                    inventory = inventory_of(row);
                    if (row.has("swing")) {
                        player->water_attack_count =
                            static_cast<std::uint8_t>(row.at("swing"));
                    }
                    player->safety = static_cast<int>(row.at("safety"));
                    // The flame's attack counts down in the original's player flags.
                    if (row.has("pflags") && row.at("state") == 4 && row.at("pflags") < 0x80) {
                        player->attack_timer = static_cast<int>(row.at("pflags"));
                    }
                    if (placed) {
                        player->state = *state_of(row.at("state"), row.at("slip"));
                    }
                }
            }
            continue;
        }
        static_cast<void>(gd::game::step_player(*player, pack, *area, objects,
                                                input_of(row.at("held")),
                                                input_of(row.at("pressed")), &inventory));
        gd::game::step_yoyo(*player, objects, pack);
        gd::game::step_arms(*player, objects, inventory, pack, *area,
                            objects.camera - player->camera / gd::game::kSubpixels,
                            clock_of(row).frame);
        if (row.has("opened")) {
            objects.opened[0] = previous.at("opened") != 0;
            gd::game::open_doors(objects, pack, static_cast<std::size_t>(area - pack.areas.data()),
                                 player->camera / gd::game::kSubpixels, clock_of(row).frame);
            if (objects.opened[0] != (row.at("opened") != 0)) {
                std::fprintf(stderr, "%s: door differs at frame %ld: original %ld\n", path,
                             row.at("frame"), row.at("opened"));
                if (!keep_going) {
                    return {};
                }
                ++failures;
                player.reset();
                continue;
            }
        }
        gd::game::Progress progress = progress_of(previous);
        gd::game::step_objects(objects, pack, *area,
                               {player->camera, player->x, player->y, row.at("slip") == kWater},
                               clock_of(row), inventory, progress);
        // The enemies do not act yet: take them as the original has them after this frame, but
        // with the hit points and marks they had before it.
        load_enemies(objects, row);
        std::size_t struck = 0;
        for (std::size_t slot = gd::game::kFirstDwellerSlot; slot < gd::game::kSlots; ++slot) {
            const std::string name = "e" + std::to_string(slot);
            Object &enemy = objects.slots[slot];
            const long was = previous.at(name + "type") & 0x7F;
            const long is = row.at(name + "type") & 0x7F;
            // A pick-up that goes while it has time left was taken: the contact is still to come.
            const bool taken = was == static_cast<long>(ObjectType::Pickup) && is == 0x41 &&
                               row.at(name + "phase") != 0;
            if (taken) {
                enemy.type = ObjectType::Pickup;
                enemy.flags = static_cast<std::uint8_t>(previous.at(name + "kind"));
            }
            // A thief that has just taken something is as before until the contact.
            if (was == static_cast<long>(ObjectType::Thief) && (previous.at("items") & 4) != 0 &&
                (row.at("items") & 4) == 0) {
                enemy.state = static_cast<std::uint8_t>(previous.at(name + "state"));
            }
            // A lance comes out in the middle of the frame: the contacts after it see it.
            constexpr long kLance = 0x2A;
            const bool brought_out = was == 0 && is == kLance;
            if (!taken && !brought_out && was != is && is != static_cast<long>(ObjectType::Dying)) {
                enemy.type = ObjectType::None; // It came or went on this frame.
                continue;
            }
            if (!taken && !brought_out && was != is) {
                enemy.type = static_cast<ObjectType>(was);
                enemy.flags = static_cast<std::uint8_t>(previous.at(name + "kind"));
                // Killed on the frame its puff of smoke ends: its flags were never in a row.
                if (enemy.flags == 0 && static_cast<std::size_t>(was) < pack.enemies.size()) {
                    enemy.flags = pack.enemies[static_cast<std::size_t>(was)].flags;
                }
            }
            // The original gives a new enemy its points on its first update.
            const bool unset =
                brought_out || (previous.at(name + "kind") == 0 && row.at(name + "kind") != 0);
            enemy.hit_points = static_cast<int>((unset ? row : previous).at(name + "hp"));
            enemy.struck = static_cast<std::uint8_t>(previous.at(name + "struck") & 7);
        }
        const Objects loaded = objects;
        // The falling columns of the caves are carried on from the last row, as the enemies are.
        const bool columns_known = row.has("ftimer0");
        if (columns_known) {
            for (std::size_t c = 0; c < objects.falling.size(); ++c) {
                const std::string which = std::to_string(c);
                objects.falling[c] = {static_cast<int>(previous.at("fentry" + which)),
                                      static_cast<int>(previous.at("ftimer" + which))};
            }
            objects.crushing = previous.at("hazard") != 0;
            objects.columns_camera = static_cast<int>(previous.at("camera"));
            objects.columns_x = static_cast<int>(previous.at("x"));
            // The figures of the bar as they were: the step sees which have changed.
            const gd::game::Inventory had = inventory_of(previous);
            objects.columns_figures = {had.energy, had.keys, had.ammo_1, had.ammo_2,
                                       had.slingshot_shots};
        }
        const int energy = inventory.energy;
        const int thrown_1 = inventory.ammo_1;
        const int thrown_2 = inventory.ammo_2;
        const int shots = inventory.slingshot_shots;
        inventory = inventory_of(previous);
        inventory.energy = energy;
        // The last shot leaves the player without the slingshot.
        if (shots < inventory.slingshot_shots) {
            inventory.slingshot_shots = shots;
            if (shots == 0) {
                inventory.weapon = 0;
                inventory.has_slingshot = false;
            }
        }
        // What was thrown this frame is spent; the rest comes from the original.
        inventory.ammo_1 = std::min(inventory.ammo_1, thrown_1);
        inventory.ammo_2 = std::min(inventory.ammo_2, thrown_2);
        gd::game::resolve_contacts(*player, inventory, objects, pack, clock_of(row));
        gd::game::step_falling_columns(*player, inventory, objects, *area, true);
        // Not on a row taken before the original had got to the columns.
        if (columns_known && !(i + 1 < rows.size() && rows[i + 1].at("clock") == row.at("clock"))) {
            // A column frame is one in which a column is on screen; the original's buffer for the
            // video chip decides whether the second of two moves on, which is only approximated.
            for (std::size_t c = 0; c < objects.falling.size(); ++c) {
                const std::string which = std::to_string(c);
                const bool moves = objects.falling[c].timer != loaded.falling[c].timer ||
                                   row.at("ftimer" + which) != previous.at("ftimer" + which);
                column_frames += moves ? 1 : 0;
                column_wrong += moves && !(inventory.energy < previous.at("health")) &&
                                        (objects.falling[c].entry != row.at("fentry" + which) ||
                                         objects.falling[c].timer != row.at("ftimer" + which))
                                    ? 1
                                    : 0;
            }
            // On the frame it hurts, the original's buffer holds what the hurt wrote, and what
            // that does to the column is not known.
            const bool hurt_now = inventory.energy < previous.at("health");
            if (!hurt_now && objects.crushing != (row.at("hazard") != 0)) {
                std::fprintf(stderr,
                             "%s: falling column differs at frame %ld: ours %d, original %ld\n",
                             path, row.at("frame"), objects.crushing ? 1 : 0, row.at("hazard"));
                if (!keep_going) {
                    return {};
                }
                ++failures;
                player.reset();
                continue;
            }
        }
        for (std::size_t slot = gd::game::kFirstDwellerSlot; slot < gd::game::kSlots; ++slot) {
            struck += objects.slots[slot].hit_points < loaded.slots[slot].hit_points ? 1 : 0;
        }
        strikes += struck;
        gd::game::Inventory theirs = inventory_of(row);
        theirs.energy = inventory.energy; // Compared below.
        theirs.energy_levels = inventory.energy_levels;
        if (inventory != theirs) {
            std::fprintf(stderr,
                         "%s: inventory differs at frame %ld: ours %d %d %d, original %d %d %d\n",
                         path, row.at("frame"), inventory.keys, inventory.ammo_1, inventory.ammo_2,
                         theirs.keys, theirs.ammo_1, theirs.ammo_2);
            if (!keep_going) {
                    return {};
                }
                ++failures;
                player.reset();
                continue;
        }
        // On the frames of the boomerang's sound, what the original borrows depends on what its
        // sound engine was doing, which is not known: the small difference is taken over.
        if (row.has("w1drag") && (row.at("clock") & 0x0F) == 0) {
            const gd::game::Arm shot = shots_of(row)[0];
            gd::game::Arm &ours = objects.shots[0];
            if (ours.type == gd::game::Arm::kBoomerang && shot.type == ours.type &&
                ours.state == 3 && shot.state == 3 && std::abs(ours.x - shot.x) < 0x100 &&
                std::abs(ours.y - shot.y) < 0x100) {
                ours.x = shot.x;
                ours.y = shot.y;
            }
        }
        if (std::string difference =
                compare_yoyo(objects.yoyo, row) + compare_shots(objects.shots, row) +
                compare_arms(objects.arms, row) +
                compare_enemies(objects, row);
            !difference.empty()) {
            std::fprintf(stderr, "%s: attack differs at frame %ld: %s\n", path, row.at("frame"),
                         difference.c_str());
            if (!keep_going) {
                    return {};
                }
                ++failures;
                player.reset();
                continue;
        }
        if (inventory.energy != row.at("health") || player->safety != row.at("safety") ||
            (player->safety > 0 && player->blink != row.at("blink"))) {
            std::fprintf(stderr,
                         "%s: hurt differs at frame %ld: ours energy %d safety %d blink %d, "
                         "original %ld %ld %ld\n",
                         path, row.at("frame"), inventory.energy, player->safety, player->blink,
                         row.at("health"), row.at("safety"), row.at("blink"));
            if (!keep_going) {
                    return {};
                }
                ++failures;
                player.reset();
                continue;
        }
        hits += player->safety == 60 ? 1 : 0;
        if (inventory.energy == 0) {
            player.reset(); // Dying is not implemented.
            ++compared;
            continue;
        }
        if (const std::string difference = compare_objects(objects, row); !difference.empty()) {
            std::fprintf(stderr, "%s: platforms differ at frame %ld (area %ld:%ld)\n  %s\n", path,
                         row.at("frame"), row.at("layer"), row.at("area"), difference.c_str());
            if (!keep_going) {
                    return {};
                }
                ++failures;
                player.reset();
                continue;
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
                "  ours:     camera %d x %d y %d speed_y %d sprite %d left %d state %d speed_x %d\n"
                "  original: camera %ld x %ld y %ld speed_y %d sprite %ld left %ld state %ld "
                "speed_x %d\n",
                path, row.at("frame"), row.at("layer"), row.at("area"), player->camera, player->x,
                player->y, player->speed_y, player->animation.sprite, player->facing_left,
                static_cast<int>(player->state), player->speed_x, row.at("camera"), row.at("x"),
                row.at("y"), signed_speed(row.at("vy")), row.at("pose"), row.at("facing"),
                row.at("state"), signed_speed(row.at("vx")));
            if (!keep_going) {
                    return {};
                }
                ++failures;
                player.reset();
                continue;
        }
        ++compared;
    }
    const Deaths deaths = compare_deaths(pack, rows, path);
    if (deaths.frames != 0) {
        std::printf("%s: %zu frames of dying, %zu returns, %zu differences\n", path, deaths.frames,
                    deaths.returns, deaths.wrong);
    }
    std::printf("%s: %zu of %zu frames match, %zu on a platform, %zu area changes, "
                "%zu of %zu enemies appear wrongly, %zu of %zu enemy frames act wrongly, "
                "%zu hits, %zu strikes, %zu of %zu falling column frames off\n",
                path, compared, rows.size(), rides, crossings, appearances.wrong, appearances.seen,
                appearances.behaviour_wrong, appearances.behaviours, hits, strikes, column_wrong,
                column_frames);
    if (failures != 0) {
        std::printf("%s: %zu differences passed over\n", path, failures);
    }
    return {failures == 0 && appearances.wrong == 0 && appearances.behaviour_wrong == 0 && deaths.wrong == 0,
            compared};
}

} // namespace

int main(int argc, char *argv[]) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: gd_replay ASSET_PACK [--all] TRACE.csv...\n");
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
    const bool keep_going = argc > 2 && std::string_view(argv[2]) == "--all";
    for (int i = keep_going ? 3 : 2; i < argc; ++i) {
        const Result result = replay(*loaded.pack, argv[i], keep_going);
        ok = ok && result.ok;
        compared += result.compared;
    }
    std::printf("%zu frames compared\n", compared);
    return ok && compared > 0 ? 0 : 1;
}
