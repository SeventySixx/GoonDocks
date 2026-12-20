# Architecture

## Modules

    app        composition root, main loop
    render     logical 256x240 canvas, scaling to the window
    input      keyboard/gamepad -> InputFrame
    config     launch options (later: settings file)
    audio      (M7) consumes sound events
    save       (M8) save files
    game       level queries, collision, player movement, area links; M4+: entities, rules
    assets     internal resource format: serialization and validation
    core       screen constants, InputFrame, fixed timestep, viewport (later: fixed-point, RNG)
    platform   RAII wrappers for SDL
    importer   separate executable `goondocks-import` (top-level directory): ROM -> asset pack

`render` draws a room as NES colour indices (`room_image`, no SDL, testable) and presents it
through the RGB table in `nes_palette.hpp`; `play_image` adds scrolling and the player's sprite.
`app/play_session` runs one area with the player in it; `app/room_viewer` browses the rooms
(`--view`).

`app` may use every module. `render`, `audio`, `input`, `config`, `save` may use `game` (read-only),
`assets` and `core`. `game` uses `assets` and `core` only, never SDL. Modules marked (Mn) do not
exist yet: create them with their milestone.

## Main loop
Fixed timestep at the NTSC rate (`core/fixed_timestep`). Each step consumes one `InputFrame`;
rendering happens once per loop iteration and never changes game state. With `--frames N` the loop
runs exactly one step per iteration, independent of wall-clock time, and never reads the input
devices.

## Game boundary (planned)
`step(InputFrame)` in; read-only state and a list of events (sounds, ...) out. Entities are explicit
types in simple containers, no general ECS. Integer / fixed-point maths and an owned RNG.

## Resources
The runtime reads only the versioned pack written by the importer, never the ROM. The importer
validates the container, identifies the game by the hash of its program data, converts, and writes
through a temporary file. Its conversion code (`gd_import`) depends on `assets` only; the
executable also uses `config` for the output location and SDL for system paths.
The game looks in `--assets`, else next to the executable, then in the user data directory.
The loader checks every cross-reference, so the rest of the program trusts a loaded pack.
