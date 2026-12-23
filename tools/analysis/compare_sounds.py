#!/usr/bin/env python3
"""Compares what our sound driver writes to the sound chip with what the original writes.

    compare_sounds.py ROM ASSET_PACK GD_SOUND [--out DIR] [--frames N] [NAME...]

The original is made to play the sounds of a scenario at the title, where it is patched (in the
emulator's memory only) to stand still, to ask for nothing itself and to take requests from a
byte of RAM. Every
write to $4000-$400F is logged with its frame; gd_sound makes the same requests of our driver,
and the two logs must be equal frame by frame.
"""
import argparse
import subprocess
import sys
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]
FIRST = 400   # The title is at rest, and silent.
SILENCE = 0x60
MAILBOX = 0x07FF
STUB = 0xFEF4  # Unused bytes of the fixed bank.


def every_sound(first, last, length):
    """Each sound alone, after a silence."""
    requests = []
    for n, sound in enumerate(range(first, last)):
        at = n * length
        requests += [(at, "play", SILENCE), (at + 4, "play", sound)]
    return requests, (last - first) * length


def mixed(length):
    """Effects over a track, one over another, the pause and the restriction while dying."""
    requests = [(0, "play", SILENCE), (4, "play", 0x47)]
    effects = [0x01, 0x03, 0x19, 0x1F, 0x32, 0x33, 0x06, 0x06, 0x2C, 0x15, 0x12, 0x0F, 0x67, 0x02]
    at = 60
    for first in effects:
        for gap, second in ((0, 0x03), (7, 0x1A), (21, 0x31)):
            requests += [(at, "play", first), (at + gap + 1, "play", second)]
            at += 90
    requests += [(at, "play", 0x50)]
    for step in (100, 107, 200, 203, 300, 390):
        requests.append((at + step, "pause", 1 if step in (100, 200, 300) else 0))
    requests += [(at + 302, "play", 0x5F), (at + 500, "restrict", 1), (at + 510, "play", 0x20),
                 (at + 520, "play", 0x37), (at + 700, "restrict", 0), (at + 710, "play", 0x59)]
    # Pauses after each of a few effects, so that leaving them finds the second effect's volume
    # set.
    at += 800
    for sound in range(0x01, 0x20):
        requests += [(at, "play", sound), (at + 1, "play", 0x03), (at + 5, "pause", 1),
                     (at + 20, "pause", 0)]
        at += 60
    return requests, at + length


# In two halves: one run would outlast the emulator's time limit.
SCENARIOS = {"low": lambda: every_sound(0x01, 0x30, 600),
             "high": lambda: every_sound(0x30, 0x60, 600),
             "mixed": lambda: mixed(1500)}


def probe(requests, frames):
    rows = ",".join('{%d,"%s",%d}' % (FIRST + at, what, value) for at, what, value in requests)
    stub = [0xAD, MAILBOX & 0xFF, MAILBOX >> 8, 0xF0, 0x0A, 0x48, 0xA9, 0x00,
            0x8D, MAILBOX & 0xFF, MAILBOX >> 8, 0x68, 0x20, 0x7C, 0x81, 0x4C, 0x79, 0x81]
    return f"""
local requests = {{{rows}}}
local stub = {{{",".join(map(str, stub))}}}
local log = {{}}
local next_request = 1
local function prg(address, value)
    emu.write(7 * 0x4000 + address - 0xC000, value, emu.memType.nesPrgRom)
end
local function ram(address, value) emu.write(address, value, emu.memType.nesDebug) end
emu.addMemoryCallback(function(address, value)
    if frame >= {FIRST} then log[#log + 1] = string.format("%d %d %d", frame - {FIRST},
                                                        address - 0x4000, value) end
end, emu.callbackType.write, 0x4000, 0x400F)
emu.addEventCallback(function()
    if frame == {FIRST} - 20 then
        for i, byte in ipairs(stub) do prg({STUB} + i - 1, byte) end
        prg(0xC1CC, 0x60)  -- The game asks for no sound of its own,
        prg(0xCD07, 0x60)  -- and stays where it is: the title would give way to the demo.
        prg(0xC207, {STUB & 0xFF}) prg(0xC208, {STUB >> 8})
        ram({MAILBOX}, 0)
    end
    while requests[next_request] and requests[next_request][1] == frame do
        local what, value = requests[next_request][2], requests[next_request][3]
        if what == "play" then ram({MAILBOX}, value)
        elseif what == "pause" then ram(0x15, value) ram(0xEE, 1)
        else ram(0x532, value) end
        if what == "pause" and value == 0 then
            -- What the game writes as it leaves the pause (7:E3F0), from its own memory.
            log[#log + 1] = string.format("%d 0 48", frame - {FIRST})
            log[#log + 1] = string.format("%d 8 %d", frame - {FIRST},
                                          emu.read(0xD7, emu.memType.nesDebug))
        end
        next_request = next_request + 1
    end
end, emu.eventType.endFrame)
finalizers[#finalizers + 1] = function()
    write_file("writes.txt", table.concat(log, "\\n") .. "\\n")
end
"""


def frames_of(text):
    """The writes of each frame."""
    result = {}
    for line in text.split("\n"):
        if line:
            frame, reg, value = map(int, line.split())
            result.setdefault(frame, []).append((reg, value))
    return result


def compare(name, args):
    requests, frames = SCENARIOS[name]()
    out = args.out / name
    out.mkdir(parents=True, exist_ok=True)
    lua = out / "probe.lua"
    lua.write_text(probe(requests, frames), encoding="utf-8")
    subprocess.run([sys.executable, str(REPO / "tools" / "emu" / "run_mesen.py"), str(args.rom),
                    "--frames", str(FIRST + frames), "--probe", str(lua), "--out", str(out)],
                   check=True, stdout=subprocess.DEVNULL)
    theirs = frames_of((out / "writes.txt").read_text())
    script = "".join("%d %s %d\n" % request for request in requests)
    ours = frames_of(subprocess.run(
        [str(args.checker.resolve()), str(args.pack), str(frames)], input=script, text=True,
        capture_output=True, check=True).stdout)
    (out / "ours.txt").write_text("".join(
        "%d %d %d\n" % (f, reg, value) for f in sorted(ours) for reg, value in ours[f]))

    # The original hears a request at the next frame's interrupt: find that offset once.
    offset = max((0, 1, 2), key=lambda o: sum(theirs.get(f + o) == w for f, w in ours.items()))
    wrong = [f for f in range(frames - 3) if theirs.get(f + offset, []) != ours.get(f, [])]
    print("%s: %d frames, %d writes, %d frames differ" % (
        name, frames, sum(map(len, theirs.values())), len(wrong)))
    for f in wrong[:5]:
        asked = [r for r in requests if r[0] <= f and r[1] == "play" and r[2] != SILENCE]
        print("  frame %d (sound %s): original %s, ours %s" % (
            f, "%02x" % asked[-1][2] if asked else "-", theirs.get(f + offset, []),
            ours.get(f, [])))
    return not wrong


def main():
    parser = argparse.ArgumentParser(
        description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("rom", type=Path)
    parser.add_argument("pack", type=Path)
    parser.add_argument("checker", type=Path, help="the gd_sound executable")
    parser.add_argument("names", nargs="*", help="scenarios: " + ", ".join(SCENARIOS))
    parser.add_argument("--out", type=Path, default=REPO / "local" / "sounds")
    args = parser.parse_args()
    results = [compare(name, args) for name in args.names or SCENARIOS]
    return 0 if all(results) else 1


if __name__ == "__main__":
    sys.exit(main())
