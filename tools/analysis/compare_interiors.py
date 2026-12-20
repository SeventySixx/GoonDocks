#!/usr/bin/env python3
"""Compares every first-person room drawn by the game with the emulator.

  compare_interiors.py ROM GD_RENDER_INTERIOR ASSET_PACK [--jobs N] [ROOM...]

Each run opens the same door and replaces the room number as the original stores it, then takes a
screenshot, chooses GO and takes another. As in compare_rooms.py, each of our colours must
correspond to one colour of the screenshot. Output goes to local/interiors/.
"""
import argparse
import concurrent.futures
import pathlib
import subprocess
import sys

from PIL import Image

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
from compare_rooms import similarity  # noqa: E402

ROOT = pathlib.Path(__file__).resolve().parents[2]
EMU = ROOT / "tools" / "emu"
OUT = ROOT / "local" / "interiors"
INPUT = ["300-310:start", "700-710:start", "1100-1110:start", "1610-1612:up", "1900-1902:a"]
SHOTS = {"": 1890, "_go": 1990}

# Stands the player at a door of area 0:3 and, when it opens, makes it lead to another room.
PROBE = """FORCE_LAYER = 0
FORCE_AREA = 3
local n = 0
emu.addEventCallback(function()
    n = n + 1
    if n == 1600 then
        local w = function(a, v) emu.write(a, v, emu.memType.nesDebug) end
        w(0x2E, 0) w(0x2F, 0) w(0x30, 0) w(0x35A, 48) w(0x36C, 0)
        w(0x336, 144) w(0x348, 0) w(0x3EA, 0)
    end
end, emu.eventType.endFrame)
emu.addMemoryCallback(function() if n > 1600 then return {} end end,
    emu.callbackType.write, 0x51E)
"""


def capture(rom, room):
    out = OUT / "emu{}".format(room)
    out.mkdir(parents=True, exist_ok=True)
    (out / "probe.lua").write_text(PROBE.format(room))
    command = [sys.executable, str(EMU / "run_mesen.py"), rom, "--frames", "2000",
               "--out", str(out), "--screenshot", ",".join(map(str, SHOTS.values()))]
    for item in INPUT:
        command += ["--input", item]
    for probe in (out / "probe.lua", EMU / "probes" / "force_area.lua"):
        command += ["--probe", str(probe)]
    subprocess.run(command, stdout=subprocess.DEVNULL, check=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("rom")
    parser.add_argument("render")
    parser.add_argument("pack")
    parser.add_argument("rooms", nargs="*", type=int)
    parser.add_argument("--jobs", type=int, default=8, help="emulators run at once")
    args = parser.parse_args()
    rooms = args.rooms or list(range(76))
    ours = OUT / "ours"
    ours.mkdir(parents=True, exist_ok=True)
    subprocess.run([str(pathlib.Path(args.render).resolve()), args.pack, str(ours)], check=True)
    with concurrent.futures.ThreadPoolExecutor(args.jobs) as pool:
        list(pool.map(lambda room: capture(args.rom, room), rooms))

    different = []
    for room in rooms:
        for suffix, frame in SHOTS.items():
            data = (ours / "room{}{}.bin".format(room, suffix)).read_bytes()
            theirs = Image.open(OUT / "emu{}".format(room) / "frame_{:06d}.png".format(frame))
            score = similarity(list(data), list(theirs.convert("RGB").getdata()))
            if score < 1.0:
                different.append((room, suffix, round((1 - score) * len(data))))
    print("{} rooms compared, {} images differ".format(len(rooms), len(different)))
    for item in different:
        print("  room {}{}: {} pixels".format(*item))
    sys.exit(1 if different else 0)


if __name__ == "__main__":
    main()
