# Testing

## Automated
`ctest --preset local` (Windows) or `--preset linux-debug` (WSL):
- `unit`: doctest suite in `tests/unit`;
- `smoke`: starts the real executable with SDL's dummy video driver and renders 3 frames;
- `smoke_room`: draws an imported room (needs `import_rom`);
- `import_rom`: imports the real ROM; registered only if `GD_TEST_ROM` exists (default
  `../resources/`). Unit tests use synthetic data only.

`tests/data/save_v1.sav` is a save of synthetic data written by the first version of the save
format; the unit tests check it is still read. Do not regenerate or edit it (its checksum covers
the exact bytes): when the format gets a new version, add another file beside it. New members of
a saved structure go in `full_snapshot` of `tests/unit/save_test.cpp` as well.

The archive tests write their own zip, 7z and tar files; the rar ones are libarchive's samples,
read from its fetched sources. The libraries are built once into `build/<preset>/_archive`: after
changing their options in `cmake/archive.cmake`, delete the folder of the library concerned.

Run on both systems before closing a milestone. Regression tests go in `tests/regression` once
there is game behaviour to protect. Tests needing ROM data must skip when it is absent.

## Useful switches
`goondocks --frames N --screenshot out.bmp` renders N deterministic steps and saves the 256x240
frame, ignoring keyboard and gamepads (the player stands still; `--view` draws rooms without it). Set `SDL_VIDEODRIVER=dummy` and `SDL_RENDER_DRIVER=software` to run without a window.

## Observing the original (`tools/emu/run_mesen.py`)
`--timeout SECONDS` (default 100) is for long runs.

Runs Mesen 2 headless (`winget install SourMesen.Mesen2`; override with `MESEN_EXE`), a few
seconds per run, from power-on, so runs are reproducible. Output goes to `local/emu/`.

    python tools/emu/run_mesen.py "../resources/Goonies II, The (USA).nes" --frames 2100 \
        --input 300-310:start --input 700-710:start --input 1100-1110:start \
        --input 1900-2100:right --screenshot 1500,2100 --watch 0x22,0x503 --dump 1500

- `--input FIRST-LAST:buttons` holds buttons on those frames (comma separated).
- `--watch` writes `trace.csv` with those RAM bytes every frame; `--dump` saves the 2 KiB RAM.
- The inputs above reach gameplay: title, START/CONTINUE menu, in game by frame 1500.
- Script errors are not shown: exit code 7 means success, anything else is a failure.
- Mesen keeps its settings in `Documents/Mesen2`; I/O access for scripts is enabled per run.
- The script writes PNG files, readable directly for visual checks.

RAM addresses confirmed so far: `$0022` lives, `$0503` health.
Partial map: datacrystal.tcrf.net/wiki/The_Goonies_II/RAM_map

### Probes and analysis scripts
- `--probe FILE.lua` appends Lua to the driver; add clean-up code to `finalizers`.
  `tools/emu/probes/gfx_uploads.lua` logs set loads and saves CHR-RAM and palette RAM.
- Memory callbacks: keep the address range narrow. `emu.getState()` on every PRG read makes runs
  exceed the 100 s limit (they then fail with exit code -1).
- `tools/analysis/dis6502.py`: disassembler and JSR/JMP finder (output goes in `local/`).
- `tools/analysis/gfx_sets.py`: decodes graphics sets; `--check` compares with a probe run,
  `--sheet` draws them (needs Pillow). Run it after changing the decoder:

      python tools/emu/run_mesen.py ROM --frames 1600 --input 300-310:start \
          --input 700-710:start --input 1100-1110:start \
          --probe tools/emu/probes/gfx_uploads.lua --out local/probe/gfx
      python tools/analysis/gfx_sets.py ROM --check local/probe/gfx

- `record_traces.py` mends the trace when the probe's row is cut short (seen twice in ~100 runs,
  cause unknown): the cut row is dropped. The trace now has the enemies' full state (state,
  speeds, timers, animation) and the random number the logic of the frame saw (`rnd`).

