#!/usr/bin/env python3
"""Compares what the commands of first-person rooms show with the emulator.

  compare_commands.py ROM GD_RENDER_INTERIOR ASSET_PACK [--jobs N] [NAME...]

Each scenario gives the player some things (written into the emulator's RAM), presses a sequence
of buttons and takes one screenshot at the end; the game is run through the same presses. For a
room it opens a door and replaces the room number as compare_interiors.py does; the others open
the pause menu at the start of a new game. Output goes to local/commands/.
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
OUT = ROOT / "local" / "commands"
INPUT = ["300-310:start", "700-710:start", "1100-1110:start", "1610-1612:up"]
FIRST = 2400  # Late enough for a greeting to be typed out,
GAP = 400     # and between presses for what they say.

# Tool bits, the first of the menu highest.
CANDLE, HAMMER, LADDER, KEY, GLASSES, TRANSCEIVER, SUIT = 0x80, 0x40, 0x20, 0x10, 0x08, 0x04, 0x02


def menu(command):
    """From GO at the top, chooses a command."""
    return ["down"] * command + ["a"]


HIT, TAKE, TOOLS = menu(1), menu(2), menu(3)


def aim(right, up):
    """Moves HIT's cursor from the middle."""
    tokens = []
    if right:
        tokens.append("hold:{}:{}".format("right" if right > 0 else "left", abs(right)))
    if up:
        tokens.append("hold:{}:{}".format("up" if up > 0 else "down", abs(up)))
    return tokens


# The first hit with the hammer: chosen among the tools, it leaves the cursor on HIT.
HAMMER_HIT = TOOLS + ["a", "a"]

# name: (room, tools, keys, presses)
SCENARIOS = {
    "tools": (0, 0xF0, 3, TOOLS),
    "tools_down": (0, 0xF0, 3, TOOLS + ["down"]),
    "tools_up": (0, 0xB0, 8, TOOLS + ["up", "up"]),
    "tools_second": (0, 0xFE, 1, TOOLS + ["b"]),
    "tools_second_down": (0, 0xFE, 1, TOOLS + ["b", "down", "down"]),
    "tools_back": (0, 0xFE, 1, TOOLS + ["b", "b"]),
    "tools_closed": (0, 0xF0, 0, TOOLS + ["start"]),
    "tools_none": (0, 0, 0, TOOLS),
    "cannot_candle": (0, CANDLE, 0, TOOLS + ["a"]),
    "cannot_glasses": (0, GLASSES, 0, TOOLS + ["a"]),
    "cannot_key": (0, KEY, 1, TOOLS + ["a"]),
    "cannot_ladder": (0, LADDER, 0, TOOLS + ["a"]),
    "cannot_suit": (0, SUIT, 0, TOOLS + ["a"]),
    "transceiver": (0, TRANSCEIVER, 0, TOOLS + ["a"]),
    "candle": (9, CANDLE, 0, TOOLS + ["a"]),
    "fist": (0, 0, 0, HIT + aim(30, -10)),
    "fist_far": (0, 0, 0, HIT + aim(120, 120)),
    "miss": (0, 0, 0, HIT + ["a"]),
    "hammer_chosen": (0, HAMMER, 0, TOOLS + ["a"]),
    "hammer_cursor": (0, HAMMER, 0, HAMMER_HIT + aim(-60, -60)),
    "hidden": (5, 0, 0, HIT + aim(32, 32) + ["a"]),
    "hidden_take": (5, 0, 0, HIT + aim(32, 32) + ["a", "down", "a"]),
    "wall": (17, HAMMER, 0, HAMMER_HIT + aim(32, 32) + ["a"]),
    "wall_fist": (17, 0, 0, HIT + aim(32, 32) + ["a"]),
    "glasses": (16, GLASSES, 0, TOOLS + ["a"]),
    "glasses_dark": (14, GLASSES | CANDLE, 0, TOOLS + ["a"] + ["a", "b", "a"]),
    "ladder_high": (49, HAMMER | LADDER, 0,
                    HAMMER_HIT + aim(32, 80) + ["a", "down", "down", "a", "down", "a"]),
    "ladder_low": (48, HAMMER | LADDER, 0,
                   HAMMER_HIT + aim(32, -16) + ["a", "down", "down", "a", "down", "a"]),
    "ladder_early": (49, LADDER, 0, TOOLS + ["a"]),
    "hint": (12, KEY, 2, TOOLS + ["a"]),
    "no_keys": (12, KEY, 0, TOOLS + ["a"]),
    "chest": (58, HAMMER | KEY, 2, HAMMER_HIT + aim(32, 32) + ["a"]),
    "chest_open": (58, HAMMER | KEY, 2,
                   HAMMER_HIT + aim(32, 32) + ["a", "down", "down", "a", "down", "a"]),
    "cage_way": (5, HAMMER | KEY, 2,
                 ["a", "right"] + HAMMER_HIT + aim(32, 32) + ["a", "up", "a", "up"]),
    "rescue": (5, HAMMER | KEY, 2,
               ["a", "right"] + HAMMER_HIT + aim(32, 32) + ["a", "up", "a", "up"] + TOOLS
               + ["down", "a"]),
}


