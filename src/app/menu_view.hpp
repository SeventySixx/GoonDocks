#pragma once

#include "app/menu.hpp"

#include <SDL3/SDL.h>

#include <optional>
#include <string_view>

namespace gd {

// Whether the menu, as it stands, lets the game show through: then it is not to be dimmed.
[[nodiscard]] bool see_through(const Menu &menu, const Settings &settings);

// The menu drawn on a canvas of 512x400 units over the game. Without filters, the Mods tab says
// why.
void draw_menu(SDL_Renderer *renderer, SDL_Texture *logo, const Menu &menu,
               const Settings &settings, bool filters_available);

// A short line near the bottom of the same canvas, over the game.
void draw_notice(SDL_Renderer *renderer, std::string_view words);

// What of the menu is under a point of that canvas.
struct MenuHit {
    std::optional<Menu::Tab> tab;
    std::optional<int> row;
    int column = 0; // Of a row that has columns.
};
[[nodiscard]] MenuHit menu_hit(const Menu &menu, SDL_FPoint at);

} // namespace gd
