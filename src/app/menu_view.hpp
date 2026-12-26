#pragma once

#include "app/menu.hpp"

#include <SDL3/SDL.h>

#include <optional>
#include <string>
#include <string_view>

namespace gd {

// Whether the menu, as it stands, lets the game show through: then it is not to be dimmed.
[[nodiscard]] bool see_through(const Menu &menu, const Settings &settings);

// What is shown of the save slot in use.
struct SlotCard {
    std::string name;
    std::string place; // Or why there is no picture.
    std::string when;
    SDL_Texture *picture = nullptr;
};

// The menu drawn on a canvas of 512x400 units over the game. Without filters, the Mods tab says
// why, and without a card the General tab shows no slot.
void draw_menu(SDL_Renderer *renderer, SDL_Texture *logo, const Menu &menu,
               const Settings &settings, bool filters_available, const SlotCard *card);

// A short line near the bottom of the same canvas, over the game.
void draw_notice(SDL_Renderer *renderer, std::string_view words);

// The card of a slot, in the same place, over the game.
void draw_slot_notice(SDL_Renderer *renderer, const SlotCard &card);

// What of the menu is under a point of that canvas.
struct MenuHit {
    std::optional<Menu::Tab> tab;
    std::optional<int> row;
    int column = 0; // Of a row that has columns.
};
[[nodiscard]] MenuHit menu_hit(const Menu &menu, SDL_FPoint at);

} // namespace gd
