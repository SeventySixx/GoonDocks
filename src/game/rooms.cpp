#include "game/rooms.hpp"

#include "game/world.hpp"

#include <algorithm>
#include <array>
#include <cstdlib>

namespace gd::game {
constexpr int kFinaleTune = 3;

std::uint8_t room_tune(const Visit &visit) {
    constexpr std::uint8_t kFirstTune = 0x3E;
    constexpr std::uint8_t kSecondTune = 0x41;
    return visit.tune == kFinaleTune ? static_cast<std::uint8_t>(Sound::Finale)
           : visit.tune == 2         ? kSecondTune
           : visit.tune == 1         ? kFirstTune
                                     : 0;
}

namespace {

constexpr int kFramesPerCharacter = 6;

// What a view holds, by the original's number.
constexpr int kFirstTalker = 0x80;
constexpr int kFirstKeyHolder = 0xC0;
constexpr int kFirstBombBox = 0xC4;
constexpr int kFirstFireBox = 0xC8;
constexpr int kBoomerang = 0xCC;
constexpr int kSlingshot = 0xCD;
constexpr int kFirstPrisoner = 0xE0;
constexpr int kFirstLock = 0xE6;
constexpr int kAnnie = 0xEF;
constexpr std::uint8_t kAllRescued = 0x3F;
constexpr int kFirstLocator = 0xF0;
constexpr int kFirstEquipment = 8; // Below it the tools.

constexpr int kKeysPerHolder = 2;
constexpr int kMostKeys = 8;
constexpr int kPerBox = 5;
constexpr int kSlingshotShots = 0x28;

constexpr int kCannotUse = 0x10;
constexpr int kNothingHere = 0x11;
constexpr int kStruckTalker = 0x14;
constexpr int kUseHammer = 0x19;
constexpr int kUseLadder = 0x1A;
constexpr int kHealed = 0x59;
constexpr int kNoMoreLives = 0x5B;
constexpr int kStruckWithHammer = 0x5C;
constexpr int kKeyHolderTaken = 0x2E;
constexpr int kBombBoxTaken = 0x32;
constexpr int kFireBoxTaken = 0x33;
constexpr int kBoomerangTaken = 0x35;
constexpr int kLocatorTaken = 0x36;
constexpr int kSlingshotTaken = 0x42;
// For each tool and piece of equipment.
constexpr std::array<std::uint8_t, 13> kToolMessages{0x01, 0x30, 0x2F, 0x31, 0x01, 0x2D, 0x2C,
                                                     0x2B, 0x3B, 0x38, 0x39, 0x3A, 0x37};

[[nodiscard]] bool has(std::uint8_t mask, int bit) {
    return (mask >> bit & 1) != 0;
}

void add(std::uint8_t &mask, int bit) {
    mask = static_cast<std::uint8_t>(mask | 1U << bit);
}

void say(Visit &visit, int message) {
    visit.message = message;
    visit.typed = 0;
    visit.wait = kFramesPerCharacter - 1; // The first one comes on the next frame.
}

// Both boxes make the sub-weapons usable; with only one of the two kinds, it is chosen.
void choose_box(Inventory &inventory) {
    const bool bombs = inventory.max_ammo_1 > 0;
    const bool fire = inventory.max_ammo_2 > 0;
    if (bombs != fire) {
        inventory.sub_weapon = bombs ? 1 : 2;
    }
}

[[nodiscard]] bool owned(int item, const Inventory &inventory) {
    if (item >= kFirstLocator) {
        return has(inventory.locator, item - kFirstLocator);
    }
    if (item >= kFirstPrisoner) {
        return false;
    }
    if (item == kSlingshot) {
        return inventory.has_slingshot;
    }
    if (item == kBoomerang) {
        return inventory.has_boomerang;
    }
    if (item >= kFirstFireBox) {
        return item < kBoomerang && has(inventory.fire_boxes, item - kFirstFireBox);
    }
    if (item >= kFirstBombBox) {
        return has(inventory.bomb_boxes, item - kFirstBombBox);
    }
    if (item >= kFirstKeyHolder) {
        return has(inventory.key_holders, item - kFirstKeyHolder);
    }
    if (item >= kFirstEquipment) {
        return has(inventory.equipment, item - kFirstEquipment);
    }
    return item != 0 && has(inventory.tools, item);
}

// Whether a thing of this number can be held at all.
[[nodiscard]] bool is_thing(int item) {
    return item < static_cast<int>(kToolMessages.size()) ||
           (item >= kFirstKeyHolder && item <= kSlingshot) || item >= kFirstLocator;
}

void take(Visit &visit, Inventory &inventory) {
    if (!can_take(visit, inventory)) {
        say(visit, kNothingHere);
        visit.sounds.play(Sound::CannotUse);
        return;
    }
    visit.sounds.play(Sound::Taken);
    const int item = visit.item;
    if (item >= kFirstLocator) {
        add(inventory.locator, item - kFirstLocator);
        visit.found_again = false;
        say(visit, kLocatorTaken);
    } else if (item == kSlingshot) {
        inventory.slingshot_shots = kSlingshotShots;
        inventory.has_slingshot = true;
        say(visit, kSlingshotTaken);
    } else if (item == kBoomerang) {
        inventory.has_boomerang = true;
        say(visit, kBoomerangTaken);
    } else if (item >= kFirstFireBox) {
        add(inventory.fire_boxes, item - kFirstFireBox);
        inventory.max_ammo_2 += kPerBox;
        inventory.ammo_2 = inventory.max_ammo_2;
        choose_box(inventory);
        say(visit, kFireBoxTaken);
    } else if (item >= kFirstBombBox) {
        add(inventory.bomb_boxes, item - kFirstBombBox);
        inventory.max_ammo_1 += kPerBox;
        inventory.ammo_1 = inventory.max_ammo_1;
        choose_box(inventory);
        say(visit, kBombBoxTaken);
    } else if (item >= kFirstKeyHolder) {
        add(inventory.key_holders, item - kFirstKeyHolder);
        if (inventory.max_keys < kMostKeys) {
            inventory.max_keys += kKeysPerHolder;
            inventory.keys = inventory.max_keys;
        }
        add(inventory.tools, 4);
        say(visit, kKeyHolderTaken);
    } else if (item < static_cast<int>(kToolMessages.size())) {
        if (item >= kFirstEquipment) {
            add(inventory.equipment, item - kFirstEquipment);
        } else if (item > 0) {
            add(inventory.tools, item);
        }
        say(visit, kToolMessages[static_cast<std::size_t>(item)]);
    }
}

// Brings what was out of sight into it; if the player has it already, there is nothing.
void reveal(Visit &visit, const Inventory &inventory) {
    // A piece of the locator is found again where it was hit for, and can be taken again.
    const bool again = visit.item >= kFirstLocator;
    if ((!is_thing(visit.item) && visit.item < kFirstPrisoner) ||
        (!again && owned(visit.item, inventory))) {
        say(visit, kNothingHere);
        return;
    }
    visit.has_item = true;
    visit.found_again = again;
    visit.flags = static_cast<std::uint8_t>(visit.flags & ~assets::kFlagHidden);
    visit.sounds.play(Sound::Found);
}

// The patch of each kind of room starts a group of five: one for each kind of secret, and the last
// for a locked thing once opened.
[[nodiscard]] int patch_of(const Visit &visit, const assets::AssetPack &pack, int number) {
    constexpr std::array<int, 5> kFirstPatch{0, 5, 10, 15, 21};
    constexpr int kFirstRoomKind = 0x0C;
    const int kind = pack.interiors.rooms[visit.room].graphics_set - kFirstRoomKind;
    const int patch = kFirstPatch[static_cast<std::size_t>(std::clamp(kind, 0, 4))] + number;
    return patch < static_cast<int>(pack.interiors.patches.size()) ? patch : -1;
}

// A secret is something locked, or a way up: open, or one that takes a ladder.
void find_secret(Visit &visit, const assets::AssetPack &pack) {
    visit.secret = visit.flags & assets::kSecretKind;
    visit.patch = patch_of(visit, pack, visit.secret);
    visit.patch_place = visit.secret;
    visit.sounds.play(Sound::Found);
    if (visit.secret == 0) {
        visit.locked = Visit::Locked::Thing;
    } else if (visit.secret == 1) {
        visit.ladder_spot = assets::kLadderHigh;
    } else if (visit.secret == 2) {
        visit.up_open = true;
    } else {
        visit.ladder_spot = assets::kLadderLow;
    }
}

void strike(Visit &visit, const assets::AssetPack &pack, Inventory &inventory,
            const assets::RoomView &view) {
    constexpr int kReach = 16;
    constexpr int kHitsToTell = 5;
    constexpr std::uint8_t kCandle = 7;
    constexpr std::uint8_t kCandleSprite = 0x98;
    constexpr std::uint8_t kHealerSprite = 0xA8;
    const bool hammer = visit.hammer;
    visit.hammer = false;
    visit.mode = Visit::Mode::Menu;
    visit.sounds.play(hammer ? Sound::HammerSwing : Sound::Swing);
    if (std::abs(view.target_x - visit.cursor_x) >= kReach ||
        std::abs(view.target_y - visit.cursor_y) >= kReach) {
        say(visit, kNothingHere);
        return;
    }
    // People only speak, but one of them gives way.
    if (view.greeting != assets::kNoMessage) {
        visit.sounds.play(Sound::Struck);
        if (view.item == kFirstTalker && ++visit.hits == kHitsToTell) {
            visit.hits = 0;
            visit.item = kCandle;
            visit.item_sprite = kCandleSprite;
            reveal(visit, inventory);
            return;
        }
        if (view.occupant_sprite == kHealerSprite) {
            inventory.healer_hit = true;
        }
        say(visit, hammer ? kStruckWithHammer : kStruckTalker);
        return;
    }
    const bool needs_hammer = (visit.flags & assets::kFlagHammer) != 0;
    if ((visit.flags & assets::kFlagHidden) == 0 || needs_hammer != hammer) {
        say(visit, kNothingHere);
    } else if (needs_hammer && (visit.flags & assets::kFlagSecret) != 0) {
        visit.flags = static_cast<std::uint8_t>(visit.flags & ~assets::kFlagSecret);
        find_secret(visit, pack);
    } else if (visit.secret >= 0) {
        say(visit, kNothingHere);
    } else {
        reveal(visit, inventory);
    }
}

// What the key opens: a Goonie's cage, or a thing with something in it.
void unlock(Visit &visit, const assets::AssetPack &pack, Inventory &inventory,
            const assets::RoomView &view) {
    --inventory.keys;
    visit.sounds.play(Sound::Unlocked);
    if (visit.locked == Visit::Locked::Prisoner) {
        const int goonie = view.item - kFirstPrisoner;
        add(inventory.rescued, goonie);
        add(inventory.locator, goonie);
        ++inventory.energy_levels;
        inventory.energy = inventory.max_energy();
        visit.occupant_sprite = 0;
        say(visit, view.unlock_message);
    } else {
        constexpr int kOpened = 4; // Of the patches of a kind of room.
        visit.patch = patch_of(visit, pack, kOpened);
        visit.patch_place = 0;
        if (view.unlocked_item != assets::kNoItem) {
            visit.item = view.unlocked_item;
            reveal(visit, inventory);
        } else if (view.unlock_message != assets::kNoMessage) {
            say(visit, view.unlock_message);
        }
    }
    visit.locked = Visit::Locked::Nothing;
}

void use(Tool tool, Visit &visit, const assets::AssetPack &pack, Inventory &inventory,
         const assets::RoomView &view) {
    switch (tool) {
    case Tool::Candle:
        if (view.dark && !visit.lit) {
            visit.lit = true;
            visit.sounds.play(Sound::ToolUsed);
            return;
        }
        break;
    case Tool::Hammer:
        visit.hammer = true;
        visit.command = static_cast<int>(Command::Hit);
        say(visit, kUseHammer);
        visit.sounds.play(Sound::ToolUsed);
        return;
    case Tool::Ladder: {
        // A secret still to be found hides the place for it, except behind one kind of wall.
        constexpr std::uint8_t kLockedWall = assets::kFlagSecret | assets::kFlagGlasses;
        const bool hidden = (view.flags & assets::kFlagSecret) != 0 && view.flags != kLockedWall &&
                            visit.secret <= 0;
        if (!hidden && visit.ladder_spot != assets::kLadderNone) {
            visit.ladder = visit.ladder_spot;
            visit.up_open = true;
            say(visit, kUseLadder);
            visit.sounds.play(Sound::ToolUsed);
            return;
        }
        break;
    }
    case Tool::Key:
        if (visit.locked != Visit::Locked::Nothing && inventory.keys > 0) {
            if (view.item != kAnnie) {
                unlock(visit, pack, inventory, view);
                return;
            }
            // Her door does not use up the key, and opens only once all the others are free.
            if (inventory.rescued == kAllRescued) {
                visit.finale = Finale{};
                visit.sounds.play(Sound::Annie);
                return;
            }
        }
        break;
    case Tool::Glasses:
        if (visit.secret < 0 && (visit.flags & assets::kFlagGlasses) != 0 &&
            (visit.flags & assets::kFlagSecret) != 0) {
            find_secret(visit, pack);
            return;
        }
        break;
    case Tool::Transceiver:
        say(visit, pack.interiors.rooms[visit.room].hint);
        visit.sounds.play(Sound::ToolUsed);
        return;
    case Tool::DivingSuit:
        if (std::any_of(view.exits.begin(), view.exits.end(), [](const assets::Exit &exit) {
                return exit.opening == assets::Opening::Pool;
            })) {
            visit.diving = true;
            inventory.weapon = kDivingWeapon;
            visit.sounds.play(Sound::ToolUsed);
            return;
        }
        break;
    }
    say(visit, kCannotUse);
    visit.sounds.play(Sound::CannotUse);
}

// A tool's bit among those taken: the first of the menu has the highest.
[[nodiscard]] bool has_tool(const Inventory &inventory, int page, int slot) {
    const int number = page * kToolsPerPage + slot;
    return number < static_cast<int>(assets::kToolLabels) && has(inventory.tools, 7 - number);
}

// The first tool owned on a page from a slot on, going round; -1 if the page has none.
[[nodiscard]] int find_tool(const Inventory &inventory, int page, int slot) {
    for (int i = 0; i < kToolsPerPage; ++i) {
        const int candidate = (slot + i) % kToolsPerPage;
        if (has_tool(inventory, page, candidate)) {
            return candidate;
        }
    }
    return -1;
}

void open_tools(Visit &visit, const Inventory &inventory) {
    for (int page = 0; page < 2; ++page) {
        const int slot = find_tool(inventory, page, 0);
        if (slot >= 0) {
            visit.mode = Visit::Mode::Tools;
            visit.tool_page = page;
            visit.tool_slot = slot;
            return;
        }
    }
    say(visit, kNothingHere);
    visit.sounds.play(Sound::CannotUse);
}

void step_tools(Visit &visit, Inventory &inventory, InputFrame pressed){
    if (pressed.held(Button::Start)) {
        visit.mode = Visit::Mode::Menu;
    } else if (pressed.held(Button::B)) {
        const int other = 1 - visit.tool_page;
        if (find_tool(inventory, other, 0) >= 0) {
            visit.tool_page = other;
        }
        visit.tool_slot = find_tool(inventory, visit.tool_page, 0);
    } else if (pressed.held(Button::A)) {
        visit.mode = Visit::Mode::Use;
    } else if (pressed.held(Button::Down) || pressed.held(Button::Up)) {
        // Both go the same way round.
        visit.tool_slot = find_tool(inventory, visit.tool_page, visit.tool_slot + 1);
        visit.sounds.play(Sound::MenuMove);
    }
}

void step_hit(Visit &visit, const assets::AssetPack &pack, Inventory &inventory,
              const assets::RoomView &view, InputFrame held, InputFrame pressed) {
    constexpr int kLeft = 0x67;
    constexpr int kRight = 0xD8;
    constexpr int kTop = 0x27;
    constexpr int kBottom = 0x90;
    // One direction at a time, and no hitting on the move.
    if (held.held(Button::Right)) {
        visit.cursor_x = std::min(visit.cursor_x + 1, kRight);
    } else if (held.held(Button::Left)) {
        visit.cursor_x = std::max(visit.cursor_x - 1, kLeft);
    } else if (held.held(Button::Down)) {
        visit.cursor_y = std::min(visit.cursor_y + 1, kBottom);
    } else if (held.held(Button::Up)) {
        visit.cursor_y = std::max(visit.cursor_y - 1, kTop);
    } else if (pressed.held(Button::A)) {
        strike(visit, pack, inventory, view);
    }
}

// The rooms have two tunes, and the finale its own: a change of view starts another one.
void tune_in(Visit &visit, const assets::AssetPack &pack) {
    const auto &second = pack.sound.second_tune_views;
    const bool other = std::find(second.begin(), second.end(), visit.character) != second.end();
    const int tune = visit.character == assets::kFinaleView ? kFinaleTune : other ? 2 : 1;
    if (tune == visit.tune && tune != kFinaleTune) {
        return;
    }
    visit.tune = tune;
    visit.sounds.play(Sound::Silence);
    visit.sounds.play(room_tune(visit));
}

} // namespace

bool can_take(const Visit &visit, const Inventory &inventory) {
    return visit.has_item && is_thing(visit.item) &&
           (visit.found_again || !owned(visit.item, inventory));
}

void look_at(Visit &visit, const assets::AssetPack &pack, Inventory &inventory,
             std::uint8_t character) {
    constexpr std::uint8_t kHealerSprite = 0xA8;
    constexpr std::array<std::uint8_t, 2> kLifeRooms{0x47, 0x4A};
    const Visit before = visit;
    visit = {};
    visit.room = before.room;
    visit.frames = before.frames;
    visit.character = character;
    visit.tune = before.tune;
    visit.sounds = before.sounds;
    const assets::RoomView *view = find_view(pack, character);
    if (view == nullptr) {
        return;
    }
    tune_in(visit, pack);
    // The suit comes off in any room, and a room with a pool gives back the yo-yo.
    const bool pool = std::any_of(view->exits.begin(), view->exits.end(), [](const auto &exit) {
        return exit.opening == assets::Opening::Pool;
    });
    if (pool || inventory.weapon == kDivingWeapon) {
        inventory.weapon = 0;
    }
    visit.has_item = view->has_item;
    visit.item = view->item;
    visit.item_sprite = view->item_sprite;
    visit.occupant_sprite = view->occupant_sprite;
    visit.flags = view->flags;
    visit.ladder_spot = view->ladder;
    if (!view->has_item && view->item >= kFirstPrisoner && view->item < kFirstLocator &&
        (view->flags & assets::kFlagSecret) == 0) {
        if (view->item >= kFirstLock) {
            visit.locked = Visit::Locked::Thing;
        } else if (!has(inventory.rescued, view->item - kFirstPrisoner)) {
            visit.locked = Visit::Locked::Prisoner;
        } else {
            visit.occupant_sprite = 0;
        }
    }

    const bool gone = view->has_item && !can_take(visit, inventory);
    std::uint8_t message = gone ? view->farewell : view->greeting;
    if (message == assets::kNoMessage) {
        return;
    }
    if (view->occupant_sprite == kHealerSprite) {
        if (inventory.healer_hit) {
            inventory.energy = inventory.max_energy();
            message = kHealed;
            visit.sounds.play(Sound::Healed);
        }
    } else if (!view->has_item) {
        for (std::size_t i = 0; i < kLifeRooms.size(); ++i) {
            if (visit.room != kLifeRooms[i]) {
                continue;
            }
            if (has(inventory.lives_had, static_cast<int>(i))) {
                message = kNoMoreLives;
            } else {
                add(inventory.lives_had, static_cast<int>(i));
                ++inventory.lives;
                visit.sounds.play(Sound::ExtraLife);
            }
        }
    }
    say(visit, message);
}

bool Visit::typing(const assets::AssetPack &pack) const {
    return message >= 0 && static_cast<std::size_t>(message) < pack.interiors.messages.size() &&
           static_cast<std::size_t>(typed) <=
               pack.interiors.messages[static_cast<std::size_t>(message)].size();
}

std::span<const std::uint8_t> Visit::text(const assets::AssetPack &pack) const {
    if (message < 0 || static_cast<std::size_t>(message) >= pack.interiors.messages.size()) {
        return {};
    }
    const auto &bytes = pack.interiors.messages[static_cast<std::size_t>(message)];
    return std::span(bytes).first(std::min(static_cast<std::size_t>(typed), bytes.size()));
}

void step_room(Visit &visit, const assets::AssetPack &pack, Inventory &inventory, InputFrame held,
               InputFrame pressed) {
    ++visit.frames;
    if (visit.changing > 0) {
        --visit.changing;
    }
    const bool typing = visit.typing(pack);
    if (typing && ++visit.wait == kFramesPerCharacter) {
        visit.wait = 0;
        ++visit.typed;
        // Every character but the space is heard; the codes for lines and pages are not.
        const auto shown = visit.text(pack);
        if (static_cast<std::size_t>(visit.typed) == shown.size() && shown.back() != 0 &&
            shown.back() < assets::kNewPage) {
            visit.sounds.play(Sound::Typing);
        }
    }
    if (visit.finale) {
        const FinaleStep step = step_finale(*visit.finale, pack);
        if (step.enter) {
            visit.character = assets::kFinaleView;
            visit.has_item = false;
            visit.occupant_sprite = 0;
            visit.patch = -1;
            visit.lit = false;
        }
        if (step.cheer) {
            visit.sounds.play(Sound::Cheer);
        }
        if (step.enter) {
            tune_in(visit, pack);
        }
        if (step.message >= 0) {
            say(visit, step.message);
        }
        return;
    }
    // Nothing answers while a message is being typed.
    if (typing) {
        return;
    }
    const assets::RoomView *view = find_view(pack, visit.character);
    if (view == nullptr) {
        return;
    }
    switch (visit.mode) {
    case Visit::Mode::Take:
        // The command runs on the frame after the press that chose it.
        visit.mode = Visit::Mode::Menu;
        take(visit, inventory);
        return;
    case Visit::Mode::Use:
        visit.mode = Visit::Mode::Menu;
        use(static_cast<Tool>(visit.tool_page * kToolsPerPage + visit.tool_slot), visit, pack,
            inventory, *view);
        return;
    case Visit::Mode::Way:
        if (pressed.held(Button::Start)) {
            visit.mode = Visit::Mode::Menu;
        }
        return;
    case Visit::Mode::Hit:
        step_hit(visit, pack, inventory, *view, held, pressed);
        return;
    case Visit::Mode::Tools:
        step_tools(visit, inventory, pressed);
        return;
    case Visit::Mode::Menu:
        break;
    }
    if (pressed.held(Button::A)) {
        visit.message = -1;
        switch (static_cast<Command>(visit.command)) {
        case Command::Go:
            visit.mode = Visit::Mode::Way;
            break;
        case Command::Hit:
            visit.mode = Visit::Mode::Hit;
            visit.cursor_x = 0x80;
            visit.cursor_y = 0x80;
            break;
        case Command::Take:
            visit.mode = Visit::Mode::Take;
            break;
        case Command::Tools:
            open_tools(visit, inventory);
            break;
        }
    } else if (pressed.held(Button::Down)) {
        visit.command = (visit.command + 1) % kCommands;
        visit.sounds.play(Sound::MenuMove);
    } else if (pressed.held(Button::Up)) {
        visit.command = (visit.command + kCommands - 1) % kCommands;
        visit.sounds.play(Sound::MenuMove);
    }
}

} // namespace gd::game
