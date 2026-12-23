#!/usr/bin/env python3
"""Run the original ROM headless in Mesen 2: scripted input, screenshots, RAM dumps and traces.

Example:
  run_mesen.py ROM --frames 600 --input 300-305:start --screenshot 600 --watch 0x22,0x503
"""
import argparse
import glob
import os
import shutil
import subprocess
import sys
from pathlib import Path

BUTTONS = {"up", "down", "left", "right", "a", "b", "select", "start"}
SUCCESS = 7  # Distinguishes a finished script from Mesen exiting on its own (code 0).
REPO = Path(__file__).resolve().parents[2]


def find_mesen():
    candidates = [os.environ.get("MESEN_EXE"), shutil.which("Mesen")]
    local = os.environ.get("LOCALAPPDATA", "")
    pattern = "Microsoft/WinGet/Packages/SourMesen.Mesen2_*/Mesen.exe"
    candidates += glob.glob(os.path.join(local, pattern))
    for candidate in candidates:
        if candidate and os.path.isfile(candidate):
            return candidate
    sys.exit("Mesen 2 not found: set MESEN_EXE")


def parse_input(text):
    """'10-20:right,a' -> (10, 20, ['right', 'a']). A single frame number is also accepted."""
    span, _, names = text.partition(":")
    first, _, last = span.partition("-")
    buttons = names.lower().split(",")
    unknown = set(buttons) - BUTTONS
    if unknown:
        raise argparse.ArgumentTypeError("unknown buttons: " + ", ".join(sorted(unknown)))
    return int(first), int(last or first), buttons


def int_list(text):
    return [int(item, 0) for item in text.split(",")]


def lua_config(args, out):
    inputs = ",".join(
        "{first=%d,last=%d,buttons={%s}}" % (first, last, ",".join('"%s"' % b for b in buttons))
        for first, last, buttons in args.input
    )

    def frame_set(frames):
        return ",".join("[%d]=true" % frame for frame in frames)

    watch = ",".join(str(address) for address in args.watch)
    return (
        'CONFIG={out="%s",frames=%d,success=%d,inputs={%s},screenshots={%s},dumps={%s},watch={%s}}\n'
        % (out.as_posix(), args.frames, SUCCESS, inputs, frame_set(args.screenshot),
           frame_set(args.dump), watch)
    )


def main():
    parser = argparse.ArgumentParser(
        description=__doc__, formatter_class=argparse.RawTextHelpFormatter)
    parser.add_argument("rom", type=Path)
    parser.add_argument("--frames", type=int, required=True, help="frames to run from power-on")
    parser.add_argument("--input", type=parse_input, action="append", default=[],
                        help="FIRST-LAST:buttons, repeatable")
    parser.add_argument("--screenshot", type=int_list, default=[], help="frames to capture as PNG")
    parser.add_argument("--dump", type=int_list, default=[], help="frames to dump the 2 KiB RAM")
    parser.add_argument("--watch", type=int_list, default=[], help="addresses traced every frame")
    parser.add_argument("--probe", type=Path, action="append", default=[],
                        help="Lua file appended to the driver, repeatable")
    parser.add_argument("--out", type=Path, default=REPO / "local" / "emu")
    parser.add_argument("--timeout", type=int, default=100, help="seconds the run may take")
    args = parser.parse_args()

    late = [f for f in args.screenshot + args.dump if not 1 <= f <= args.frames]
    if late:
        parser.error("frames outside the run: %s" % late)

    out = args.out.resolve()
    out.mkdir(parents=True, exist_ok=True)
    script = out / "run.lua"
    driver = (Path(__file__).parent / "driver.lua").read_text(encoding="utf-8")
    probes = "".join(p.read_text(encoding="utf-8") for p in args.probe)
    script.write_text(lua_config(args, out) + driver + probes, encoding="utf-8")

    result = subprocess.run(
        [find_mesen(), "--testrunner", str(args.rom.resolve()), str(script), "--timeout=%d" % args.timeout,
         "--debug.scriptWindow.allowIoOsAccess=true"],
        stdout=subprocess.DEVNULL, timeout=args.timeout + 20)
    if result.returncode != SUCCESS:
        sys.exit("Mesen run failed with exit code %d" % result.returncode)
    print(out)


if __name__ == "__main__":
    main()
