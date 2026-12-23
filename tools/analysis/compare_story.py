#!/usr/bin/env python3
"""Compares the game over and password screens with the emulator's.

  compare_story.py ROM GOONDOCKS PACK_DIRECTORY GD_RENDER_STORY

The question after the last life is compared while it is typed, the original being made to lose
that life; the password screen as it is filled in. Colours are compared as compare_pictures.py
does.
"""
import os
import pathlib
import subprocess
import sys
import tempfile

from compare_pictures import EMU, EMU_INPUT, mismatches

DEATH = 1700
TYPING = 1807  # The emulator's frame at which the typing has not begun yet.
QUESTION_FRAMES = [1850, 1960, 2110, 2340, 2600]


def emulate(rom, out, frames, inputs, probe=None):
    command = [sys.executable, str(EMU), rom, "--frames", str(max(frames) + 1), "--screenshot",
               ",".join(map(str, frames)), "--out", str(out)]
    for item in inputs:
        command += ["--input", item]
    if probe:
        command += ["--probe", str(probe)]
    subprocess.run(command, check=True, stdout=subprocess.DEVNULL)


def report(name, ours, theirs):
    wrong = mismatches(ours, theirs)
    print(name, "differs in", wrong, "pixels" if wrong else "pixels: ok")
    return wrong != 0


def main():
    rom, exe, pack, renderer = (os.path.abspath(a) for a in sys.argv[1:5])
    env = dict(os.environ, SDL_VIDEODRIVER="dummy", SDL_RENDER_DRIVER="software")
    failed = False
    with tempfile.TemporaryDirectory() as tmp:
        tmp = pathlib.Path(tmp)
        probe = tmp / "die.lua"
        probe.write_text(
            "emu.addEventCallback(function()\n"
            "    local function put(a, v) emu.write(a, v, emu.memType.nesDebug) end\n"
            f"    if frame == {DEATH} then\n"
            "        put(0x22, 1) put(0x3EA, 0x80) put(0x503, 0) put(0x532, 0xFF)\n"
            "    end\n"
            "end, emu.eventType.endFrame)\n", encoding="utf-8")
        emulate(rom, tmp / "over", QUESTION_FRAMES, EMU_INPUT, probe)
        for frame in QUESTION_FRAMES:
            ours = tmp / "ours.ppm"
            subprocess.run([renderer, os.path.join(pack, "goondocks.assets"), "question",
                            str(frame - TYPING), str(ours)], check=True)
            failed |= report("question at %d" % frame, ours,
                             tmp / "over" / ("frame_%06d.png" % frame))

        # CONTINUE, then: the first symbol set to 1, the pointer moved on three places.
        inputs = EMU_INPUT[:2] + ["800-802:select", "850-852:start", "1000-1007:right"]
        inputs += ["%d-%d:a" % (at, at + 2) for at in (1100, 1120, 1140)]
        emulate(rom, tmp / "entry", [990, 1060, 1200], inputs)
        presses = ["start@1", "start@180", "select@200", "start@210"]
        shots = [(990, 250, []), (1060, 280, ["right@%d" % s for s in range(260, 268)])]
        shots.append((1200, 320, shots[1][2] + ["a@280", "a@290", "a@300"]))
        for frame, steps, more in shots:
            ours = tmp / "ours.bmp"
            command = [exe, "--assets", pack, "--frames", str(steps), "--screenshot", str(ours)]
            for press in presses + more:
                command += ["--press", press]
            subprocess.run(command, check=True, env=env)
            failed |= report("password at %d" % frame, ours,
                             tmp / "entry" / ("frame_%06d.png" % frame))
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    main()
