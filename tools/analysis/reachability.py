#!/usr/bin/env python3
"""Lists the areas that cannot be reached from the first one.

  reachability.py ROM

Follows ladders, doors and the exits of first-person rooms, with every door open. An area counts as
a whole: whether the player can walk (or swim) from one part of it to another is not checked, so
this finds missing links, not all of them.
"""
import argparse
import pathlib
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import rooms  # noqa: E402
from dis6502 import load_prg  # noqa: E402

START = (0, 2)


def fixed_byte(prg, address):
    return prg[7 * 0x4000 + address - 0xC000]


def fixed_word(prg, address):
    return fixed_byte(prg, address) | fixed_byte(prg, address + 1) << 8


def room_byte(prg, address):
    return prg[0x4000 + address - 0x8000]


def room_word(prg, address):
    return room_byte(prg, address) | room_byte(prg, address + 1) << 8


def is_ladder(prg, area, x, y):
    screen = x // 256 - area["first_screen"]
    if not 0 <= screen < len(area["themes"]):
        return False
    theme = area["themes"][screen]
    limits = rooms.word(prg, rooms.BLOCK_TABLE + 4 * theme + 2)
    row = (y & 0xF8) // 8 - 4
    block = rooms.screen_blocks(prg, area, screen)[row // 4 * 8 + x % 256 // 32]
    tile = rooms.blocks(prg, theme)[block][1][row % 4 * 4 + x % 256 // 8 % 4]
    return rooms.byte(prg, limits) <= tile < rooms.byte(prg, limits + 1)


def ladder_links(prg, areas):
    """Areas joined by a ladder that leaves the bottom of one and enters the top of the other."""
    for (layer, index), area in areas.items():
        left = area["first_screen"] * 256
        for x in range(left, left + len(area["themes"]) * 256, 8):
            other, column = (layer, index + 1), x
            if layer == 2 and x < 256:
                other, column = (0, index + 1), x + 0x6A0
            if (other in areas and is_ladder(prg, area, x, 216)
                    and is_ladder(prg, areas[other], column, 64)):
                yield (layer, index), other
                yield other, (layer, index)


def room_exits(prg, room):
    """The areas reached by the exits of a room, through its inner views."""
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
        for direction in range(4):
            if mask >> direction & 1:
                place, column, row = (room_byte(prg, at + i) for i in range(3))
                at += 3
                if column == 0xFF:
                    pending.append(row)
                else:
                    yield place & 0x0F, place >> 4


def door_links(prg, areas):
    for layer, index in areas:
        at = fixed_word(prg, fixed_word(prg, 0xF359 + 2 * layer) + 2 * index)
        while fixed_byte(prg, at) != 0xFF:
            for other in room_exits(prg, fixed_byte(prg, at) >> 1):
                yield (layer, index), other
            at += 3


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("rom")
    prg = load_prg(parser.parse_args().rom)
    areas = {(a["layer"], a["index"]): a for a in rooms.areas(prg)}
    links = list(ladder_links(prg, areas)) + list(door_links(prg, areas))
    reached, pending = {START}, [START]
    while pending:
        here = pending.pop()
        for source, target in links:
            if source == here and target not in reached:
                reached.add(target)
                pending.append(target)
    missing = sorted(set(areas) - reached)
    print("{} of {} areas reached".format(len(reached), len(areas)))
    print("missing:", " ".join("{}:{}".format(*area) for area in missing) or "none")
    sys.exit(1 if missing else 0)


if __name__ == "__main__":
    main()
