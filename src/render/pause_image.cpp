#include "render/pause_image.hpp"

#include "core/screen.hpp"
#include "game/level.hpp"
#include "render/picture_image.hpp"
#include "render/sprite_image.hpp"

#include <algorithm>

namespace gd {
namespace {

constexpr std::uint8_t kBlack = 0x0F;
constexpr std::uint16_t kPointerTile = 0x176; // Tile $77 of the sprite table, with its pair.
constexpr int kSpriteColors = 32;
constexpr std::uint8_t kPlayerMark = 0x5E;
constexpr std::size_t kLivesCell = 0x139; // One digit, the last of the number.
constexpr int kBackLayers = 2;            // Layers 2 and 3 lie further along the map.
constexpr int kBackShift = 7;
constexpr std::size_t kCurrentSubWeapon = 2; // Added to the sub-weapon and to the shoes among the
constexpr std::size_t kCurrentShoes = 5;     // stamps of what is in use,
constexpr std::size_t kCurrentSuit = 8;      // where the suit comes last.

void put(std::vector<std::uint8_t> &screen, const assets::Stamp &stamp) {
    for (const assets::Cell &cell : stamp) {
        screen[cell.offset] = cell.value;
    }
}

[[nodiscard]] bool bit(unsigned mask, std::size_t number) {
    return (mask >> number & 1U) != 0;
}

// Draws what the player has, what is in use and the map.
void compose(const assets::PauseScreen &pause_screen, const game::Pause &pause,
             const game::Inventory &inventory, const assets::Area &area, const game::Player &player,
             std::vector<std::uint8_t> &screen) {
    const auto &stamps = pause_screen.stamps;
    const auto stamp = [&](std::size_t number) { put(screen, stamps[number]); };
    const auto owned = [&](std::size_t first, std::size_t count, unsigned mask) {
        for (std::size_t i = 0; i < count; ++i) {
            if (bit(mask, i)) {
                stamp(first + i);
            }
        }
    };
    const auto choices = [&inventory](int first, int count) {
        unsigned mask = 0;
        for (int i = 0; i < count; ++i) {
            mask |= game::owns(inventory, first + i) ? 1U << i : 0U;
        }
        return mask;
    };
    const unsigned tools = inventory.tools;
    const unsigned equipment = inventory.equipment;
    owned(assets::kStampWeapons, 3, choices(0, 3));
    owned(assets::kStampSubWeapons, 2, choices(3, 2));
    owned(assets::kStampShoes, 3, choices(5, 3));
    owned(assets::kStampTools, 6, tools >> 1);
    // Two pieces of equipment, the fifth and the candle.
    owned(assets::kStampEquipment, 4,
          (equipment & 3U) | (equipment >> 2 & 4U) | ((tools & 0x80U) != 0 ? 8U : 0U));
    owned(assets::kStampGoonies, 6, inventory.rescued);

    if (inventory.weapon == game::kDivingWeapon) {
        // The original shows the suit and the bombs, whatever else is in use.
        stamp(assets::kStampCurrent + kCurrentSuit);
        stamp(assets::kStampCurrent + kCurrentSubWeapon + 1);
    } else {
        stamp(assets::kStampCurrent + static_cast<std::size_t>(inventory.weapon));
        if (inventory.sub_weapon > 0) {
            stamp(assets::kStampCurrent +
                  static_cast<std::size_t>(inventory.sub_weapon) + kCurrentSubWeapon);
        }
        stamp(assets::kStampCurrent + static_cast<std::size_t>(inventory.shoes) + kCurrentShoes);
    }
    screen[kLivesCell] = static_cast<std::uint8_t>(inventory.lives % 10 + 1);

    const bool back = (area.layer % 2 != 0) != pause.other_map;
    stamp(back ? assets::kStampBack : assets::kStampFront);
    stamp(back ? assets::kStampBackMap : assets::kStampFrontMap);
    // Goonies found by the locator and not yet freed: two are on the front, four on the back.
    const unsigned missing = inventory.locator & ~inventory.rescued & 0x3FU;
    constexpr unsigned kFrontGoonies = 0x22;
    owned(assets::kStampLocated, 6, missing & (back ? ~kFrontGoonies : kFrontGoonies));
    if (!pause.other_map && area.index < pause_screen.spots.size()) {
        const int world = (player.camera + player.x) / game::kSubpixels;
        const std::size_t cell =
            pause_screen.spots[area.index] + static_cast<std::size_t>(world / kScreenWidth) +
            (area.layer >= kBackLayers ? kBackShift : 0);
        if (cell < screen.size()) {
            screen[cell] = kPlayerMark;
        }
    }
}

} // namespace

IndexedImage draw_pause(const assets::AssetPack &pack, const game::Pause &pause,
                        const game::Inventory &inventory, const assets::Area &area,
                        const game::Player &player) {
    const assets::Picture *base = find_picture(pack, assets::kPausePicture);
    const assets::PauseScreen &pause_screen = pack.pause;
    if (base == nullptr || base->screen.size() != assets::kStaticScreenBytes ||
        pause_screen.stamps.size() != assets::kPauseStamps ||
        pause_screen.cursors.size() != assets::kPauseCursors) {
        return IndexedImage(static_cast<std::size_t>(kScreenWidth) * kScreenHeight, kBlack);
    }
    assets::Picture picture = *base;
    compose(pause_screen, pause, inventory, area, player, picture.screen);
    IndexedImage image = draw_picture(pack, picture);

    const int screen = std::clamp(player.camera / game::kSubpixels / kScreenWidth -
                                      area.first_screen,
                                  0, static_cast<int>(area.screens.size()) - 1);
    const assets::Theme &theme =
        pack.themes[area.screens[static_cast<std::size_t>(screen)].theme];
    const assets::Palette *colors = game::find_palette(pack, theme.palette_ids[area.layer]);
    if (colors != nullptr && colors->colors.size() >= kSpriteColors) {
        const auto &cursor = pause_screen.cursors[static_cast<std::size_t>(pause.choice)];
        assets::Sprite pointer;
        pointer.pieces.push_back({.x = 0, .y = 0, .tile = kPointerTile, .attributes = 0});
        draw_sprite(pointer, game::compose_tiles(pack, theme), *colors, cursor[0], cursor[1] + 1,
                    false, image);
    }
    return image;
}

} // namespace gd
