#!/usr/bin/env python3
"""Decode rooms from the ROM and check them against the emulator's nametable.

  rooms.py ROM                                   # list the areas
  rooms.py ROM --check LAYER AREA SCREEN DUMP    # DUMP: nametable.bin saved by nametable.lua
  rooms.py ROM --pack FILE                       # compare the importer's output

Independent reference for the C++ importer. Format: see docs/ROM_NOTES.md.
"""
import argparse
import sys
from pathlib import Path

from dis6502 import load_prg, prg_offset

FIXED, DATA = 7, 3
AREA_TABLE, RANGE_TABLE, THEME_LIST_TABLE = 0xF5B8, 0xF564, 0xF1DB
AREA_LISTS_END, BLOCK_TABLE, PALETTE_TABLE = 0xF658, 0xF4E0, 0xF520
LAYERS, THEMES = 4, 10
COLUMNS, ROWS, SCREEN_BYTES = 8, 6, 48


def byte(prg, address, bank=FIXED):
    return prg[prg_offset(bank, address)]


def word(prg, address, bank=FIXED):
    return byte(prg, address, bank) | byte(prg, address + 1, bank) << 8


def themes_of(prg, pointer, start, end):
    """Theme of each screen: a single value, or $80 followed by (last column, theme) pairs."""
    result = []
    for screen in range(start, end):
        entry = pointer
        if byte(prg, entry) >= 0x80:
            entry += 1
            while byte(prg, entry) < screen * COLUMNS:
                entry += 2
            entry += 1
        result.append(byte(prg, entry))
    return result


def areas(prg):
    for layer in range(LAYERS):
        first = word(prg, AREA_TABLE + 2 * layer)
        last = word(prg, AREA_TABLE + 2 * layer + 2) if layer + 1 < LAYERS else AREA_LISTS_END
        ranges = word(prg, RANGE_TABLE + 2 * layer)
        theme_lists = word(prg, THEME_LIST_TABLE + 2 * layer)
        for index in range((last - first) // 4):
            start, end = byte(prg, ranges + 2 * index), byte(prg, ranges + 2 * index + 1)
            yield {"layer": layer, "index": index, "first_screen": start,
                   "map": word(prg, first + 4 * index),
                   "themes": themes_of(prg, word(prg, theme_lists + 2 * index), start, end)}


def blocks(prg, theme):
    """List of (attribute, 16 tile ids)."""
    base = word(prg, BLOCK_TABLE + 4 * theme)
    offset = byte(prg, base, DATA)
    return [(byte(prg, base + 1 + i, DATA),
             [byte(prg, base + offset + 16 * i + t, DATA) for t in range(16)])
            for i in range(offset - 1)]


def screen_blocks(prg, area, screen):
    start = area["map"] + screen * SCREEN_BYTES
    return [byte(prg, start + i, DATA) for i in range(SCREEN_BYTES)]


def pack_rooms(path):
    """Themes (blocks) and areas (screens as (theme, block ids)) read from the asset pack."""
    data = path.read_bytes()
    number = lambda o, n=2: int.from_bytes(data[o:o + n], "little")
    assert data[:4] == b"GDAP" and number(4, 4) == 10, "not a version 10 asset pack"
    sections = {data[o:o + 4]: number(o + 4, 4) for o in range(32, 32 + 12 * number(28, 4), 12)}
    pos = sections[b"THEM"] + 2
    themes, limits = [], []
    for _ in range(number(pos - 2)):
        limits.append(list(data[pos + 5:pos + 8]))
        count = number(pos + 8)
        pos += 10
        themes.append([(data[pos + 17 * i], list(data[pos + 17 * i + 1:pos + 17 * i + 17]))
                       for i in range(count)])
        pos += 17 * count
    pos = sections[b"AREA"] + 2
    areas_found = []
    for _ in range(number(pos - 2)):
        layer, index, first, count = data[pos], data[pos + 1], data[pos + 2], number(pos + 3)
        pos += 5
        screens = [(data[pos + 49 * s], list(data[pos + 49 * s + 1:pos + 49 * s + 49]))
                   for s in range(count)]
        pos += 49 * count
        pos += 1 + 4 * data[pos]  # moving platforms
        for _ in range(2):  # the two enemy lists
            pos += 1 + 6 * data[pos]
        areas_found.append((layer, index, first, screens))
    return themes, limits, areas_found


def check_pack(prg, path):
    themes, limits, packed = pack_rooms(path)
    expected = [(a["layer"], a["index"], a["first_screen"],
                 [(theme, screen_blocks(prg, a, s)) for s, theme in enumerate(a["themes"])])
                for a in areas(prg)]
    same = packed == expected and themes == [blocks(prg, t) for t in range(THEMES)]
    for theme in range(THEMES):
        pointer = word(prg, BLOCK_TABLE + 4 * theme + 2)
        same = same and limits[theme] == [byte(prg, pointer + i) for i in range(3)]
    screens = sum(len(a[3]) for a in packed)
    print("{} areas, {} screens: {}".format(len(packed), screens, "match" if same else "DIFFER"))
    return 0 if same else 1


def check(prg, area, screen, dump):
    """Compares the drawn part of the playfield: tile rows 6-27 and their attributes."""
    nametable = dump.read_bytes()[:0x400]
    table = blocks(prg, area["themes"][screen])
    ids = screen_blocks(prg, area, screen)
    wrong = 0
    for row in range(ROWS):
        for column in range(COLUMNS):
            attribute, tiles = table[ids[row * COLUMNS + column]]
            mask = 0xF0 if row == 0 else 0xFF  # the status bar covers the top half
            wrong += (nametable[0x3C0 + (row + 1) * 8 + column] & mask) != (attribute & mask)
            for y in range(2 if row == 0 else 0, 4):
                offset = (4 + row * 4 + y) * 32 + column * 4
                wrong += sum(a != b for a, b in zip(nametable[offset:offset + 4],
                                                    tiles[y * 4:y * 4 + 4]))
    print("mismatching tiles and attributes:", wrong)
    return 1 if wrong else 0


def main():
    parser = argparse.ArgumentParser(
        description=__doc__, formatter_class=argparse.RawTextHelpFormatter)
    parser.add_argument("rom")
    parser.add_argument("--check", nargs=4, metavar=("LAYER", "AREA", "SCREEN", "DUMP"))
    parser.add_argument("--pack", type=Path, help="compare the importer's asset pack")
    args = parser.parse_args()
    prg = load_prg(args.rom)
    if args.pack:
        sys.exit(check_pack(prg, args.pack))
    everything = list(areas(prg))
    if args.check:
        layer, index, screen = (int(v) for v in args.check[:3])
        area = next(a for a in everything if (a["layer"], a["index"]) == (layer, index))
        sys.exit(check(prg, area, screen, Path(args.check[3])))
    for area in everything:
        print("{layer}:{index:<2} map 3:{map:04X} first screen {first_screen} themes {themes}"
              .format(**area))


if __name__ == "__main__":
    main()
