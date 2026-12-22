#include "game/rooms.hpp"

#include "game/world.hpp"

#include <algorithm>
#include <array>

namespace gd::game {
namespace {

constexpr int kFramesPerCharacter = 6;

// What a view holds, by the original's number.
constexpr int kFirstKeyHolder = 0xC0;
constexpr int kFirstBombBox = 0xC4;
constexpr int kFirstFireBox = 0xC8;
constexpr int kBoomerang = 0xCC;
constexpr int kSlingshot = 0xCD;
constexpr int kFirstPrisoner = 0xE0;
constexpr int kFirstLocator = 0xF0;
constexpr int kFirstEquipment = 8; // Below it the tools.

constexpr int kKeysPerHolder = 2;
constexpr int kMostKeys = 8;
constexpr int kPerBox = 5;
constexpr int kSlingshotShots = 0x28;

constexpr int kNothingHere = 0x11;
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
    visit.wait = 0;
}

// Both boxes make the sub-weapons usable; with only one of the two kinds, it is chosen.
void choose_box(Inventory &inventory) {
    const bool bombs = inventory.max_ammo_1 > 0;
    const bool fire = inventory.max_ammo_2 > 0;
    if (bombs != fire) {
        inventory.sub_weapon = bombs ? 1 : 2;
    }
}

void take(Visit &visit, const assets::RoomView &view, Inventory &inventory) {
    if (!can_take(view, inventory)) {
        say(visit, kNothingHere);
        return;
    }
    const int item = view.item;
    if (item >= kFirstLocator) {
        add(inventory.locator, item - kFirstLocator);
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

} // namespace

bool can_take(const assets::RoomView &view, const Inventory &inventory) {
    if (!view.has_item) {
        return false;
    }
    const int item = view.item;
    if (item >= kFirstLocator) {
        return !has(inventory.locator, item - kFirstLocator);
    }
    if (item >= kFirstPrisoner) {
        return false; // Freed with a key, not taken.
    }
    if (item == kSlingshot) {
        return !inventory.has_slingshot;
    }
    if (item == kBoomerang) {
        return !inventory.has_boomerang;
    }
    if (item >= kFirstFireBox) {
        return item < kBoomerang && !has(inventory.fire_boxes, item - kFirstFireBox);
    }
    if (item >= kFirstBombBox) {
        return !has(inventory.bomb_boxes, item - kFirstBombBox);
    }
    if (item >= kFirstKeyHolder) {
        return !has(inventory.key_holders, item - kFirstKeyHolder);
    }
    if (item >= kFirstEquipment) {
        return item < static_cast<int>(kToolMessages.size()) &&
               !has(inventory.equipment, item - kFirstEquipment);
    }
    return item == 0 || !has(inventory.tools, item);
}

void look_at(Visit &visit, const assets::AssetPack &pack, const Inventory &inventory,
             std::uint8_t character) {
    visit.character = character;
    visit.choosing_way = false;
    visit.command = 0;
    visit.message = -1;
    const assets::RoomView *view = find_view(pack, character);
    if (view == nullptr) {
        return;
    }
    const bool gone = view->has_item && !can_take(*view, inventory);
    const std::uint8_t message = gone ? view->farewell : view->greeting;
    if (message != assets::kNoMessage) {
        say(visit, message);
    }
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

void step_room(Visit &visit, const assets::AssetPack &pack, Inventory &inventory,
               InputFrame pressed) {
    ++visit.frames;
    // The menu does not answer while a message is being typed.
    if (visit.typing(pack)) {
        if (++visit.wait == kFramesPerCharacter) {
            visit.wait = 0;
            ++visit.typed;
        }
        return;
    }
    if (visit.choosing_way) {
        if (pressed.held(Button::Start)) {
            visit.choosing_way = false;
        }
        return;
    }
    if (pressed.held(Button::A)) {
        visit.message = -1;
        const assets::RoomView *view = find_view(pack, visit.character);
        if (visit.command == static_cast<int>(Command::Go)) {
            visit.choosing_way = true;
        } else if (visit.command == static_cast<int>(Command::Take) && view != nullptr) {
            take(visit, *view, inventory);
        }
    } else if (pressed.held(Button::Down)) {
        visit.command = (visit.command + 1) % kCommands;
    } else if (pressed.held(Button::Up)) {
        visit.command = (visit.command + kCommands - 1) % kCommands;
    }
}

} // namespace gd::game
