# retrofx

Screen filters for games made with SDL 3.4 or later, in a folder of its own. MIT licence.

## Using it
    add_subdirectory(retrofx)
    target_link_libraries(game PRIVATE retrofx)

Create the renderer with the `gpu` driver (`SDL_CreateRenderer(window, "gpu")`), then:

    retrofx::Filters filters(renderer);
    retrofx::Chain chain; // Everything off; keep it in your settings (write() and parse()).

    // Each frame, with the game drawn into a texture of its own size:
    SDL_Texture *picture = filters.apply(game_screen, shown_width, shown_height, chain);
    SDL_RenderTexture(renderer, picture, nullptr, &area_of_that_size);

With another renderer, or a card without Vulkan or Direct3D 12, `available()` is false and the
picture comes back as it was.

Filters with the same `group` are alternatives, such as the two that smooth edges: turning one on
turns the others off. A `fixed` filter, as those two are, stays at the head of the chain;
`can_move()` says whether a menu should offer to move one.

`effects()` lists the filters with their parameters, and `Chain` turns them on, orders them and
changes their values: a menu can be built from these alone, without naming any filter.

A parameter with `names` is a choice: show the name of its value instead of the number.

## Filters
| Filter | From | Licence |
|---|---|---|
| Smooth edges (Scale2x) | the AdvMAME2x rule, written here | MIT |
| Smooth edges (xBR-mlv4), four passes | Hyllian, via libretro slang-shaders | MIT, Copyright (C) 2011-2015 Hyllian (`shaders/xbr_mlv4.hlsli`) |
| Composite video | written here | MIT |
| Sharp bilinear | Themaister, via libretro slang-shaders | public domain |
| Scanlines | written here | MIT |
| Handheld LCD (lcd3x) | Gigaherz, via libretro slang-shaders | public domain |
| CRT | Timothy Lottes, via libretro slang-shaders | public domain |
| Phosphor persistence | written here: no shader, the picture is blended into the last ones | MIT |
| CRT mask (grille, slots, dots) | written here | MIT |
| Chromatic aberration | written here | MIT |
| Curved screen with frame | written here | MIT |

## Effects a game starts by itself
Not part of the player's chain or menu, run over the picture when the game wants them:

    const float parameters[]{seconds, strength, lines_of_the_game_screen};
    picture = filters.apply_effect("vhs", picture, shown_width, shown_height, parameters);

| Effect | What | Parameters |
|---|---|---|
| `vhs` | A video tape wound back: torn lines, static, parted colours, the two arrows (`vhs_rewind.hlsl`, written here, MIT) | seconds since it began, strength 0 to 1, lines of the game's screen |

To add one: the shader, then its entry in `kEvents` in `src/filters.cpp`, then compile as below.

## Adding a filter
1. Write `shaders/name.hlsl`, including `common.hlsli`.
2. Add its entry to `kEffects` in `src/chain.cpp` (up to 8 parameters) and to `kCode` in
   `src/filters.cpp`. A filter of several passes has one entry of `kCode` for each, saying the
   size it makes and whether it reads the filter's input too (see xBR).
3. `python tools/compile_shaders.py path/to/dxc` rewrites `generated/shaders.hpp`. The compiler is
   Microsoft's DXC; it is needed only for this.