### Daily loop for enemy behaviour (scripts in the ignored `local/edge/`, recreate if missing)
- To save time while fixing differences, give `gd_replay` only the traces that concern the work
  (e.g. `local/traces/fight10*/player.csv`, a few seconds); replay everything once, on the final
  code (`ctest`, 2-3 minutes).
- Replay of every trace: `build/local/tests/gd_replay.exe build/local/bin/goondocks.assets
  local/traces/*/player.csv` (about 40 s). It prints, per trace, frames matched, appearance
  differences and `N of M enemy frames act wrongly`; add a probe column, re-run
  `python tools/emu/record_traces.py ROM` (about 2 min, 100+ runs) when a new field is needed.
- A frame that differs prints the field (`state`, `x`, `y`, `speed_x`, `speed_y`, `sprite`) ours
  versus the original's; look at the trace rows around it with a small Python script.
- Disassemble: `tools/analysis/dis6502.py`, or a helper that prints a bank range with the
  decoded JSR tables (the `JSR $D4D7` dispatch is followed by a word table, not code).

### Verifying the asset pack
`gfx_sets.py ROM --pack FILE [--check RUN]` compares the pack with an independent Python decoding,
and composes its tiles to compare with emulator CHR-RAM. To check a set whose area you cannot
reach, write `FORCE_SET = n` to a file in `local/` and pass it, `probes/force_set.lua` and
`probes/gfx_uploads.lua` (in this order) as `--probe`. Last full run (2026-12-20): sets 0-19 exact.

### Verifying rooms
Run all three after changing room decoding or drawing (last full run 2026-12-20, all passing):

    python tools/analysis/rooms.py ROM --pack build/local/tests/imported/goondocks.assets
    python tools/analysis/verify_areas.py ROM      # ~6 min; --reuse to only compare again
    python tools/analysis/compare_rooms.py build/local/bin/goondocks.exe build/local/tests/imported

The first compares all 177 screens with a Python decoding; the second forces the original into each
of the 38 areas and compares nametable, graphics set and palette; the third compares the pixels our
program draws with those screenshots (expect at least 95%: sprites are not drawn yet).
Probes `force_area.lua` (define `FORCE_LAYER`, `FORCE_AREA` in a file passed before it) and
`nametable.lua` can be used on their own.

## Fidelity method (from M3)
Same inputs on the original and on a reimplementation, then compare per-frame values exactly.

- `probes/player_trace.lua` writes `player.csv`: buttons and player state of every frame. Define
  `TRACE_SEED` (file passed before it) for reproducible random play, and `FORCE_LAYER`/
  `FORCE_AREA` with `force_area.lua` for other areas.
- `tools/emu/record_traces.py ROM` records the standard traces into `local/traces/` (eight
  emulators in parallel). Configure again to register the CTest test `replay`.
- `tests/replay/player_replay.cpp` (`gd_replay PACK TRACE...`) replays the buttons on the game
  and requires camera, position, state and speed in the air to match. Frames the game does not
  cover (hurt, loading, object contact, water, items, attacks) are skipped, and it restarts when
  the player stands still.