# The pause menu, on a new game. name: (what the player has, presses after opening it).
ALL = {"tools": 0xFE, "weapons": 0x1F, "equipment": 0x1F, "rescued": 0x15, "located": 0x3F,
       "lives": 9}
PAUSE = {
    "pause_new": ({}, []),
    "pause_full": (ALL, []),
    "pause_weapon": (ALL, ["right"]),
    "pause_weapon_left": (ALL, ["left"]),
    "pause_sub": (ALL, ["down"]),
    "pause_sub_next": (ALL, ["down", "right"]),
    "pause_shoes": (ALL, ["down", "down", "right"]),
    "pause_shoes_up": (ALL, ["up", "right", "right"]),
    "pause_back": (ALL, ["b"]),
    "pause_back_front": (ALL, ["b", "b"]),
    "pause_some": ({"tools": 0x6A, "weapons": 0x15, "equipment": 0x0A, "rescued": 0x2A,
                    "located": 0x2F, "lives": 1}, ["down"]),
    "pause_skips": ({"weapons": 0x05}, ["down", "right"]),
    # The mark of the player in other areas, one of each layer's kind: "area" is layer * 16 + area.
    "pause_layer1": ({"area": 0x12}, []),
    "pause_layer2": ({"area": 0x23}, []),
    "pause_layer3": ({"area": 0x31}, []),
    # Other shoes in use; in the diving suit, where nothing can be chosen.
    "pause_jumping": ({**ALL, "shoes": 2}, []),
    "pause_suit": ({**ALL, "weapon": 3, "shoes": 1}, []),
    "pause_suit_keys": ({**ALL, "weapon": 3}, ["right", "down", "left"]),
    "pause_suit_back": ({**ALL, "weapon": 3}, ["b"]),
}
RAM = {"tools": [0x50A], "weapons": [0x50B], "equipment": [0x509], "rescued": [0x50D],
       "located": [0x508], "lives": [0x22], "weapon": [0x517], "shoes": [0x50C]}  # "area" is forced instead.
PAUSE_FIRST = 1900

PAUSE_PROBE = """local n = 0
emu.addEventCallback(function()
    n = n + 1
    if n == 1500 then
        local w = function(a, v) emu.write(a, v, emu.memType.nesDebug) end
        {writes}
    end
end, emu.eventType.endFrame)
"""


def pause_frames(tokens):
    inputs = ["1600-1602:start"]
    for i, button in enumerate(tokens):
        start = PAUSE_FIRST + 60 * i
        inputs.append("{}-{}:{}".format(start, start + 2, button))
    return inputs, PAUSE_FIRST + 60 * len(tokens) + 120


def shot_of(name):
    return pause_frames(PAUSE[name][1])[1] if name in PAUSE else frames(SCENARIOS[name][3])[1]


def line_of(name):
    if name in PAUSE:
        owned, tokens = PAUSE[name]
        sets = ["set:{}:{}".format(k, v) for k, v in owned.items() if k != "tools"]
        return "{} -1 {} 0 {}".format(name, owned.get("tools", 0), " ".join(sets + ["open"] + tokens))
    return "{} {} {} {} {}".format(name, *SCENARIOS[name][:3], " ".join(SCENARIOS[name][3]))


