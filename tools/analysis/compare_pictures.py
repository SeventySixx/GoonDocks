#!/usr/bin/env python3
"""Compares the title, copyright page and menu drawn by goondocks with the emulator's.

  compare_pictures.py ROM GOONDOCKS PACK_DIRECTORY

The original is run with Start pressed to reach each screen; ours with --press. Colours are
compared by position: every colour of ours must always stand for the same colour of the original
(the RGB table is an approximation), so a wrong tile, colour index or pointer position is found.
"""
import collections
import os
import pathlib
import subprocess
import sys
import tempfile

from PIL import Image

ROOT = pathlib.Path(__file__).resolve().parents[2]
EMU = ROOT / "tools" / "emu" / "run_mesen.py"
# name, emulator frame, ours: steps and presses
SHOTS = [
    ("title", 400, 3, []),
    ("copyright", 650, 200, ["start@1"]),
    ("menu", 1050, 220, ["start@1", "start@180"]),
]
EMU_INPUT = ["300-310:start", "700-710:start", "1100-1110:start"]


def mismatches(ours, theirs):
    a = list(Image.open(ours).convert("RGB").getdata())
    b = list(Image.open(theirs).convert("RGB").getdata())
    count = collections.defaultdict(lambda: collections.defaultdict(int))
    for p, q in zip(a, b):
        count[p][q] += 1
    majority = {p: max(c, key=c.get) for p, c in count.items()}
    return sum(1 for p, q in zip(a, b) if majority[p] != q)


def main():
    rom, exe, pack = (os.path.abspath(a) for a in sys.argv[1:4])
    env = dict(os.environ, SDL_VIDEODRIVER="dummy", SDL_RENDER_DRIVER="software")
    failed = False
    with tempfile.TemporaryDirectory() as tmp:
        for name, frame, steps, presses in SHOTS:
            emu = pathlib.Path(tmp) / name
            command = [sys.executable, str(EMU), rom, "--frames", str(frame + 1), "--screenshot",
                       str(frame), "--out", str(emu)]
            for item in EMU_INPUT:
                command += ["--input", item]
            subprocess.run(command, check=True, stdout=subprocess.DEVNULL)
            ours = pathlib.Path(tmp) / (name + ".bmp")
            command = [exe, "--assets", pack, "--frames", str(steps), "--screenshot", str(ours)]
            for press in presses:
                command += ["--press", press]
            subprocess.run(command, check=True, env=env)
            wrong = mismatches(ours, emu / "frame_{:06d}.png".format(frame))
            print(name, "differs in", wrong, "pixels" if wrong else "pixels: ok")
            failed = failed or wrong != 0
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    main()