- `probes/ram_log.lua` saves the RAM of every frame, to find variables.
- Forced runs put the player near a ladder's end to cross into another area and back.
- Dive runs send the player into water the way a room exit does, then swim
  through a gap and back.
  Ride runs drop the player onto a platform of each kind in several areas, with the enemies
  removed (`TRACE_NO_ENEMIES`), then play at random. The replay compares the platforms' slots too.
  Walk runs start at the same places with the enemies left in. On every frame of play, the replay
  also runs our spawning from the original's slots and compares the enemies that appear.
  Fight runs (`TRACE_ATTACK`) press B often, four from each of those places. The replay then also
  checks the yo-yo's slot and the hit points of enemies, and skips the frames the original lags
  (its frame counter stands still). Without a fight, the yo-yo never gets used.
  Items runs (`TRACE_ITEMS`) are fights near types 26 and 32 in which the probe gives the player
  room for keys and ammunition, and what a thief takes: without items there is none. The replay
  compares what is carried and the counters of drops and prizes.
  Runs `fight101` and up are next to the walkers that shoot (`GUNMEN`).
  Runs `fight201` and up are next to types `$25` and `$26`. Random play never brings in the only
  `$25` (layer 0 area 0): it was verified by turning every `$27` of the original into a `$25` while
  recording (`local/scratch/r37b.py`, traces in `local/scratch/t37/`, not registered with ctest).
  In those, "enemy differs" lines are expected, and so are differences on a frame the original was
  late with (two rows with the same clock: the second has the value).
  The hoppers (type 12) live in water areas: their runs without attacks are standard traces
  (`walk301`-`walk336`); `record_traces.py --water` makes the ones with attacks into
  `local/scratch/water/` for replaying by hand (all of them matched on 2026-12-23). The `swing`
  column is the original's count of attack frames in water (`$03B4`).
- Title, copyright page and menu: `python tools/analysis/compare_pictures.py ROM goondocks PACK_DIR`
  runs the original and ours (`--press start@STEP`, a scripted button for frame-limited runs) and
  compares the pictures pixel for pixel, with colours matched by position. Checked 2026-12-22: no
  difference on the title at rest, the copyright page and the menu with its pointer. Not
  compared: the title's scroll-in, the blinking of START, the timing between the screens.
- Passwords: `python tools/analysis/compare_passwords.py ROM PACK gd_password` makes the original
  write the password of 200 random inventories (one run: the RAM is set at the question after the
  last life, then Select is pressed) and checks that ours writes the same symbols and reads them
  back. Checked 2026-12-23: 200 of 200.
- Game over and password screens: `python tools/analysis/compare_story.py ROM goondocks PACK_DIR
  gd_render_story` compares, pixel for pixel, the question after the last life while it is typed
  (mouth and eyes included) and the password screen while it is filled in. Checked 2026-12-23: no
  difference. Not compared: the password as typed after Select, "good luck".
- Finale and ending: `gd_render_story PACK finale|ending FRAMES OUT.ppm` draws ours that many
  frames after the key was used on Annie's door, or after the ending began. To see the original,
  give the player `$050D`=$3F, a key and the key tool in room 30 (the probe of
  `compare_commands.py`, `TOOLS` then A) and take screenshots. Checked by eye on 2026-12-23: the
  same pictures, within a frame or two; the last screen's pixels match.
