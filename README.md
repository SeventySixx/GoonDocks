<p align="center"><img src="images/logo.png" alt="GoonDocks" width="640"></p>

# GoonDocks

A native PC port of the NES platformer *The Goonies II*, written from scratch in C++20 with SDL3,
for the preservation of the game. It runs no emulator: the game's behaviour is rewritten in C++,
and its data is read from your own copy of the cartridge.

**This project distributes no ROM, graphics, music or other proprietary material**, and is not
affiliated with or endorsed by Konami, Warner Bros. or Nintendo. You need your own dump of the
USA cartridge.

## Status
The whole game is there, from the title to the ending: world, rooms, items, enemies, weapons,
sound, the demo of play and the original's passwords (they work both ways). It is compared with the
original frame by frame and has been tried by hand; a few small timing differences remain.

Runs on Windows and Linux.

## Playing on Windows
Take `GoonDocks-v<version>-Windows-x64.zip` from the
[releases](https://github.com/SeventySixx/GoonDocks/releases), unpack it anywhere and run
`goondocks.exe`. The first time it opens the setup window: drop your ROM on it (or click to browse
for the file) and press **PLAY**.

There is no ready-made package for Linux yet: build it as below.

## Building
You need CMake 3.25+, Ninja, Git, a C++20 compiler (Clang from llvm-mingw on Windows, GCC or Clang
on Linux) and the SDL 3.4+ development files (Ubuntu 26.04: `libsdl3-dev`).

Build (on Linux use `linux-debug` in place of `windows-debug`):

    cmake --preset windows-debug -DCMAKE_PREFIX_PATH=<SDL3 install dir>
    cmake --build --preset windows-debug

Import your ROM, once (and again if a new version asks for it): run

    build/windows-debug/bin/goondocks-setup

then drop the ROM on the window (or click to browse for it) and press PLAY. Without a window:

    build/windows-debug/bin/goondocks-import "Goonies II, The (USA).nes"

The assets are written next to the importer, or to your user data directory if that folder is
read-only; `--output DIR` chooses another place.

Play:

    build/windows-debug/bin/goondocks

## Controls
| NES        | Keyboard    | Gamepad      |
|------------|-------------|--------------|
| D-pad      | Arrows      | D-pad        |
| A (jump)   | X           | South button |
| B (yo-yo)  | Z           | West button  |
| Start      | Enter       | Start        |
| Select     | Right Shift | Back         |

**F1** (on a gamepad, both sticks pressed together: L3+R3) opens the menu, which pauses the game: return to the title or quit, change the keys and
gamepad buttons, the window's size, fullscreen and the pixel shape, the volume. What you change is
saved in `settings.ini`, beside the program or in your user data directory.

Its **Mods** tab has screen filters in the style of old hardware: smooth edges, composite video,
sharp bilinear, scanlines, handheld LCD and CRT. Switch on as many as you like, put them in the
order you want (they apply from the top down) and adjust each one; **See-through menu** lets the
game show behind that tab, to see each change as you make it. They need a graphics card with
Vulkan or Direct3D 12; without one the game simply draws as usual. The filters are a small module
of their own, [libs/retrofx](libs/retrofx/README.md), usable by other SDL3 games.

## How to play
Free the six Goonies, then Annie.

- **Title:** Start opens the menu, Select moves the pointer, Start begins. CONTINUE asks for a
  password: Left/Right change the symbol, A and B move between symbols, Start on END accepts it.
- **Outside:** walk, jump, crouch and climb; ladders lead to other areas and Up at a door enters a
  room. B throws the yo-yo. In flooded areas A swims.
- **In a room:** Up and Down pick a command and A gives it. GO, then a direction, takes that way
  out; HIT moves a fist with the arrows and strikes with A; TAKE picks up what is there; TOOLS
  uses what you have taken.
- **Start** opens the pause menu: the map, what you carry, and the choice of weapon, sub-weapon and
  shoes. **Select** pauses with its jingle.
- **After the last life:** Start goes on; Select shows the password, then gives the game up.

## Options
    goondocks [--scale N] [--ntsc-aspect] [--assets DIR] [--area LAYER:AREA] [--screen N] [--view]

`--scale` sets the size of the window and `--ntsc-aspect` the shape of the original's picture.
`--area` (with `--screen`) skips the title and plays from that place; `--view` browses the rooms.

## Development
Tests: `ctest --preset windows-debug` (those that need the ROM run only where it is available).

The Windows package:

    cmake --preset windows-release -DCMAKE_PREFIX_PATH=<SDL3 install dir>
    cmake --build --preset windows-release --target package

- [Architecture](docs/public/ARCHITECTURE.md)
- [Testing and tools](docs/public/TESTING.md)
- [Decisions](docs/public/DECISIONS.md)
- [Roadmap](docs/public/ROADMAP.md)

## License
Copyright (C) 2026 SeventySixx

GoonDocks is free software: you can redistribute it and/or modify it under the terms of the GNU
General Public License as published by the Free Software Foundation, either version 3 of the
License, or (at your option) any later version. It comes without any warranty; see [LICENSE](LICENSE).

The license covers this project's own code and documents, not the original game or anything read
from your cartridge. `libs/retrofx` is under the MIT license; its shaders by others are in the
public domain.
