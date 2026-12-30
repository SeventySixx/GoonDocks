<p align="center">
  <img src="images/logo.png" alt="GoonDocks" width="640">
</p>

# GoonDocks

**GoonDocks** is a native PC reimplementation of *The Goonies II* (NES, 1987), written from scratch in C++20 using SDL3.

The project aims to preserve the original game while making it accessible on modern systems. Rather than relying on emulation, GoonDocks reimplements the game engine and uses data extracted locally from the original NES cartridge.

Available for **Windows and Linux**.

No ROMs or proprietary game assets are distributed with this project. A ROM dump of the original USA cartridge is required.

## Project status

The game is fully playable from the title screen to the ending.

- Complete game world, rooms, items, enemies and weapons
- Original gameplay mechanics, music and sound effects
- Original attract mode
- Password compatibility with the NES version, in both directions
- Keyboard and gamepad support
- Configurable display and audio settings
- An optional widescreen mode, up to 21:9
- Eight palettes: the usual one, three worked out from the console's video signal and four made up
- Retro display filters, with phosphor persistence, CRT masks, chromatic aberration and a curved
  screen among them
- Rewind through the last ten seconds, with the look and sound of a video tape
- Quick saves in four slots, usable across builds and systems, each with a picture, the area, the
  date and the time
- An autosave on coming into another area
- Keys and gamepad buttons of your choice for quick save, quick load and rewind
- A pause while the window is not the active one
- A gamepad vibration when you are hit
- Switching between window and full screen with Alt+Enter
- The ROM can be given inside an archive (zip, rar, 7z, tar.gz and others)
- Native Windows and Linux support

Accuracy is checked through frame-by-frame comparisons with the original game and manual playtesting. Minor timing differences remain.

## Getting started