- Bombs and flames (Up and B): replay-verified on 100 runs each (about 116,000 frames of bombs,
  156,000 of flames), with a handful of differences left (four runs of the bombs, one of the flames:
  an enemy's hit points, a falling column, one extra hurt), not chased. Ten runs of each are
  standard traces (`armsB*`, `armsF*`, made by `--arms 0,1,9,9` and `--arms 0,2,9,9`).
- Slingshot and boomerang: replay-verified on 44 runs each (`--arms 1,0,0,0` and
  `--arms 2,0,0,0`; the probe gives the slingshot 40 shots and makes both owned). Ten runs of each
  are standard traces (`armsS*`, `armsR*`). Left: two runs where an enemy loses a hit point that no
  weapon slot accounts for, and one falling column. On one frame in sixteen the boomerang plays its
  sound, and what that does to its aim depends on the original's sound engine: the replay takes over
  a difference of less than a pixel on those frames.
- Locked doors: `door1`-`door3` are standard traces, a bomb thrown next to each of the three; the
  replay compares when the door opens. The opened doorway was compared on screen (2026-12-22): no
  differing pixel. They were made with a throwaway script (warp to the door, Up and B).
- Shoes, equipment and the diving suit: replay-verified (2026-12-23) with `--arms ... --gear
  SHOES,EQUIPMENT` (`$050C`, `$0509`), `--places` to choose where and `--out` for the folder (probe
  setting `TRACE_GEAR`, column `gear`). Standard traces: `gearC` (hyper shoes, helmet, coat and vest
  on ice and among the things that fall: `--gear 1,0x13`), `gearJ` (`2,0x10`), `gearH` (`1,0`),
  `gearS` (the suit's spear in water: `--arms 3,0,0,0`), `helmet` (under the traps: `--gear 0,1`).
- Weapons: `record_traces.py ROM --arms WEAPON,SUB,AMMO1,AMMO2` records fights from the places of
  the ordinary fights, with the player given those values of `$0517`, `$0518`, `$0501`, `$0502`
  (and room for 9 of each counter), pressing Up+B often when SUB is not 0, into
  `local/scratch/arms/` (one run is about 20 s). The CSV has the columns `weapon` and `subweapon`
  at its end. Probe settings: `TRACE_WEAPONS = {weapon, sub, ammo1, ammo2}`, `TRACE_SUBWEAPON`.
  The traces have the falling ceiling columns (`fentry`, `ftimer`): the replay carries them on from
  the row before and compares the timers and whether the player is under one (except on the frame
  it hurts); the second column of two on screen is skipped by a rule that is only approximated, and
  a few frames are reported as off.
  The runs of the types made last (`MOBS`, `WET_MOBS`: numbers 401 on) are fights in dry areas and
  walks in water. The replay does not compare a row that the next one repeats (same clock: the
  original was late and the row lacks part of the scroll), and takes the place of a return after a
  game over from the row before or after the first step.
  Death runs take the player's last energy twice during random play; from every frame a life is
  lost on (in any trace) the replay compares the fall and the place of the return.
- Status bar: compared on 2026-12-21 with an emulator screenshot of a filled inventory, no
  differing pixel (throwaway scripts in the ignored `local/hud/`: a probe that pokes the counters,
  a program that draws the bar from the pack, and a comparison of colours).
- The replay of all traces takes about 40 seconds.
- Last run (2026-12-21): 329433 frames compared, no difference; 944 enemy appearances, 387 hits on
  the player and 128 on enemies, all equal.

## First-person rooms and links between areas
- `python tools/analysis/compare_interiors.py ROM build/local/tests/gd_render_interior.exe
  build/local/bin/goondocks.assets` draws all 76 rooms and compares them with the emulator (it
  changes the room number as a door opens). Each room is seen as the player enters it, after A
  (GO) and after TAKE, late enough for greetings to be typed out. Output in `local/interiors/`.
  Last run (2026-12-23): all 228 images match.
- `python tools/analysis/compare_commands.py ROM build/local/tests/gd_render_interior.exe
  build/local/bin/goondocks.assets [NAME...]` gives the player tools and keys (written into the
  emulator's RAM as a door opens), presses a list of buttons in a room and compares one screenshot
  with the game taken through the same presses. The scenarios cover the tools' menu, HIT, every
  tool but the diving suit's exit, secrets, locks and a rescue; others open the pause menu with
  various things owned and in several areas. Output in `local/commands/`. Last run (2026-12-23):
  all 50 match.
- `python tools/analysis/reachability.py ROM` lists the areas no ladder, door or exit leads to. It
  fails until milestone 4 is complete. Water and speed items
  never occurred; entering and leaving ladders are thinly covered (64 frames).

### Checking how the player is drawn
    python tools/analysis/compare_player.py ROM build/local/tests/gd_render_state.exe \
        build/local/tests/imported/goondocks.assets local/traces/{r1,r2,a0-6,a2-0}

Repeats those traced runs with screenshots, draws the same states with the game's code
(`gd_render_state`) and compares the box of the player. A screenshot shows the state of three
frames earlier. Last run (2026-12-20): 287 of 302 boxes identical; the others have enemies in
front, the blinking after a hit or the death animation, none of which is drawn yet.

## A game played by hand
    python tools/emu/record_play.py ROM

opens Mesen with its window and records the game while someone plays it, in a new directory of
`local/play` (`player.csv` as `player_trace.lua` writes it, `game.csv` with the program's state,
buttons and sounds). `gd_replay PACK local/play/DIR/player.csv` compares it with the port. Do not
load save states or rewind while recording.

## The demo of play
    python tools/emu/run_mesen.py ROM --frames 16000 --probe tools/emu/probes/demo_trace.lua \
        --probe tools/emu/probes/player_trace.lua --out local/demo

records the original playing its three demos in turn. With that trace in `local/demo`, CMake
registers the tests `demo_0` to `demo_2`: `gd_demo` plays each demo from the asset pack through the
game logic and compares the player's area, position and energy on every frame of play.
`gd_demo PACK N local/demo/player.csv --all` lists every difference. All three agree
(6,131 frames compared, 2026-12-23).

## Sound
`tools/analysis/compare_sounds.py ROM PACK build/local/tests/gd_sound` makes the original play every
sound, and a few on top of each other with pauses, and compares each frame's writes to the sound chip
with those of our driver. All must be equal. The original is patched in the emulator's memory only:
its logic is stopped and it takes requests from a byte of RAM. The scripts live in the tool. Leaving
the pause, the game writes to the chip by itself (`7:E3F0`); with the logic stopped, the probe adds
those two writes from the original's memory.

What the game asks for is checked by unit tests. To see what the original asks for in a given run,
log `cpu.a` in a Mesen probe on execution of `$C1CC`.

The synthesis itself (`src/audio/apu.cpp`) is only checked by unit tests and by ear.

## Scenes the standard runs do not reach

To look at something in the original that a new game does not lead to, a probe can place the
player as the area is loaded: on the execution of `$E07D` write `$58` (column, 16 pixels each) and
`$59` (row), and `$20`/`$3D` for the area (as `force_area.lua` does). Used for the doors (screens
and `$1C` frame by frame), the ceilings of area 1:5 and the themes of area 0:7.

## Games the tool plays by itself
    python tools/emu/explore.py ROM [--parallel 8] [--seed N] [--only TEXT] [--compare-only]
`build/local/tests/gd_lockstep PACK --jobs` lists every screen of every area and every door. For
each, `explore.py` starts a new game in Mesen, rewrites the start position in memory
(`probes/explore.lua`), gives every tool and weapon, and plays random buttons (at a door:
`probes/explore_room.lua`). Then two comparisons run, and `local/explore/report.txt` lists where
they part:
- `gd_lockstep PACK DIR` (`tests/replay/lockstep.cpp`) lets the port run by itself on the same
  buttons and compares place, energy and keys. It puts the port back where the original is after
  a load, a room or a death, and skips the frames on which the original lags.
  `SLOTS=1` also prints the first enemy or platform that differs; `DUMP=frame` prints eight
  frames from there.
- `gd_replay --all` checks enemies, weapons and columns against the trace frame by frame.

`--compare-only` compares the traces already made, after a change to the port. A difference is a
lead, not a verdict: the port does not get everything the original had in memory when it starts.

## The setup window
`goondocks-setup [ROM] --output DIR --frames N --screenshot FILE` imports at once (if given a ROM),
runs N frames counted as sixtieths of a second and saves the last one. With
`SDL_VIDEODRIVER=dummy` and `SDL_RENDER_DRIVER=software` no window opens (test `smoke_setup`).
Drag and drop, the file browser and PLAY can only be tried by hand.

## Packages
`cmake --build --preset local-release --target package` makes
`build/local-release/GoonDocks-v<version>-Windows-x64.zip` (rules in `packaging/`; `local-release`
is the release twin of the `local` preset). The release tree has the tests too:
`ctest --preset local-release`. Unpack the zip elsewhere and run it from there to check that
nothing is missing. Started without assets the game opens `goondocks-setup`; to see that on a
machine that has them, start it with `USERPROFILE` pointing to an empty folder (with an
`AppData\Roaming` inside).

`packaging/recomplauncher.json` goes into both packages for RecompLauncher
(spec: recomplauncher.com/sdk). To do what the launcher does, unpack the zip and, in its folder:

    RECOMPLAUNCHER=1 goondocks-import --output recompdata ROM
    goondocks --assets recompdata

With `RECOMPLAUNCHER` set, a ROM that is refused is reported as `wrong-input game <reason>`, which
makes the launcher ask for another (test `import_refused`).

`.github/workflows/ci.yml` builds and tests both systems on every push and pull request and keeps
the packages as artifacts; a `v*` tag also drafts a GitHub release with them. Linux is built on
Ubuntu 22.04 with SDL from source, so that the package runs on older systems too. The tests that
need the ROM are not registered there. Toolchain and SDL versions and their SHA-256 are written in
the workflow: change them together with the ones used locally.

The AppImage is made by `packaging/appimage/make_appimage.sh` in CI, with appimagetool and the
type-2 runtime pinned in the workflow; it holds what the `.tar.gz` does under `usr/bin`. Its
`AppRun` starts the importer when given `--output`, which is how the launcher's preparation step
reaches it.

`images/icon.ico` is made from `images/icon.png` (Pillow: save as ICO at 16 to 256).

## Widescreen
`--widescreen` turns it on whatever was saved. A frame-limited run has a 16:9 window, so the
screenshot without filters is 426x240:

    goondocks --area 0:2 --screen 2 --frames 90 --widescreen --screenshot wide.bmp

Enemies that appear in place need a few hundred frames to do so (`--frames 420`).

## Palettes
`--palette standard|composite|vivid|soft|pirate|pocket|noir|neon` overrides the saved choice (Video tab, `palette=` in
`settings.ini`); it applies to screenshots too.

## The F1 menu
`goondocks --menu N --frames 3 --screenshot FILE` draws the game with the menu open on tab N (0-4);
like every frame-limited run it neither reads nor writes `settings.ini` (test `smoke_menu`).

## Screen filters
`--filters "crt:1;scanlines:1:0.4,1.2"` sets the chain as the `filters=` line of `settings.ini`
would (`id:on:parameters`; ids in `libs/retrofx/src/chain.cpp`). The screenshot is then of the
window, not of the 256x240 picture. To check a filter, run without `SDL_VIDEODRIVER` and
`SDL_RENDER_DRIVER` so that SDL's GPU renderer is used:

    goondocks --area 0:2 --frames 120 --filters "lcd:1" --screenshot lcd.bmp

`SDL_GPU_DRIVER=vulkan` tries the other backend on Windows; `SDL_RENDER_GPU_DEBUG=1` and
`SDL_GPU_DEBUG=1` show the graphics API's own errors (a filter that draws black is usually a
pipeline that could not be made). The tests run without a GPU, so they cover only the fallback
(`smoke_filters`) and the chain; how a filter looks is checked by eye.

`python libs/retrofx/tools/compile_shaders.py local/tools/dxc/bin/x64/dxc.exe` compiles the shaders
into `libs/retrofx/generated/shaders.hpp`, which is kept in the repository. DXC is Microsoft's
DirectXShaderCompiler (release zip from GitHub); only needed when a shader changes.

## Driving the window from a test
`--frames` never reads the input devices nor the saves, so keys like F5 or a gamepad's cannot be
tried with it. What was done instead, as a temporary patch of `src/app/main.cpp` that is not
committed: make `live_input` true when an environment variable is set, and push `SDL_Event`s with
`SDL_PushEvent` at chosen simulation steps before `process_events`; run with `--screen 1 --frames N
--screenshot FILE` and `RECOMPLAUNCHER_DATA` naming a scratch folder, so that the player's settings
and saves are not touched. Restore the file afterwards.
