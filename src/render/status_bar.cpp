#include "render/status_bar.hpp"

#include "core/screen.hpp"
#include "game/level.hpp"
#include "render/sprite_image.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <string_view>

namespace gd {
namespace {

constexpr int kBackgroundTileBase = 256;
constexpr int kSpriteColors = 32;

// Tiles of the original.
constexpr std::uint8_t kFirstDigit = 0x01;
constexpr std::uint8_t kFirstLetter = 0x0B;
constexpr std::uint8_t kBoxSide = 0x48;
constexpr std::array<std::uint8_t, 8> kBoxTop{0x43, 0x47, 0x47, 0x45, 0x43, 0x47, 0x47, 0x45};
constexpr std::array<std::uint8_t, 8> kBoxBottom{0x44, 0x47, 0x47, 0x46, 0x44, 0x47, 0x47, 0x46};
using Icon = std::array<std::uint8_t, 4>; // Two by two, 0 for none.
constexpr Icon kKeyIcon{0x53, 0, 0x54, 0};
constexpr Icon kAmmo1Icon{0x60, 0, 0x61, 0};
constexpr Icon kAmmo2Icon{0x62, 0, 0x63, 0};
constexpr Icon kSpecialIcon{0x68, 0x6A, 0x69, 0x6B};
// A level of energy in two tiles, by quarters.
constexpr std::array<std::array<std::uint8_t, 2>, 5> kEnergyBar{
    {{0x72, 0x73}, {0x74, 0x73}, {0x70, 0x73}, {0x70, 0x75}, {0x70, 0x71}}};

constexpr int kMostLevels = 8;
constexpr int kLevelsPerRow = 4;
// Sprites, by weapon of B and by weapon of Up and B (0: none).
constexpr std::array<std::uint8_t, 4> kWeaponIcons{1, 2, 3, 6};
constexpr std::array<std::uint8_t, 3> kSubWeaponIcons{0, 4, 5};
constexpr int kIconColumn = 0x60;
constexpr int kSubIconColumn = 0x80;
constexpr int kIconRow = 0x20;

class Writer {
public:
    Writer(const assets::AssetPack &pack, const assets::Theme &theme, int layer,
           IndexedImage &image)
        : tiles_(game::compose_tiles(pack, theme)),
          palette_(game::find_palette(pack, theme.palette_ids[static_cast<std::size_t>(layer)])),
          image_(image) {}

    [[nodiscard]] const assets::Palette *palette() const { return palette_; }
    [[nodiscard]] const auto &tiles() const { return tiles_; }

    // A tile of the first background palette at a column and row of tiles.
    void put(int column, int row, std::uint8_t id) {
        if (palette_ == nullptr || id == 0) {
            return;
        }
        const assets::Tile &tile = tiles_[static_cast<std::size_t>(kBackgroundTileBase + id)];
        for (int y = 0; y < game::kTileSize; ++y) {
            for (int x = 0; x < game::kTileSize; ++x) {
                const int value = tile[static_cast<std::size_t>(y * game::kTileSize + x)];
                const int at =
                    (row * game::kTileSize + y) * kScreenWidth + column * game::kTileSize + x;
                image_[static_cast<std::size_t>(at)] =
                    palette_->colors[static_cast<std::size_t>(value)];
            }
        }
    }

    void icon(int column, int row, const Icon &tiles) {
        for (int i = 0; i < 4; ++i) {
            put(column + i % 2, row + i / 2, tiles[static_cast<std::size_t>(i)]);
        }
    }

    // Two digits, without a leading zero.
    void number(int column, int row, int value) {
        value = std::clamp(value, 0, 99);
        if (value >= 10) {
            put(column, row, static_cast<std::uint8_t>(kFirstDigit + value / 10));
        }
        put(column + 1, row, static_cast<std::uint8_t>(kFirstDigit + value % 10));
    }

    // Capital letters and spaces.
    void text(int column, int row, std::string_view words) {
        for (const char letter : words) {
            if (letter >= 'A' && letter <= 'Z') {
                put(column, row, static_cast<std::uint8_t>(kFirstLetter + (letter - 'A')));
            }
            ++column;
        }
    }

private:
    std::array<assets::Tile, assets::kTileCount> tiles_;
    const assets::Palette *palette_;
    IndexedImage &image_;
};

} // namespace

void draw_status_bar(const assets::AssetPack &pack, const assets::Theme &theme, int layer,
                     const game::Inventory &inventory, IndexedImage &image) {
    Writer writer(pack, theme, layer, image);
    for (int i = 0; i < static_cast<int>(kBoxTop.size()); ++i) {
        writer.put(10 + i, 2, kBoxTop[static_cast<std::size_t>(i)]);
        writer.put(10 + i, 5, kBoxBottom[static_cast<std::size_t>(i)]);
    }
    for (const int column : {10, 13, 14, 17}) {
        writer.put(column, 3, kBoxSide);
        writer.put(column, 4, kBoxSide);
    }
    writer.text(18, 3, "ENERGY");
    if (inventory.max_keys != 0) {
        writer.icon(2, 2, kKeyIcon);
        writer.number(4, 2, inventory.keys);
    }
    if (inventory.max_ammo_1 != 0) {
        writer.icon(2, 4, kAmmo1Icon);
        writer.number(4, 4, inventory.ammo_1);
    }
    if (inventory.max_ammo_2 != 0) {
        writer.icon(6, 2, kAmmo2Icon);
        writer.number(8, 2, inventory.ammo_2);
    }
    if (inventory.slingshot_shots != 0) {
        writer.icon(6, 4, kSpecialIcon);
        writer.number(8, 4, inventory.slingshot_shots);
    }
    // The first four levels on the lower row, the others above.
    for (int level = 0; level < std::min(inventory.energy_levels, kMostLevels); ++level) {
        const int here =
            std::clamp(inventory.energy - level * game::kEnergyPerLevel, 0, game::kEnergyPerLevel);
        const auto &bar = kEnergyBar[static_cast<std::size_t>((here + 3) / 4)];
        const int column = 22 + 2 * (level % kLevelsPerRow);
        const int row = level < kLevelsPerRow ? 4 : 2;
        writer.put(column, row, bar[0]);
        writer.put(column + 1, row, bar[1]);
    }
    const auto draw_icon = [&](std::uint8_t id, int column) {
        const auto icon = std::find_if(pack.sprites.begin(), pack.sprites.end(),
                                       [id](const auto &sprite) { return sprite.id == id; });
        if (id != 0 && icon != pack.sprites.end() && writer.palette() != nullptr &&
            writer.palette()->colors.size() >= kSpriteColors) {
            draw_sprite(*icon, writer.tiles(), *writer.palette(), column, kIconRow + 1, false,
                        image);
        }
    };
    draw_icon(kWeaponIcons[static_cast<std::size_t>(std::clamp(inventory.weapon, 0, 3))],
              kIconColumn);
    draw_icon(kSubWeaponIcons[static_cast<std::size_t>(std::clamp(inventory.sub_weapon, 0, 2))],
              kSubIconColumn);
}

void draw_game_over(const assets::AssetPack &pack, const assets::Theme &theme, int layer,
                    IndexedImage &image) {
    Writer writer(pack, theme, layer, image);
    writer.text(11, 13, "GAME OVER");
    writer.text(11, 16, "PUSH START");
}

} // namespace gd
