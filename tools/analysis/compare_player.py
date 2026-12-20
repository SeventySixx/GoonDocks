#!/usr/bin/env python3
"""Compares the player as the game draws it with screenshots of the original.

  compare_player.py ROM GD_RENDER_STATE ASSET_PACK TRACE_DIR...     # needs Pillow

Each TRACE_DIR comes from tools/emu/record_traces.py. Its run is repeated with screenshots at
regular intervals; our image of the same state is compared inside the box of the player. As in
compare_rooms.py, each of our colours must correspond to one colour of the screenshot. Enemies
and objects in front of the player account for differences.
"""
import csv
import subprocess
import sys
from pathlib import Path

from PIL import Image

from compare_rooms import similarity

REPO = Path(__file__).resolve().parents[2]
EMU = REPO / "tools" / "emu"
START_GAME = ["300-310:start", "700-710:start", "1100-1110:start"]
FRAMES = list(range(1530, 4500, 37))
LAGS = range(7)  # a screenshot shows the state of some frames earlier


def box(row):
    column, line = int(row["x"]) // 256, int(row["y"]) // 256
    return (max(column - 8, 0), max(line - 15, 48), min(column + 8, 256), min(line + 17, 224))


def main():
    rom, tool, pack = sys.argv[1:4]
    scores = {lag: [] for lag in LAGS}
    for trace_dir in map(Path, sys.argv[4:]):
        out = REPO / "local" / "compare" / trace_dir.name
        out.mkdir(parents=True, exist_ok=True)
        command = [sys.executable, str(EMU / "run_mesen.py"), rom, "--frames", str(FRAMES[-1] + 10),
                   "--out", str(out), "--screenshot", ",".join(map(str, FRAMES))]
        for item in START_GAME:
            command += ["--input", item]
        probes = [trace_dir / "settings.lua"]
        if "FORCE_AREA" in probes[0].read_text():
            probes.append(EMU / "probes" / "force_area.lua")
        for probe in probes + [EMU / "probes" / "player_trace.lua"]:
            command += ["--probe", str(probe.resolve())]
        subprocess.run(command, check=True, stdout=subprocess.DEVNULL)

        rows = {int(r["frame"]): r for r in csv.DictReader(open(out / "player.csv"))}
        requests, pairs = [], []
        for frame in FRAMES:
            for lag in LAGS:
                row = rows[frame - lag]
                left, top, right, bottom = box(row)
                if row["mode"] != "3" or int(row["x"]) < 0x1000 or left >= right or top >= bottom:
                    continue
                ours = out / "ours_{}_{}.ppm".format(frame, lag)
                requests.append(" ".join([row[k] for k in (
                    "layer", "area", "camera", "x", "y", "pose", "facing")] + [ours.name]))
                pairs.append((frame, lag, row, ours))
        subprocess.run([str(Path(tool).resolve()), str(Path(pack).resolve())], cwd=out,
                       input="\n".join(requests), text=True, check=True)
        for frame, lag, row, ours in pairs:
            with Image.open(out / "frame_{:06d}.png".format(frame)) as shot:
                theirs = shot.convert("RGB").crop(box(row))
            with Image.open(ours) as image:
                mine = image.crop(box(row))
            score = similarity(list(mine.getdata()), list(theirs.getdata()))
            scores[lag].append((score, trace_dir.name, frame, row["state"]))

    for lag, results in scores.items():
        exact = sum(r[0] == 1.0 for r in results)
        close = sum(r[0] >= 0.95 for r in results)
        print("lag {}: {} of {} boxes identical, {} at least 95%".format(
            lag, exact, len(results), close))
    best = max(scores.values(), key=lambda results: sum(r[0] == 1.0 for r in results))
    for score, name, frame, state in sorted(best)[:8]:
        print("  worst: {} frame {} state {}: {:.1%}".format(name, frame, state, score))


if __name__ == "__main__":
    main()
