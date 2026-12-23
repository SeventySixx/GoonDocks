# GoonDocks

A native PC port of the NES platformer The Goonies II, written from scratch in C++20 with SDL3,
for the preservation of the game. **Early development: you can walk around the rooms, but it is not a game yet.**

You need your own dump of the original cartridge. This project distributes no ROM, graphics,
music or other proprietary material, and is not affiliated with or endorsed by Konami, Warner Bros.
or Nintendo.

## Requirements
- CMake 3.25+, Ninja, Git (the first configure downloads doctest)
- A C++20 compiler: Clang (llvm-mingw) on Windows, GCC or Clang on Linux
- SDL 3.2+ development files (Ubuntu 26.04: `libsdl3-dev`)

## Build and test
    cmake --preset windows-debug -DCMAKE_PREFIX_PATH=<SDL3 install dir>    # or linux-debug
    cmake --build --preset windows-debug
    ctest --preset windows-debug

## Import your ROM
    build/windows-debug/bin/goondocks-import "Goonies II, The (USA).nes" [--output DIR]

Only the USA release is supported. Without `--output` the assets are written next to the importer,
or to your user data directory if that folder is read-only.

## Run
    build/windows-debug/bin/goondocks [--area LAYER:AREA] [--screen N] [--view] [--scale N]
                                      [--ntsc-aspect] [--assets DIR]

The game opens on the title, which scrolls in; Start leads to the menu (Select moves the pointer),
and START begins a new game where the original does. Left alone, the title shows the copyright
page, tells the story and plays one of the original's three demos of play; Start or Select cuts
that short, to the title at rest.
CONTINUE asks for a
password: Left/Right change the symbol, X and Z move between symbols, Enter on END accepts it
(passwords are the original's, both ways). After the last life Enter goes on and Right Shift shows
the password, then gives the game up. `--area` (with `--screen`) skips all that and plays from that place.
Right Shift (Select) pauses with its jingle while you play. There is music and sound.

The current build lets you move the player around the world:
walk, jump, crouch and climb; ladders lead to other areas and Up at a door enters a room. There,
Up and Down pick a command and A gives it: GO, then a direction, takes that way out (Start gives
it up); HIT moves a fist with the arrows and strikes with A; TAKE picks up what is there; TOOLS
uses what has been taken (B turns the page, Start closes). People speak. In flooded areas A swims, and gaps in the floor or
ceiling lead on. There are moving platforms, and enemies that act and hurt as in the original; B throws the
yo-yo, which kills them. Start opens the pause menu: the map, what you have taken, and the
choice of weapon, sub-weapon and shoes (Up/Down change row, Left/Right choose, B shows the other
side of the map, Start resumes). Weapons and tools have to be found in the rooms. The shoes, the
equipment and the diving suit work out in the world. Free the six Goonies, then Annie: the finale
and the ending follow.

Keyboard: arrows to move, X = jump (A), Z = B, Enter = Start, Right Shift = Select. Gamepads work
too (south button = jump). With `--view` it browses the rooms instead: Left/Right change screen,
Up/Down change area. Without imported assets it shows a test screen with one box per NES button.
