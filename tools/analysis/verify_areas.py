#!/usr/bin/env python3
"""Force the original to load every area, then compare its screen with our decoding.

  verify_areas.py ROM           # about 6 minutes; output in local/areas/
  verify_areas.py ROM --reuse   # compare again without running the emulator

Checks nametable (tiles and attributes), graphics set (theme + 2) and palette.
"""
import subprocess
import sys
from pathlib import Path

import rooms
from dis6502 import load_prg

REPO = Path(__file__).resolve().parents[2]
PROBES = REPO / "tools" / "emu" / "probes"
START_GAME = ["--input", "300-310:start", "--input", "700-710:start", "--input", "1100-1110:start"]


def palette_of(prg, theme, layer):
    """Colours of the background palettes the game uses for a theme on a layer."""
    script = rooms.byte(prg, rooms.PALETTE_TABLE + theme * 4 + layer)
    pointer = rooms.word(prg, 0xC48A + 2 * script)
    return bytes(rooms.byte(prg, pointer + 2 + i) for i in range(16))


def column_matches(prg, area, nametables, column, slot):
    """Whether a map column is drawn in one of the 16 block columns of the two nametables."""
    screen, x = divmod(column, rooms.COLUMNS)
    table = rooms.blocks(prg, area["themes"][screen])
    ids = rooms.screen_blocks(prg, area, screen)
    base, slot_x = (slot // rooms.COLUMNS) * 0x400, slot % rooms.COLUMNS
    for row in range(rooms.ROWS):
        attribute, tiles = table[ids[row * rooms.COLUMNS + x]]
        mask = 0xF0 if row == 0 else 0xFF  # the status bar covers the top half
        if (nametables[base + 0x3C0 + (row + 1) * 8 + slot_x] ^ attribute) & mask:
            return False
        for y in range(2 if row == 0 else 0, 4):
            offset = base + (4 + row * 4 + y) * 32 + slot_x * 4
            if nametables[offset:offset + 4] != bytes(tiles[y * 4:y * 4 + 4]):
                return False
    return True


def windows(prg, area, nametables):
    """First columns (relative to the area) of the screen-wide windows found in video memory, at
    any scroll. Columns outside the area are ignored: after a forced load the camera may start
    there and the original then draws unrelated data. At least half a screen must be inside."""
    width = len(area["themes"]) * rooms.COLUMNS
    half = rooms.COLUMNS // 2
    found = []
    for first in range(half - rooms.COLUMNS, width - half + 1):
        inside = [c for c in range(first, first + rooms.COLUMNS) if 0 <= c < width]
        if any(all(column_matches(prg, area, nametables, c, (c + shift) % 16) for c in inside)
               for shift in range(16)):
            found.append(first)
    return found


def run_area(rom, prg, area, reuse):
    out = REPO / "local" / "areas" / "{layer}_{index}".format(**area)
    out.mkdir(parents=True, exist_ok=True)
    force = out / "force.lua"
    force.write_text("FORCE_LAYER, FORCE_AREA = {layer}, {index}\n".format(**area))
    probes = [force, PROBES / "force_area.lua", PROBES / "nametable.lua", PROBES / "gfx_uploads.lua"]
    command = [sys.executable, str(REPO / "tools" / "emu" / "run_mesen.py"), rom, "--frames", "1500",
               "--screenshot", "1500", "--out", str(out)] + START_GAME
    for probe in probes:
        command += ["--probe", str(probe)]
    if not reuse:
        subprocess.run(command, check=True, stdout=subprocess.DEVNULL)

    matching = windows(prg, area, (out / "nametable.bin").read_bytes())
    sets = [int(line.split(",")[2]) for line in (out / "gfx.csv").read_text().splitlines()
            if line.startswith("set,")]
    palette = (out / "palette.bin").read_bytes()[:16]
    theme = area["themes"][max(matching[0], 0) // rooms.COLUMNS] if matching else None
    return matching, theme, bool(matching) and sets[-1] == theme + 2, \
        bool(matching) and palette[1:] == palette_of(prg, theme, area["layer"])[1:]


def main():
    rom = sys.argv[1]
    prg = load_prg(rom)
    failures = 0
    for area in rooms.areas(prg):
        matching, theme, set_ok, palette_ok = run_area(rom, prg, area, "--reuse" in sys.argv)
        ok = bool(matching) and set_ok and palette_ok
        failures += not ok
        print("{}:{:<2} columns {} theme {} set {} palette {}".format(
            area["layer"], area["index"], matching or "NONE", theme, set_ok, palette_ok), flush=True)
    print("failed areas:", failures)
    sys.exit(1 if failures else 0)


if __name__ == "__main__":
    main()