Download the latest version from the [Releases](https://github.com/SeventySixx/GoonDocks/releases) page.

### Windows

1. Download `GoonDocks-v<version>-Windows-x64.zip`.
2. Extract the archive to a directory of your choice.
3. Run `goondocks.exe`.

### Linux

Either download `GoonDocks-v<version>-Linux-x64.AppImage`, make it executable and run it, or:

1. Download `GoonDocks-v<version>-Linux-x64.tar.gz`.
2. Extract the archive to a directory of your choice.
3. Run `./goondocks`.

The Linux release requires an x86-64 system with glibc 2.35 or later (Ubuntu 22.04 or equivalent). SDL3 is included.

### First launch

On first launch, GoonDocks opens the setup window.

Drag and drop your *The Goonies II (USA)* ROM into the window, or browse for the file, then click **PLAY**.
The ROM may be the `.nes` file itself or an archive holding it: zip, rar, 7z, tar (also `.tar.gz`,
`.tar.bz2`, `.tar.xz`), or a single file compressed with gzip, bzip2 or xz. Archives protected by a
password or split in several parts are not supported.

The required game assets are extracted locally. This operation normally needs to be performed only once, unless a future release requires a new import.

### RecompLauncher

Both archives carry a `recomplauncher.json`, so that
[RecompLauncher](https://recomplauncher.com) can ask for the ROM, import it and start the game by
itself.

## Controls

| NES | Keyboard | Gamepad |
| --- | --- | --- |
| D-pad | Arrow keys | D-pad |
| A (Jump) | X | A button |
| B (Attack) | Z | X button |
| Start | Enter | Start |
| Select | Right Shift | Select |
| GoonDocks menu | F1 | L3 + R3 |
| Window / full screen | Alt + Enter | |
| Quick save | F5 | L3 + R1 |
| Quick load | F9 | L3 + L1 |
| Previous / next save slot | F6 / F7 | (in the menu) |
| Rewind (hold) | Backspace | L2 (left trigger) |

Keyboard and gamepad bindings can be changed in the GoonDocks menu. The menu is driven by the arrow
keys or the D-pad, by the mouse, and on a gamepad also by the shoulder buttons, which change tab.

Quick save, quick load and rewind can be bound too. The game pauses while its
window is not the active one, and a gamepad that can vibrates when the player is hit; the vibration
can be turned off in the Controls tab.

## Settings

Press **F1** or **L3 + R3** to open the GoonDocks menu. The game is paused while the menu is open.

The menu provides access to:

- Keyboard and gamepad configuration
- Window size and fullscreen mode
- Display aspect ratio, widescreen and palette
- Audio volume
- Retro display filters
- Saving, loading and choosing the save slot
- Return to title screen
- Quit game

Settings are stored in `settings.ini`, either alongside the executable or in the user data directory.

### Quick saves

A game can be saved at any moment into one of four slots, and taken up again from that exact
frame; only the music starts over. The original passwords keep working as before.

Saves (`save1.sav` to `save4.sav`) lie next to `settings.ini`, and the one a new save replaces is
kept as `.bak`. They do not depend on how GoonDocks was built: a save made on one system or by an
older version can be loaded on another.

Besides the four slots there is an autosave, written by the game each time it
comes into another area (`autosave.sav`); it can be turned off in the General tab, and is chosen like
a slot, to be loaded. For the slot in use the menu shows the screen the game was saved on, the area,
the date and the time.

### Rewind

Holding Backspace or the left trigger takes the game back, at twice its speed, through its last ten
seconds, with the look and sound of a video tape wound back (the look needs the same graphics card
as the display filters). It goes on from where the key is let go. When the ten seconds are
over, the game goes on by itself.

### Widescreen

Widescreen, off by default, is turned on in the **Video** tab or with `--widescreen`. The playfield
then takes the width of the window, up to 21:9; screens that do not scroll stay centred.

It is not only a wider picture: enemies and objects appear and vanish at the new edges, enemies act
and can be hit there, weapons reach as far, and moving platforms start as soon as they are in sight.
A wide game therefore does not play exactly like the original. With widescreen off, nothing changes.

### Palettes

The **Palette** row of the **Video** tab, or `--palette`, chooses the colours:

- **Standard**, the default
- **Composite**, **Vivid** and **Soft**, worked out from the video signal of the console
- **Pirate**, **Pocket**, **Noir** and **Neon**, made up: four shades each, by brightness alone

### Display filters

The **Mods** tab includes a selection of filters inspired by classic display hardware:

- Edge smoothing
- Composite video
- Sharp bilinear
- Scanlines
- Handheld LCD
- CRT
- Phosphor persistence
- CRT masks (aperture grille, slots, dots)
- Chromatic aberration
- Curved screen with a frame

There are two edge smoothing filters, Scale2x and xBR-mlv4, the second of which also follows long
slopes. Of the two edge smoothing filters one can be on at a time, and they stay at the top of the list.

Multiple filters can be enabled, combined, reordered and configured individually. Filters are applied from top to bottom.

The **See-through menu** option keeps the game visible behind the settings menu, allowing changes to be previewed in real time.

Display filters require a graphics card with Vulkan or Direct3D 12 support. Standard rendering remains available on unsupported hardware.

The filter system is implemented as a standalone, reusable SDL3 module: [RetroFX](libs/retrofx/README.md).

## Gameplay

The objective is to rescue the six Goonies, followed by Annie.

### Title screen

- Press **Start** to open the main menu.
- Use **Select** to move between options and **Start** to confirm.
- Select **CONTINUE** to enter a password.
- Use Left and Right to change a symbol, and A and B to move between symbols.
- Press **Start** on END to confirm the password.

### Exploration

- Walk, jump, crouch and climb to explore the world.
- Use ladders to reach other areas.
- Press Up in front of a door to enter a room.
- Press B to attack with the yo-yo or equipped weapon.
- Press A to swim in flooded areas.

### Rooms

Use Up and Down to select a command and press A to confirm.

| Command | Action |
| --- | --- |
| GO | Select a direction to leave the room |
| HIT | Move the fist with the directional buttons and strike with A |
| TAKE | Collect available items |
| TOOLS | Use collected tools |

### Pause and inventory

Press **Start** to access the map, inventory and equipment selection, including weapons, sub-weapons and shoes.

Press **Select** to pause the game.

### Game over

After losing the last life, press **Start** to continue or **Select** to display the password and end the game.

## Building from source

### Requirements

- CMake 3.25 or later
- Ninja
- Git
- A C++20-compatible compiler
  - Windows: Clang (llvm-mingw)
  - Linux: GCC or Clang
- SDL3 development files, version 3.4 or later
  - Ubuntu 26.04: `libsdl3-dev`

The first configuration downloads libarchive, zlib, bzip2 and XZ Utils (checked against fixed
SHA-256 sums) and builds them for the importers; it takes a few minutes.

### Build

```sh
cmake --preset windows-debug -DCMAKE_PREFIX_PATH="<SDL3 install dir>"
cmake --build --preset windows-debug
```

On Linux, use the `linux-debug` preset instead of `windows-debug`.

### Import game assets

Run the setup utility:

```sh
build/windows-debug/bin/goondocks-setup
```

Select your ROM and click **PLAY**.

Alternatively, assets can be imported directly from the command line:

```sh
build/windows-debug/bin/goondocks-import "Goonies II, The (USA).nes"
```

The importer takes an archive holding the ROM as well.

By default, assets are stored alongside the importer. If the directory is read-only, the user data directory is used instead.

Use `--output DIR` to specify a different destination.

### Run

```sh
build/windows-debug/bin/goondocks
```

On Linux, replace `windows-debug` with `linux-debug` in the paths above.

## Command-line options

```sh
goondocks [--scale N] [--ntsc-aspect] [--widescreen] [--palette NAME] [--assets DIR] [--area LAYER:AREA] [--screen N] [--view]
```

| Option | Description |
| --- | --- |
| `--scale N` | Set the window scale |
| `--ntsc-aspect` | Use the original NTSC display aspect ratio |
| `--widescreen` | Widescreen playfield (also in the Video tab) |
| `--palette NAME` | NES palette: standard, composite, vivid, soft, pirate, pocket, noir or neon (also in the Video tab) |
| `--assets DIR` | Specify a custom asset directory |
| `--area LAYER:AREA` | Start directly in a specific area |
| `--screen N` | Specify the starting screen |
| `--view` | Browse game rooms |

The `--area`, `--screen` and `--view` options are primarily intended for development and testing.

## Development

### Running tests

```sh
ctest --preset windows-debug
```

Tests that depend on original game data are run only when the required ROM is available.

### Building the release packages

```sh
cmake --preset windows-release -DCMAKE_PREFIX_PATH="<SDL3 install dir>"
cmake --build --preset windows-release --target package
```

On Linux use `linux-release` in both commands, which makes a `.tar.gz` with SDL beside the programs.
GitHub Actions builds and tests both systems on every push, and a `v*` tag drafts a release with the
three packages.

### Documentation

- [Architecture](docs/public/ARCHITECTURE.md)
- [Testing and tools](docs/public/TESTING.md)
- [Technical decisions](docs/public/DECISIONS.md)
- [Roadmap](docs/public/ROADMAP.md)
- [RetroFX](libs/retrofx/README.md)

## Respect copyright

**The Goonies II** was developed and published by Konami in 1987 for the Nintendo Entertainment System (NES), under license from Warner Bros. The game and all associated intellectual property rights belong to their respective rights holders.

GoonDocks is an unofficial fan project. It is not affiliated with, endorsed by or sponsored by Konami, Warner Bros. or Nintendo. **The Goonies**, **Nintendo**, **NES** and other names and trademarks belong to their respective owners and are used solely for identification and compatibility purposes.

GoonDocks does not include the original game, its ROM image, source code, graphics, sprites, level data, music or sound effects. You must provide your own legally obtained copy of The Goonies II for NES (USA).

Game data and assets extracted or generated on your computer are for personal use only. Do not share, upload or distribute them.

Issues, pull requests or discussions containing ROM images, files extracted from the original game or links to pirated copies will be removed.

Follow the copyright laws of your country. Whether you may dump a game cartridge you own for personal use varies from country to country; that is your responsibility.

**In no case is piracy of any kind accepted, encouraged or condoned.**

## License

Copyright (C) 2026 SeventySixx

GoonDocks is licensed under the GNU General Public License, version 3 or later (GPL-3.0-or-later).

This software is provided without warranty. See [LICENSE](LICENSE) for the full license terms.

The license applies exclusively to the original code and documentation of this project. It does not cover the original game or any data extracted from the cartridge.

The setup window and the command-line importer read archives with
[libarchive](https://libarchive.org), zlib, bzip2 and liblzma, each under its own permissive licence.

[RetroFX](libs/retrofx/README.md) is licensed under the MIT License. Third-party shaders included in the module are in the public domain, or MIT (xBR).

The filters taken from others are sharp bilinear (Themaister), lcd3x (Gigaherz) and CRT (Timothy
Lottes), and xBR-mlv4 (Hyllian, MIT), from [libretro slang-shaders](https://github.com/libretro/slang-shaders). The licences of the
software inside the packages are in [THIRD-PARTY.txt](packaging/THIRD-PARTY.txt).


<p align="center">
  <a href="https://recomplauncher.com/game/goondocks"><picture><source media="(prefers-color-scheme: dark)" srcset="https://recomplauncher.com/assets/press/launcher/badge-light.svg"><img alt="Get it on RecompLauncher" src="https://recomplauncher.com/assets/press/launcher/badge-dark.svg" height="42"></picture></a>
<a href="https://quiverlauncher.com/apps/the-goonies-ii-goondocks">
  <img src="https://quiverlauncher.com/badges/available-on-quiver-compact.png" alt="Available on Quiver Launcher" height="42" />
</a>

</p>