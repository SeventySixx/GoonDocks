#include "art.hpp"

#include <array>
#include <cstdint>
#include <string>

namespace gd::ui {
namespace {

constexpr SDL_Color kWoodDark{58, 30, 14, 255};
constexpr SDL_Color kWood{112, 64, 28, 255};
constexpr SDL_Color kWoodLight{164, 104, 48, 255};
constexpr SDL_Color kBrass{216, 164, 56, 255};
constexpr SDL_Color kBrassDark{120, 82, 24, 255};
constexpr SDL_Color kParchment{222, 196, 140, 255};
constexpr SDL_Color kParchmentEdge{188, 154, 100, 255};

void bolt(SDL_Renderer *renderer, float x, float y) {
    fill(renderer, x - 6, y - 6, 12, 12, kWoodDark);
    fill(renderer, x - 5, y - 5, 10, 10, kBrass);
    fill(renderer, x - 2, y - 2, 4, 4, kBrassDark);
    fill(renderer, x - 4, y - 4, 2, 2, kBone);
}

void planks(SDL_Renderer *renderer, const SDL_FRect &area, bool lit) {
    const auto [x, y, w, h] = area;
    fill(renderer, x - 2, y - 2, w + 4, h + 4, lit ? kGold : kWoodDark);
    fill(renderer, x, y, w, h, kWood);
    fill(renderer, x, y, w, 2, kWoodLight);
    fill(renderer, x, y, 2, h, kWoodLight);
    fill(renderer, x, y + h - 2, w, 2, kWoodDark);
    fill(renderer, x + w - 2, y, 2, h, kWoodDark);
    // The grain.
    for (float at = 20; at < w - 40; at += 46) {
        fill(renderer, x + at, y + 3, 18, 1, kWoodDark);
        fill(renderer, x + at + 12, y + h - 5, 22, 1, kWoodDark);
    }
}

// How deep the tear of a scrap goes, in its cells, at a place along one of its edges: a slow
// wave, a fine one, and now and then a deeper bite. The same place always gives the same depth.
int tear(int at, int edge) {
    const auto noise = [edge](int step) {
        std::uint32_t mixed = static_cast<std::uint32_t>(step * 374761393 + edge * 668265263);
        mixed = (mixed ^ (mixed >> 13U)) * 1274126177U;
        return static_cast<int>((mixed ^ (mixed >> 16U)) & 0xFFU);
    };
    const int slow = noise(at / 6) + (noise(at / 6 + 1) - noise(at / 6)) * (at % 6) / 6;
    const int bite = noise(1000 + at / 3) > 224 ? 2 - SDL_abs(at % 3 - 1) : 0;
    return slow * 3 / 256 + noise(2000 + at) / 128 + bite;
}

} // namespace

void fill(SDL_Renderer *renderer, float x, float y, float width, float height, SDL_Color color) {
    SDL_SetRenderDrawColor(renderer, color.r, color.g, color.b, color.a);
    const SDL_FRect rect{x, y, width, height};
    SDL_RenderFillRect(renderer, &rect);
}

void text(SDL_Renderer *renderer, float x, float y, float scale, SDL_Color color,
          std::string_view what) {
    const std::string line(what);
    const float width = static_cast<float>(SDL_utf8strlen(line.c_str())) *
                        SDL_DEBUG_TEXT_FONT_CHARACTER_SIZE;
    float previous_x = 1;
    float previous_y = 1;
    SDL_GetRenderScale(renderer, &previous_x, &previous_y);
    SDL_SetRenderScale(renderer, previous_x * scale, previous_y * scale);
    SDL_SetRenderDrawColor(renderer, color.r, color.g, color.b, color.a);
    SDL_RenderDebugText(renderer, SDL_floorf(x / scale - width / 2), y / scale, line.c_str());
    SDL_SetRenderScale(renderer, previous_x, previous_y);
}

void background(SDL_Renderer *renderer, Uint64 tick) {
    // Night above, the warmth of the cave below, in bands.
    constexpr int kBand = 8;
    for (int y = 0; y < kHeight; y += kBand) {
        const float down = static_cast<float>(y) / kHeight;
        fill(renderer, 0, static_cast<float>(y), kWidth, kBand,
             {static_cast<Uint8>(14 + 34 * down), static_cast<Uint8>(14 + 8 * down),
              static_cast<Uint8>(34 - 18 * down), 255});
    }
    // Stalactites down both sides of the roof.
    constexpr std::array<int, 8> kDrops{58, 34, 70, 24, 46, 18, 30, 12};
    for (std::size_t i = 0; i < kDrops.size(); ++i) {
        for (int step = 0; step < kDrops[i]; step += 4) {
            const float half = static_cast<float>(8 - 8 * step / kDrops[i]);
            const float centre = 6 + static_cast<float>(i) * 13;
            const SDL_Color rock{30, 20, 22, 255};
            fill(renderer, centre - half, static_cast<float>(step), 2 * half, 4, rock);
            fill(renderer, kWidth - centre - half, static_cast<float>(step), 2 * half, 4, rock);
        }
    }
    // A torch on each wall.
    for (const float x : {34.0F, kWidth - 34.0F}) {
        const Uint64 flicker = (tick / 7 + (x > kWidth / 2 ? 2 : 0)) % 3;
        const float tall = 14 + static_cast<float>(flicker) * 2;
        fill(renderer, x - 14, 190 - tall, 28, tall + 20, {255, 140, 30, 24});
        fill(renderer, x - 8, 204 - tall, 16, tall, {232, 72, 16, 255});
        fill(renderer, x - 5, 209 - tall, 10, tall - 5, {255, 160, 24, 255});
        fill(renderer, x - 2, 196, 4, 8, {255, 232, 96, 255});
        fill(renderer, x - 8, 204, 16, 6, kBrassDark);
        fill(renderer, x - 3, 210, 6, 40, kWood);
        fill(renderer, x - 3, 210, 2, 40, kWoodLight);
    }
}

void frame(SDL_Renderer *renderer, const SDL_FRect &area, bool lit, Uint8 sheet) {
    const auto [x, y, w, h] = area;
    if (sheet < 255) { // Only the wood around, and the sheet thin enough to see through.
        for (const SDL_FRect &side :
             {SDL_FRect{x, y, w, 8}, SDL_FRect{x, y + h - 8, w, 8},
              SDL_FRect{x, y + 8, 8, h - 16}, SDL_FRect{x + w - 8, y + 8, 8, h - 16}}) {
            fill(renderer, side.x, side.y, side.w, side.h, kWood);
        }
        fill(renderer, x + 8, y + 8, w - 16, h - 16,
             {kParchment.r, kParchment.g, kParchment.b, sheet});
        bolt(renderer, x + 4, y + 4);
        bolt(renderer, x + w - 4, y + 4);
        bolt(renderer, x + 4, y + h - 4);
        bolt(renderer, x + w - 4, y + h - 4);
        return;
    }
    planks(renderer, area, lit);
    fill(renderer, x + 8, y + 8, w - 16, h - 16, kWoodDark);
    fill(renderer, x + 10, y + 10, w - 20, h - 20, kParchmentEdge);
    fill(renderer, x + 14, y + 14, w - 28, h - 28, kParchment);
    // Tears and stains of an old map.
    for (float at = 26; at < w - 40; at += 58) {
        fill(renderer, x + at, y + 10, 8, 2, kWoodDark);
        fill(renderer, x + at + 26, y + h - 12, 12, 2, kWoodDark);
        fill(renderer, x + at + 10, y + 14, 14, 2, kParchmentEdge);
    }
    bolt(renderer, x + 4, y + 4);
    bolt(renderer, x + w - 4, y + 4);
    bolt(renderer, x + 4, y + h - 4);
    bolt(renderer, x + w - 4, y + h - 4);
}

void scrap(SDL_Renderer *renderer, const SDL_FRect &area) {
    constexpr float kCell = 2;
    const int columns = static_cast<int>(area.w / kCell);
    const int rows = static_cast<int>(area.h / kCell);
    const auto inside = [columns, rows](int column, int row) {
        return column >= tear(row, 1) && column < columns - tear(row, 2) &&
               row >= tear(column, 3) && row < rows - tear(column, 4);
    };
    // How many cells from the torn edge one is, up to `most`.
    const auto depth = [&inside](int column, int row, int most) {
        for (int far = 1; far < most; ++far) {
            if (!inside(column - far, row) || !inside(column + far, row) ||
                !inside(column, row - far) || !inside(column, row + far)) {
                return far - 1;
            }
        }
        return most;
    };
    const auto cell = [&](int column, int row, float shift, SDL_Color color) {
        fill(renderer, area.x + static_cast<float>(column) * kCell + shift,
             area.y + static_cast<float>(row) * kCell + shift, kCell, kCell, color);
    };
    for (int row = 0; row < rows; ++row) {
        for (int column = 0; column < columns; ++column) {
            if (inside(column, row)) {
                cell(column, row, 4, {0, 0, 0, 96});
            }
        }
    }
    for (int row = 0; row < rows; ++row) {
        for (int column = 0; column < columns; ++column) {
            if (!inside(column, row)) {
                continue;
            }
            const int far = depth(column, row, 5);
            const int speck = (column * 31 + row * 17 + column * row) % 23;
            SDL_Color color = far == 0   ? kWoodDark // Burnt,
                              : far == 1 ? kWood     // scorched,
                              : far < 4  ? kParchmentEdge
                                         : kParchment;
            // Grain and stains, worn into the colours next to each other.
            if ((far == 2 && speck < 6) || (far == 4 && speck < 8)) {
                color = far == 2 ? kWoodLight : kParchmentEdge;
            } else if (far == 5 && speck == 0) {
                color = kParchmentEdge;
            }
            cell(column, row, 0, color);
        }
    }
}

void button(SDL_Renderer *renderer, const SDL_FRect &area, bool enabled, bool lit,
            std::string_view label) {
    const auto [x, y, w, h] = area;
    planks(renderer, area, enabled && lit);
    if (!enabled) {
        fill(renderer, x, y, w, h, {20, 14, 14, 150});
    }
    text(renderer, x + w / 2 + 1, y + h / 2 - 7, 2, kWoodDark, label);
    text(renderer, x + w / 2, y + h / 2 - 8, 2, enabled ? kGold : kDim, label);
    bolt(renderer, x + 4, y + h / 2);
    bolt(renderer, x + w - 4, y + h / 2);
}

void tab(SDL_Renderer *renderer, const SDL_FRect &area, bool current, bool lit,
         std::string_view label) {
    const auto [x, y, w, h] = area;
    fill(renderer, x - 2, y - 2, w + 4, h + 4, lit ? kGold : kWoodDark);
    fill(renderer, x, y, w, h, current ? kWood : kParchmentEdge);
    fill(renderer, x, y, w, 2, current ? kWoodLight : kParchment);
    text(renderer, x + w / 2, y + h / 2 - 4, 1, current ? kGold : kInk, label);
}

void logo(SDL_Renderer *renderer, SDL_Texture *picture, float x, float y, float width) {
    if (picture == nullptr) {
        text(renderer, x + width / 2, y + 20, width / 100, kGold, "GOONDOCKS");
        return;
    }
    const SDL_FRect source{16, 130, 2140, 465}; // The lettering, without its margins.
    const SDL_FRect target{x, y, width, width * source.h / source.w};
    SDL_RenderTexture(renderer, picture, &source, &target);
}

void cartridge(SDL_Renderer *renderer, float x, float y) {
    constexpr SDL_Color kEdge{34, 32, 36, 255};
    constexpr SDL_Color kShell{124, 122, 128, 255};
    constexpr SDL_Color kShellLight{164, 162, 168, 255};
    constexpr SDL_Color kShellDark{86, 84, 92, 255};
    const auto part = [&](float left, float top, float width, float height, SDL_Color color) {
        fill(renderer, x + left, y + top, width, height, color);
    };
    part(2, 8, 60, 72 - 8, {0, 0, 0, 48}); // Its shadow.
    // The shell, narrower at the foot where it goes into the console.
    part(0, 0, 60, 60, kEdge);
    part(4, 58, 52, 12, kEdge);
    part(2, 2, 56, 56, kShell);
    part(6, 58, 48, 10, kShell);
    part(2, 2, 56, 2, kShellLight);
    part(2, 2, 2, 56, kShellLight);
    part(56, 4, 2, 54, kShellDark);
    // The grip ridges.
    for (int i = 0; i < 6; ++i) {
        part(5, 7.0F + static_cast<float>(i) * 8, 7, 3, kShellDark);
        part(5, 10.0F + static_cast<float>(i) * 8, 7, 1, kShellLight);
    }
    // The label: a chest of treasure under a night sky.
    part(15, 6, 39, 48, kEdge);
    part(17, 8, 35, 44, {28, 34, 78, 255});
    part(17, 42, 35, 10, {200, 76, 20, 255});
    part(17, 44, 35, 2, kGold);
    // The open lid, the gold heaped in it, and the chest with its brass bands and lock.
    constexpr std::array<std::string_view, 17> kChest{
        "..*.........*..", "........*......", "...wwwwwwwww...", "..wBwwwwwwwBw..",
        ".wwBwwwwwwwBww.", ".dddddddddddddd", "....gGg..gg....", "..ggGgggGgggg..",
        ".gGggggGgggGgg.", "BBBBBBBBBBBBBBB", "wwBwwwBBBwwwBww", "wwBwwwBkBwwwBww",
        "wwBwwwBBBwwwBww", "ddBdddddddddBdd", "wwBwwwwwwwwwBww", "wwBwwwwwwwwwBww",
        "ddddddddddddddd"};
    for (std::size_t row = 0; row < kChest.size(); ++row) {
        for (std::size_t column = 0; column < kChest[row].size(); ++column) {
            const char mark = kChest[row][column];
            if (mark != '.') {
                part(19.5F + static_cast<float>(column) * 2, 12.0F + static_cast<float>(row) * 2, 2,
                     2,
                     mark == '*'   ? kBone
                     : mark == 'w' ? kWood
                     : mark == 'd' ? kWoodDark
                     : mark == 'B' ? kBrass
                     : mark == 'g' ? kGold
                     : mark == 'G' ? SDL_Color{255, 232, 128, 255}
                                   : kEdge);
            }
        }
    }
    // The notch at the foot.
    part(22, 61, 16, 2, kShellDark);
    part(26, 64, 8, 2, kShellDark);
}

} // namespace gd::ui
