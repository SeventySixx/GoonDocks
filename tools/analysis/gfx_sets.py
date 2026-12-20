#!/usr/bin/env python3
"""Decode the game's compressed graphics sets and check them against an emulator run.

  gfx_sets.py ROM                      # list the sets
  gfx_sets.py ROM --check RUN_DIR      # replay the loads logged by gfx_uploads.lua, compare CHR-RAM
  gfx_sets.py ROM --sheet out.png      # one 256-tile-wide picture per set (needs Pillow)

This is the reference for the C++ importer. Format: see docs/ROM_NOTES.md.
"""
import argparse
import sys
from pathlib import Path

from dis6502 import load_prg, prg_offset

FIXED_BANK = 7
SET_TABLE = 0xC2AD
SET_COUNT = 20
PATTERN_BYTES = 0x2000


def word(prg, offset):
    return prg[offset] | prg[offset + 1] << 8


def set_streams(prg, index):
    """(bank, address) of every compressed stream in a set."""
    offset = prg_offset(FIXED_BANK, word(prg, prg_offset(FIXED_BANK, SET_TABLE) + 2 * index))
    while prg[offset] != 0xFF:
        yield prg[offset], word(prg, offset + 1)
        offset += 3


def decode_stream(prg, bank, address):
    """Returns (PPU destination, bytes)."""
    pos = prg_offset(bank, address)
    target = prg[pos] << 8 | prg[pos + 1]
    pos += 2
    data = bytearray()
    while prg[pos] != 0xFF:
        control = prg[pos]
        pos += 1
        if control < 0x80:  # run of one byte
            data += bytes([prg[pos]]) * (control or 256)
            pos += 1
        else:  # literal bytes
            count = control & 0x7F or 256
            data += prg[pos:pos + count]
            pos += count
    return target, bytes(data)


def rom_sets(prg):
    """Per set, the (PPU destination, bytes) uploads decoded from the ROM."""
    return [[decode_stream(prg, bank, address) for bank, address in set_streams(prg, index)]
            for index in range(SET_COUNT)]


def pack_sets(path):
    """The same structure, read from the importer's asset pack (src/assets/asset_pack.hpp)."""
    data = path.read_bytes()
    assert data[:4] == b"GDAP" and word(data, 4) == 10, "not a version 10 asset pack"
    sections = {data[o:o + 4]: int.from_bytes(data[o + 4:o + 8], "little")
                for o in range(32, 32 + 12 * word(data, 28), 12)}
    pos = sections[b"GFXS"]

    def take():
        nonlocal pos
        pos += 2
        return word(data, pos - 2)

    sets = []
    for _ in range(take()):
        uploads = []
        for _ in range(take()):
            first, count = take(), take()
            planes = bytearray()
            for _ in range(count):
                pixels = data[pos:pos + 64]
                pos += 64
                for bit in (0, 1):
                    planes += bytes(
                        sum((pixels[y * 8 + x] >> bit & 1) << (7 - x) for x in range(8))
                        for y in range(8))
            uploads.append((first * 16, bytes(planes)))
        sets.append(uploads)
    return sets


def apply_set(uploads, memory, written):
    for target, data in uploads:
        for i, value in enumerate(data):
            memory[target + i] = value
            written[target + i] = 1


def check(sets, run):
    memory, written = bytearray(PATTERN_BYTES), bytearray(PATTERN_BYTES)
    loads = []
    for line in (run / "gfx.csv").read_text().splitlines()[1:]:
        event, first, second = line.split(",")
        if event == "set":
            loads.append(int(second))
            apply_set(sets[int(second)], memory, written)
        else:
            print("pattern writes from ${}: {} bytes".format(first, second))
    actual = (run / "chr.bin").read_bytes()
    wrong = [i for i in range(PATTERN_BYTES) if written[i] and memory[i] != actual[i]]
    extra = [i for i in range(PATTERN_BYTES) if not written[i] and actual[i]]
    print("sets loaded:", loads)
    print("decoded bytes: {}, mismatching: {}, non-zero bytes not explained: {}".format(
        sum(written), len(wrong), len(extra)))
    return 0 if loads and not wrong and not extra else 1


def sheet(prg, path):
    from PIL import Image

    columns, rows, shades = 32, 16, (0, 90, 170, 255)
    image = Image.new("L", (columns * 8, SET_COUNT * (rows * 8 + 4)), 128)
    for index in range(SET_COUNT):
        memory = bytearray(PATTERN_BYTES)
        apply_set(rom_sets(prg)[index], memory, bytearray(PATTERN_BYTES))
        for tile in range(PATTERN_BYTES // 16):
            for y in range(8):
                low, high = memory[tile * 16 + y], memory[tile * 16 + 8 + y]
                for x in range(8):
                    value = (low >> (7 - x) & 1) | (high >> (7 - x) & 1) << 1
                    image.putpixel((tile % columns * 8 + x,
                                    index * (rows * 8 + 4) + tile // columns * 8 + y), shades[value])
    image.save(path)


def main():
    parser = argparse.ArgumentParser(
        description=__doc__, formatter_class=argparse.RawTextHelpFormatter)
    parser.add_argument("rom")
    parser.add_argument("--check", type=Path)
    parser.add_argument("--sheet", type=Path)
    parser.add_argument("--pack", type=Path, help="use and verify the importer's asset pack")
    args = parser.parse_args()
    prg = load_prg(args.rom)
    sets = rom_sets(prg)
    if args.pack:
        packed = pack_sets(args.pack)
        if packed != sets:
            sys.exit("the asset pack differs from the decoded ROM")
        print("asset pack matches the ROM decoding")
        sets = packed
    if args.check:
        sys.exit(check(sets, args.check))
    if args.sheet:
        sheet(prg, args.sheet)
        return
    for index in range(SET_COUNT):
        parts = []
        for bank, address in set_streams(prg, index):
            target, data = decode_stream(prg, bank, address)
            parts.append("{}:{:04X}->${:04X}+{:04X}".format(bank, address, target, len(data)))
        print("{:2d}  {}".format(index, "  ".join(parts)))


if __name__ == "__main__":
    main()