def frames(tokens):
    """The emulator's inputs for the presses, and the frame of the screenshot."""
    inputs, start = [], FIRST
    for token in tokens:
        button, length = token, 3
        if token.startswith("hold:"):
            _, button, held = token.split(":")
            length = int(held)
        inputs.append("{}-{}:{}".format(start, start + length - 1, button))
        start += length + GAP
    return inputs, start


PROBE = """FORCE_LAYER = 0
FORCE_AREA = 3
local n = 0
emu.addEventCallback(function()
    n = n + 1
    if n == 1600 then
        local w = function(a, v) emu.write(a, v, emu.memType.nesDebug) end
        w(0x2E, 0) w(0x2F, 0) w(0x30, 0) w(0x35A, 48) w(0x36C, 0)
        w(0x336, 144) w(0x348, 0) w(0x3EA, 0)
        w(0x50A, {tools}) w(0x500, {keys}) w(0x504, {keys})
    end
end, emu.eventType.endFrame)
emu.addMemoryCallback(function() if n > 1600 then return {room} end end,
    emu.callbackType.write, 0x51E)
"""


def capture(rom, name):
    out = OUT / name
    out.mkdir(parents=True, exist_ok=True)
    if name in PAUSE:
        owned, tokens = PAUSE[name]
        writes = " ".join("w({}, {})".format(a, v)
                          for k, v in owned.items() for a in RAM.get(k, []))
        area = ""
        if "area" in owned:
            area = "FORCE_LAYER = {}\nFORCE_AREA = {}\n".format(*divmod(owned["area"], 16))
        (out / "probe.lua").write_text(area + PAUSE_PROBE.replace("{writes}", writes))
        inputs, shot = pause_frames(tokens)
        start, probes = INPUT[:3], [out / "probe.lua"]
        if "area" in owned:
            probes.append(EMU / "probes" / "force_area.lua")
    else:
        room, tools, keys, tokens = SCENARIOS[name]
        (out / "probe.lua").write_text(PROBE.replace("{tools}", str(tools))
                                       .replace("{keys}", str(keys)).replace("{room}", str(room)))
        inputs, shot = frames(tokens)
        start, probes = INPUT, [out / "probe.lua", EMU / "probes" / "force_area.lua"]
    command = [sys.executable, str(EMU / "run_mesen.py"), rom, "--frames", str(shot + 10),
               "--out", str(out), "--screenshot", str(shot)]
    for item in start + inputs:
        command += ["--input", item]
    for probe in probes:
        command += ["--probe", str(probe)]
    subprocess.run(command, stdout=subprocess.DEVNULL, check=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("rom")
    parser.add_argument("render")
    parser.add_argument("pack")
    parser.add_argument("names", nargs="*")
    parser.add_argument("--jobs", type=int, default=8, help="emulators run at once")
    args = parser.parse_args()
    names = args.names or list(SCENARIOS) + list(PAUSE)
    ours = OUT / "ours"
    ours.mkdir(parents=True, exist_ok=True)
    listing = OUT / "scenarios.txt"
    listing.write_text("".join(line_of(name) + "\n" for name in names))
    subprocess.run([str(pathlib.Path(args.render).resolve()), args.pack, str(ours), str(listing)],
                   check=True)
    with concurrent.futures.ThreadPoolExecutor(args.jobs) as pool:
        list(pool.map(lambda name: capture(args.rom, name), names))

    different = 0
    for name in names:
        theirs = Image.open(OUT / name / "frame_{:06d}.png".format(shot_of(name)))
        pixels = list(theirs.convert("RGB").getdata())
        # The player walks on the spot: either pose will do.
        data = [(ours / (name + suffix + ".bin")).read_bytes() for suffix in ("", "_b")]
        score, best = max((similarity(list(d), pixels), i) for i, d in enumerate(data))
        if score < 1.0:
            different += 1
            print("  {}: {} pixels".format(name, round((1 - score) * len(data[best]))))
    print("{} scenarios compared, {} differ".format(len(names), different))


if __name__ == "__main__":
    main()
