# Decisions

1. **Functional reimplementation.** No static recompilation, no 6502 emulation at runtime.
2. **Target ROM: USA (NTSC) only, at first.** 131088 bytes, mapper 2, 128 KiB PRG, CHR-RAM.
   SHA-1 of file: `0a5b8fd5e46f56203f8bf12e888f4f2ea1616aa8`;
   SHA-1 without the 16-byte header: `637d894a3704099f8519d1b048219395f14c6bb7`.
   Other regions have different addresses.
3. **Simulation at 60.0988 Hz** (NES NTSC). On 60 Hz displays one frame repeats about every 10 s.
4. **Faithful behaviour, without hardware limits** (no sprite flicker or lag frames).
   Enhancements come later, as options.
5. **SDL_Renderer**, isolated in `render`; SDL_GPU only if shaders are wanted.
6. **Behaviour in C++, data tables imported** from the ROM.
7. **doctest** for tests; SDL3 is the only dependency of the program.
8. **Clang (llvm-mingw) on Windows**, matching the installed SDL3 build. MSVC check later.
9. **Official Mesen 2 driven by Lua** for analysis, instead of a third-party MCP fork: it already
   gives input, RAM and screenshots. The MCP forks found (Dec 2026) have little usage and were not
   audited; `Azarem/mesen2-mcp` is the candidate if interactive debugging (breakpoints, trace)
   becomes necessary, after asking the user.
10. **GPL-3.0-or-later**, copyright SeventySixx (2026-12-23): whoever distributes a changed version
    publishes its source. It covers our code and documents only, not anything read from the ROM.
11. **Publishing targets: RecompLauncher and Quiver Launcher.** Design constraints:
    - portable archives, no installer; e.g. `GoonDocks-v1.0.0-Windows-x64.zip`,
      `GoonDocks-v1.0.0-Linux-x64.AppImage` plus a `.tar.gz` of the same folder;
    - the launcher passes the user's ROM path on the command line, so import must be scriptable;
    - `recomplauncher.json` at the top of the archive (spec: recomplauncher.com/sdk).
    Quiver's submission rules could not be read. Re-check both before M9.
12. **Asset format (approved):** one versioned binary pack, `goondocks.assets`, holding the ROM
    hash and a section table (layout in `src/assets/asset_pack.hpp`). Graphics are kept as per-set
    tile patches, one byte per pixel; palettes as NES colour indices (the RGB table will live in
    `render`). Rejected: loose PNG/JSON files (two more dependencies, more failure cases).
13. **Asset location (approved):** next to the executable if writable, else the per-user data
    directory; a command-line option overrides it.
14. **Rooms keep the original structure** (pack version 2): themes (graphics set, palette per
    layer, 4x4-tile blocks) and areas (screens of 8x6 block ids). Compact, and collision can be
    attached to tiles later.
15. **Player movement in 8.8 fixed point (approved):** same representation and order of operations
    within a frame as the original; the camera is part of the simulation. Required for exact
    comparison.
16. **Fidelity is checked by replay (approved):** traces of the original stay in `local/`; the
    repository holds only tests on synthetic rooms. No tolerance in the comparison.
17. First-person rooms come in milestone 4 (only what is needed to move: the room, GO, the exits),
    because areas are reached through them. Until items exist, every door is open (2026-12-20); the three
    locked ones now need a bomb (2026-12-22).
18. **Objects in fixed slots, as in the original (approved):** 16 slots updated in order, one C++
    behaviour per type. Same limits and order as the original, so that replay stays exact; free
    entities with a class per type were the alternative (2026-12-20).
19. **One `game::GameState`, grouped by lifetime (approved):** `Player` (movement and passing
    states), `Objects` (of the area), `Inventory` (outlasts areas and rooms), clock, area, room
    visit. `game::step` advances it, so doors, rooms, area changes and damage are in `game`; `app`
    keeps only development aids (chosen screen, Start, starting again instead of dying). Counters for
    drops and prizes join it with their behaviour. Adding only an inventory, leaving the step in
    `app`, was the smaller alternative (2026-12-21).
20. **Audio is the original's driver rewritten, over a synthesis of the sound chip:** `audio` holds
    the driver (sound requests and data imported from the ROM in, register writes out) and the two
    pulse, triangle and noise channels (writes in, samples out); `app` sends the samples to SDL.
    `game` only lists what it wants heard each frame. The driver is checked against the original
    write by write, which the alternatives (recorded samples, or new music) would not allow. No
    6502 runs (2026-12-23).
