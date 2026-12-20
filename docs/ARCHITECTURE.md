# Architecture

## Modules

    app        composition root, main loop
    render     logical 256x240 canvas, scaling to the window
    input      keyboard/gamepad -> InputFrame
    config     launch options (later: settings file)
    audio      (M7) consumes sound events
    save       (M8) save files
    game       (M3+) simulation: level, entities, collision, animation, rules
    assets     (M1) internal resource formats and loading
    core       screen constants, InputFrame, fixed timestep, viewport (later: fixed-point, RNG)
    platform   RAII wrappers for SDL
    importer   (M1) separate executable: ROM -> internal assets; uses assets and core only

`app` may use every module. `render`, `audio`, `input`, `config`, `save` may use `game` (read-only),
`assets` and `core`. `game` uses `assets` and `core` only, never SDL. Modules marked (Mn) do not
exist yet: create them with their milestone.

## Main loop
Fixed timestep at the NTSC rate (`core/fixed_timestep`). Each step consumes one `InputFrame`;
rendering happens once per loop iteration and never changes game state. With `--frames N` the loop
runs exactly one step per iteration, independent of wall-clock time.

## Game boundary (planned)
`step(InputFrame)` in; read-only state and a list of events (sounds, ...) out. Entities are explicit
types in simple containers, no general ECS. Integer / fixed-point maths and an owned RNG.

## Resources (planned)
The runtime reads only the versioned internal format written by the importer, never the ROM.
The importer validates the file, identifies it by hash, converts it and reports unsupported input.
Generated assets live outside the source tree.
