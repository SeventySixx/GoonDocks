#!/usr/bin/env python3
"""Makes the original write passwords for random inventories and compares ours with them.

    compare_passwords.py ROM ASSET_PACK GD_PASSWORD [--cases N] [--out DIR]

One emulator run: it loses the last life, then, for each case, puts the machine back at the
question "try it again?", writes the inventory into RAM and presses Select.
"""
import argparse
import random
import subprocess
import sys
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]
FIRST = 2600  # The question has been typed by then.
PERIOD = 20
DEATH = 1700


def make_case(rng):
    """The fields of one inventory, as gd_password reads them, without the seed."""
    boxes1, boxes2, holders = rng.randrange(5), rng.randrange(5), rng.randrange(5)
    items = 1 | rng.randrange(4) << 1 | (8 if boxes1 else 0) | (16 if boxes2 else 0)
    return [rng.randrange(32), rng.randrange(256), items, rng.randrange(64), rng.randrange(64),
            2 * holders, 5 * boxes1, 5 * boxes2, rng.randrange(16), rng.randrange(16),
            rng.randrange(16)]


def probe(cases):
    rows = ",".join("{%s}" % ",".join(map(str, case)) for case in cases)
    return f"""
local cases = {{{rows}}}
local results = {{}}
local function put(a, v) emu.write(a, v, emu.memType.nesDebug) end
emu.addEventCallback(function()
    if frame == {DEATH} then put(0x22, 1) put(0x3EA, 0x80) put(0x503, 0) put(0x532, 0xFF) end
    local at = frame - {FIRST}
    if at < 0 then return end
    local n = math.floor(at / {PERIOD}) + 1
    local c = cases[n]
    if not c then return end
    local step = at % {PERIOD}
    if step == 0 then
        put(0x509, c[1]) put(0x50A, c[2]) put(0x50B, c[3]) put(0x50D, c[4]) put(0x508, c[5])
        put(0x504, c[6]) put(0x505, c[7]) put(0x506, c[8]) put(0x67, c[9])
        put(0x66, c[10] * 16 + c[11])
        put(0x00, 7) put(0x01, 2) put(0x18, 0) put(0x19, 0) put(0x1A, 0)
    elseif step == 10 then
        local row = {{table.unpack(c)}}
        row[#row + 1] = read(0x548) - 0x10
        for a = 0x541, 0x551 do row[#row + 1] = read(a) end
        results[#results + 1] = table.concat(row, " ")
    end
end, emu.eventType.endFrame)
finalizers[#finalizers + 1] = function()
    write_file("passwords.txt", table.concat(results, "\\n") .. "\\n")
end
"""


def main():
    parser = argparse.ArgumentParser(
        description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("rom", type=Path)
    parser.add_argument("pack", type=Path)
    parser.add_argument("checker", type=Path, help="the gd_password executable")
    parser.add_argument("--cases", type=int, default=200)
    parser.add_argument("--seed", type=int, default=1, help="of the random inventories")
    parser.add_argument("--out", type=Path, default=REPO / "local" / "passwords")
    args = parser.parse_args()

    rng = random.Random(args.seed)
    cases = [make_case(rng) for _ in range(args.cases)]
    args.out.mkdir(parents=True, exist_ok=True)
    lua = args.out / "cases.lua"
    lua.write_text(probe(cases), encoding="utf-8")

    frames = FIRST + PERIOD * args.cases + 1
    command = [sys.executable, str(REPO / "tools" / "emu" / "run_mesen.py"), str(args.rom),
               "--frames", str(frames), "--probe", str(lua), "--out", str(args.out)]
    for span in ("300-310:start", "700-710:start", "1100-1110:start"):
        command += ["--input", span]
    for n in range(args.cases):
        at = FIRST + PERIOD * n + 4
        command += ["--input", "%d-%d:select" % (at, at + 2)]
    subprocess.run(command, check=True, stdout=subprocess.DEVNULL)

    recorded = (args.out / "passwords.txt").read_bytes()
    return subprocess.run([str(args.checker.resolve()), str(args.pack)], input=recorded).returncode


if __name__ == "__main__":
    sys.exit(main())
