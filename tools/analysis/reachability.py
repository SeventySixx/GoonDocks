#!/usr/bin/env python3
"""Lists the areas that cannot be reached from the first one.

  reachability.py ROM

Follows ladders, gaps between flooded areas, doors and the exits of first-person rooms, with every
door and hidden way open. An area counts as a whole, except that the flooded part of a half flooded one is apart
(a wall separates them): whether the player can walk or swim from one place of an area to another
is not checked, so this finds missing links, not all of them.
"""
import argparse
import pathlib
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import rooms  # noqa: E402
from dis6502 import load_prg  # noqa: E402

START = (0, 2)
WATER = 2  # The theme of flooded screens.


def fixed_byte(prg, address):
    return prg[7 * 0x4000 + address - 0xC000]


def fixed_word(prg, address):
    return fixed_byte(prg, address) | fixed_byte(prg, address + 1) << 8


def room_byte(prg, address):
    return prg[0x4000 + address - 0x8000]


def room_word(prg, address):
    return room_byte(prg, address) | room_byte(prg, address + 1) << 8


def kind(prg, area, x, y):
    """0 nothing, 1 ladder (in water, a gap), 2 solid."""
    screen = x // 256 - area["first_screen"]
    if not 0 <= screen < len(area["themes"]) or not 48 <= y <= 223:
        return 0
    theme = area["themes"][screen]
    limits = rooms.word(prg, rooms.BLOCK_TABLE + 4 * theme + 2)
    row = y // 8 - 4
    block = rooms.screen_blocks(prg, area, screen)[row // 4 * 8 + x % 256 // 32]
    tile = rooms.blocks(prg, theme)[block][1][row % 4 * 4 + x % 256 // 8 % 4]
    if tile < rooms.byte(prg, limits):
        return 0
    return 1 if tile < rooms.byte(prg, limits + 1) else 2


def columns(area):
    left = area["first_screen"] * 256
    return range(left, left + len(area["themes"]) * 256, 8)


def theme_at(area, x):
    screen = x // 256 - area["first_screen"]
    return area["themes"][screen] if 0 <= screen < len(area["themes"]) else None


def node(areas, key, x):
    """The part of an area a world column is in."""
    themes = areas[key]["themes"]
    half_flooded = WATER in themes and any(theme != WATER for theme in themes)
    return key + ("water",) if half_flooded and theme_at(areas[key], x) == WATER else key


def ladder_links(prg, areas):
    """Climbing down needs a ladder and nothing solid under it; the area below needs nothing, as
    the player goes on climbing into it. Climbing up needs the ladder to reach the top."""
    for (layer, index), area in areas.items():
        for x in columns(area):
            down = any(kind(prg, area, x, y) == 1
                       and all(kind(prg, area, x, v) != 2 for v in range(y, 232, 8))
                       for y in range(48, 228, 8))
            other, column = (layer, index + 1), x
            if layer == 2 and x < 256:
                other, column = (0, index + 1), x + 0x6A0
            if down and other in areas:
                yield node(areas, (layer, index), x), node(areas, other, column)
            up = kind(prg, area, x, 48) != 0 and kind(prg, area, x, 64) == 1
            other, column = (layer, index - 1), x
            if layer == 0 and index - 1 == 4 and x >= 6 * 256:
                other, column = (2, 4), x - 0x6A0
            if up and other in areas:
                yield node(areas, (layer, index), x), node(areas, other, column)


def gap_links(prg, areas):
    """Flooded areas joined by a gap in the floor of one and in the ceiling of the other."""
    for (layer, index), area in areas.items():
        below = areas.get((layer, index + 1))
        if below is None:
            continue
        for x in columns(area):
            if theme_at(area, x) != WATER or theme_at(below, x) != WATER:
                continue
            if (any(kind(prg, area, x, y) == 1 for y in (184, 200, 216))
                    and any(kind(prg, below, x, y) == 1 for y in (56, 64, 72))):
                upper = node(areas, (layer, index), x)
                lower = node(areas, (layer, index + 1), x)
                yield upper, lower
                yield lower, upper


def room_exits(prg, room):
    """Where the exits of a room lead, through its inner views: (area, world column)."""
    pending = [room_byte(prg, 0x9C8F + room)]
    seen = set()
    while pending:
        character = pending.pop()
        if character in seen:
            continue
        seen.add(character)
        at = room_word(prg, 0xA67B + 2 * character)
        mask = room_byte(prg, at)
        at += 1
        # Ways up that have to be opened have their record already: bits 6 and 7 of the mask, or
        # the flags of the room's contents, say there is one.
        flags = room_byte(prg, room_word(prg, 0xA381 + 2 * character) + 2)
        # A room with a pool has one too, taken with the diving suit (1:9C84 lists them).
        pool = character in [room_byte(prg, 0x9C84 + i) for i in range(11)]
        if mask & 0xC0 or flags & 3 or pool:
            mask |= 0x08
        for direction in range(4):
            if mask >> direction & 1:
                place, column, row = (room_byte(prg, at + i) for i in range(3))
                at += 3
                if column == 0xFF:
                    pending.append(row)
                else:
                    yield (place & 0x0F, place >> 4), column * 16


def door_links(prg, areas):
    for (layer, index) in areas:
        at = fixed_word(prg, fixed_word(prg, 0xF359 + 2 * layer) + 2 * index)
        while fixed_byte(prg, at) != 0xFF:
            x = (fixed_byte(prg, at) & 1) * 1024 + (fixed_byte(prg, at + 1) & 0xF8) * 4
            for other, column in room_exits(prg, fixed_byte(prg, at) >> 1):
                yield node(areas, (layer, index), x), node(areas, other, column)
            at += 3


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("rom")
    prg = load_prg(parser.parse_args().rom)
    areas = {(a["layer"], a["index"]): a for a in rooms.areas(prg)}
    # An area that shares its map with the next one of its layer is a second entry for it.
    for layer, index in list(areas):
        after = areas.get((layer, index + 1))
        if after and after["map"] == areas[layer, index]["map"]:
            del areas[layer, index]
    links = [link for find in (ladder_links, gap_links, door_links) for link in find(prg, areas)]
    reached, pending = {START}, [START]
    while pending:
        here = pending.pop()
        for source, target in links:
            if source == here and target not in reached:
                reached.add(target)
                pending.append(target)
    parts = set(areas) | {end for link in links for end in link}
    missing = sorted(parts - reached)
    print("{} of {} parts reached".format(len(reached), len(parts)))
    print("missing:", " ".join("{}:{}".format(*p[:2]) + "".join(p[2:]) for p in missing) or "none")
    sys.exit(1 if missing else 0)


if __name__ == "__main__":
    main()
