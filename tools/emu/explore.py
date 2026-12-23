#!/usr/bin/env python3
"""Plays the original from every screen and door on its own, and compares the port with it.

    explore.py ROM [--frames N] [--seed N] [--only TEXT] [--parallel N]

Each game starts a new one at a place from `gd_lockstep --jobs` (the start position is rewritten
in memory), with every tool and weapon. In an area the buttons are a random walk, at a door Up and
then random taps in the room. gd_lockstep and gd_replay then compare the port with the trace.
Everything goes to local/explore/; report.txt there lists the places where the two part.
"""
import argparse
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

from run_mesen import REPO

HERE = Path(__file__).resolve().parent
TESTS = REPO / "build" / "local" / "tests"
PACK = REPO / "build" / "local" / "bin" / "goondocks.assets"


def run(job, args, root):
    kind, layer, area, column, row, room = job
    name = "%s-%d-%d-%d-%d-s%d" % (kind, layer, area, column, row, args.seed)
    out = root / name
    out.mkdir(parents=True, exist_ok=True)
    config = out / "job.lua"
    config.write_text('JOB = {kind="%s", layer=%d, area=%d, column=%d, row=%d, seed=%d}\n'
                      % (kind, layer, area, column, row, args.seed * 1000 + column + row + 1))
    probes = [config, HERE / "probes" / "explore.lua", HERE / "probes" / "player_trace.lua",
              HERE / "probes" / "explore_room.lua"]
    command = [sys.executable, str(HERE / "run_mesen.py"), str(args.rom), "--frames",
               str(1330 + args.frames), "--out", str(out), "--timeout", "300",
               "--input", "300-310:start", "--input", "700-710:start",
               "--input", "1100-1110:start"]
    for probe in probes:
        command += ["--probe", str(probe)]
    if not args.compare_only:
        made = subprocess.run(command, capture_output=True, text=True)
        if made.returncode:
            return name, "Mesen failed: " + made.stderr.strip()[-200:]
    lines = []
    for tool in (["gd_lockstep", str(PACK), str(out)],
                 ["gd_replay", str(PACK), "--all", str(out / "player.csv")]):
        result = subprocess.run([str(TESTS / tool[0])] + tool[1:], capture_output=True, text=True)
        lines.append("== " + tool[0])
        lines += (result.stdout + result.stderr).splitlines()
    return name, "\n".join(lines)


def main():
    parser = argparse.ArgumentParser(
        description=__doc__, formatter_class=argparse.RawTextHelpFormatter)
    parser.add_argument("rom", type=Path)
    parser.add_argument("--frames", type=int, default=3000, help="frames of each game")
    parser.add_argument("--seed", type=int, default=1)
    parser.add_argument("--only", default="", help="jobs whose line contains this")
    parser.add_argument("--parallel", type=int, default=6)
    parser.add_argument("--compare-only", action="store_true", help="reuse the traces")
    args = parser.parse_args()
    args.rom = args.rom.resolve()

    listed = subprocess.run([str(TESTS / "gd_lockstep"), str(PACK), "--jobs"], check=True,
                            capture_output=True, text=True).stdout.splitlines()
    jobs = []
    for line in listed:
        if args.only in line:
            kind, *numbers = line.split()
            jobs.append((kind, *map(int, numbers)))
    root = REPO / "local" / "explore"
    root.mkdir(parents=True, exist_ok=True)
    with ThreadPoolExecutor(args.parallel) as pool:
        results = list(pool.map(lambda job: run(job, args, root), jobs))
    with open(root / "report.txt", "w") as report:
        for name, text in results:
            report.write("#### %s\n%s\n" % (name, text))
    print("%d games, report in %s" % (len(results), root / "report.txt"))


if __name__ == "__main__":
    main()
