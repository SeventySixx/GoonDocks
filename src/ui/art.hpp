#pragma once

#include <SDL3/SDL.h>

#include <string_view>

// The drawings of the setup window and of the menu, made of rectangles on a canvas of 512x400 units: nothing here
// comes from the game.
namespace gd::ui {

inline constexpr int kWidth = 512;
inline constexpr int kHeight = 400;

inline constexpr SDL_Color kInk{58, 32, 16, 255};
inline constexpr SDL_Color kFadedInk{122, 84, 48, 255};
inline constexpr SDL_Color kBlood{168, 40, 24, 255};
inline constexpr SDL_Color kGold{240, 184, 56, 255};
inline constexpr SDL_Color kBone{232, 216, 176, 255};
inline constexpr SDL_Color kDim{150, 128, 104, 255};

void fill(SDL_Renderer *renderer, float x, float y, float width, float height, SDL_Color color);
// Text in SDL's built-in font, eight units a character at scale 1, centred on x.
void text(SDL_Renderer *renderer, float x, float y, float scale, SDL_Color color,
          std::string_view what);
// The cave behind everything.
void background(SDL_Renderer *renderer, Uint64 tick);
// A wooden frame with brass bolts around a sheet of old parchment. With a sheet less than opaque
// what is behind shows through (the renderer must blend).
void frame(SDL_Renderer *renderer, const SDL_FRect &area, bool lit, Uint8 sheet = 255);
// A torn scrap of an old map, with ragged and burnt edges and a shadow under it.
void scrap(SDL_Renderer *renderer, const SDL_FRect &area);
// The same wood without the parchment, for a button.
void button(SDL_Renderer *renderer, const SDL_FRect &area, bool enabled, bool lit,
            std::string_view label);
// The project's logo from the pictures next to the program, its lettering only, filling the
// width; plain text if the picture could not be loaded.
void logo(SDL_Renderer *renderer, SDL_Texture *picture, float x, float y, float width);
// One of a row of tabs, small and plain; the current one stands out, lit when the cursor is on
// it.
void tab(SDL_Renderer *renderer, const SDL_FRect &area, bool current, bool lit,
         std::string_view label);
// A NES cartridge, its top left corner at x, y; 64 units wide and 72 tall.
void cartridge(SDL_Renderer *renderer, float x, float y);

} // namespace gd::ui