21. **A setup program beside the command line importer:** `goondocks-setup` is a window that takes
    the ROM by drag and drop or a file browser, shows the steps of the import and starts the game.
    It and `goondocks-import` share one import routine, so the game itself still knows nothing of
    the ROM. Its drawings are its own (and the project's logo), its text SDL's built-in font, so
    there is no new dependency; SDL 3.4 is now the minimum, to read the logo (2026-12-24).
22. **The F1 menu is the program's, not the game's:** it sits over the frozen picture at the
    window's own resolution, and `game` knows nothing of it. Its logic (`app/menu`) is kept apart
    from its drawing; the look is shared with the setup window (`ui`). Settings are a `name=value`
    text file next to the assets (2026-12-24).
23. **Screen filters are a module of their own, `retrofx` (approved):** it depends only on SDL3
    (GPU renderer, custom render states) and knows nothing of this game, so that other SDL3 games
    can take the folder. Each filter declares its parameters and the menu shows them. Licensed
    MIT, with only permissive shaders inside; GPL ones, if any, go in a separate set. Without a
    capable GPU the game draws as before. librashader, which runs RetroArch's presets as they are,
    was the alternative: it does not fit SDL's renderer (2026-12-24).

24. **Quick saves name every value (approved):** a `save` module writes the whole `GameState` as
    `name=value` text, with a format version, the ROM's hash and a checksum; an area goes by its
    layer and number, not by its place in the pack. A missing value keeps its default and an
    unknown one is passed over, so saves outlive rebuilds, compilers, systems and added fields.
    Every structure is taken apart with a structured binding, so that a new member stops the build
    until it is decided how to save it. The sound driver's state is not saved: the tune starts
    again. A dump of the memory would have been shorter and tied to one build. The names are now
    part of the format: a change of meaning needs a new version and a conversion (2026-12-24).

25. **Archives are read with libarchive (approved):** the importers take a ROM inside zip, rar, 7z
    or tar, found by its contents and unpacked in memory. libarchive (BSD) reads them all, rar
    included, where a library per format would not have. It, zlib, bzip2 and liblzma are fetched
    by hash and built at configure time into a folder of their own, so nothing of the system is
    taken in and nothing but the two importers carries them. The system's `tar` was the
    alternative: not the same on every system (2026-12-26).

26. **Rewind, autosave and previews are made of quick saves' snapshots:** rewinding keeps the last
    600 `save::Snapshot`s in memory, one a frame, rather than inputs to be played again from a
    keyframe: a few megabytes, and nothing that has to be deterministic. The autosave is a save
    like the others, in a slot of its own that only the game writes. A slot's picture is not
    stored: it is drawn from the save when shown, and its time is the file's, so the format did not
    change and saves made before have their picture too (2026-12-26).

27. **The rewind's reusable parts are apart (asked for):** `libs/rewindfx` holds the history of
    states and the tape's sound, with no dependencies; its picture is a shader in `retrofx`, which
    now also runs effects a game starts by itself. The sound is the real one played backwards, not
    a synthesised imitation: it costs a few megabytes. Each part that can be taken to
    another project has its own README (2026-12-26).
28. **Widescreen (approved), in two steps:** the playfield is as wide as the window, up to 21:9;
    screens that do not scroll stay 256 wide, centred on black (the first-person rooms on their
    own background colour), as the status bar stays centred. First only
    what is drawn changes: the game still runs on its 256 pixels, so things appear and vanish at
    the old edges. Then, only with widescreen on, enemies and objects are to appear and vanish at
    the new edges; in 4:3 the game stays as the original.
    How the second step goes: the width in sight is the window's (`GameState::view_width`, not
    saved; demos keep 256), and in a wide view the screen of the rules is all that is in sight.
    Enemies there act as on screen and can be hit; the player's weapons fly as far. The columns of
    the weapons and of the enemies' reckoning, bytes in the original, are whole numbers there.
    Platforms move as soon as they are in sight (the user's choice, so two can be in step where the
    original has them out of step); shuttles turn where they do in the original. A fourth platform
    can be in sight (slot 0, unused by the original).
    So a wide game is not the original's: one hits, and is shot at, from further away.
29. **Palettes (approved):** the table used so far stays the default ("Standard"); Composite, Vivid
    and Soft are worked out at run time from the console's composite signal (`core/colors.cpp`),
    with the tint turned to the standard hues. No third-party tables and no `.pal` files (the user
    chose the computed ones only). Then, at the user's request, four made-up ones (Pirate, Pocket,
    Noir, Neon): the standard table's brightnesses in four shades each.
