# Architecture

## Modules

    app        composition root, main loop
    render     logical 256x240 canvas, scaling to the window
    input      keyboard/gamepad -> InputFrame
    config     launch options (later: settings file)
    audio      sound driver and chip: sound requests in, samples out
    save       quick saves: the game under way to a named-value text and back (decision 24)
    game       state and step: level queries, collision, movement, area links, objects, damage
    assets     internal resource format: serialization and validation
    core       screen constants, InputFrame, fixed timestep, viewport (later: fixed-point, RNG)
    platform   RAII wrappers for SDL
    retrofx    screen filters (top-level `libs/retrofx`, MIT, knows nothing of the game)
    rewindfx   history and tape sound of the rewind (`libs/rewindfx`, likewise)
    importer   separate executable `goondocks-import` (top-level directory): ROM, or an archive
               of it (libarchive, `cmake/archive.cmake`) -> asset pack

`render` draws a room as NES colour indices (`room_image`, no SDL, testable) and presents it
through the RGB table in `core/colors.hpp` (the chosen palette); `play_image` adds scrolling and the player's sprite.
`app/play_session` runs a `game::GameState` from a chosen screen and draws it; `app/room_viewer` browses the rooms
(`--view`).

`app` may use every module. `render`, `audio`, `input`, `config`, `save` may use `game` (read-only),
`assets` and `core`. `render` and `config` also use `retrofx` (`config` only its list of filters,
which has no SDL). `game` uses `assets` and `core` only, never SDL. Modules marked (Mn) do not
exist yet: create them with their milestone.

## Main loop
Fixed timestep at the NTSC rate (`core/fixed_timestep`). Each step consumes one `InputFrame`;
rendering happens once per loop iteration and never changes game state. With `--frames N` the loop
runs exactly one step per iteration, independent of wall-clock time, and never reads the input
devices.

## Game boundary
`game::step(state, pack, InputFrame)` advances a `GameState` (decision 19); the rest of the program
only reads it. Planned: a list of events (sounds, ...) out. Entities are explicit
types in simple containers, no general ECS. Integer / fixed-point maths and an owned RNG.

## Resources
The runtime reads only the versioned pack written by the importer, never the ROM. The importer
validates the container, identifies the game by the hash of its program data, converts, and writes
through a temporary file. Its conversion code (`gd_import`) depends on `assets` only; the
executable also uses `config` for the output location and SDL for system paths.
The game looks in `--assets`, else next to the executable, then in the user data directory.
The loader checks every cross-reference, so the rest of the program trusts a loaded pack.
