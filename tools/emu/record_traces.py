#!/usr/bin/env python3
"""Records the player traces used by the replay test into local/traces/.

  record_traces.py ROM [--jobs N]

Random play, reproducible from the seed: seeds 1-8 in the first area, then one seed in each of
ten areas that together cover every theme. CMake picks the traces up on the next configure.
"""
import argparse
import concurrent.futures
import pathlib
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
EMU = ROOT / "tools" / "emu"
TRACES = ROOT / "local" / "traces"
FRAMES = 4500
START_GAME = ["300-310:start", "700-710:start", "1100-1110:start"]
AREAS = [(0, 0), (0, 2), (0, 3), (0, 5), (0, 6), (0, 7), (2, 0), (2, 2), (2, 4), (2, 7)]


def record(rom, name, seed, area=None):
    out = TRACES / name
    out.mkdir(parents=True, exist_ok=True)
    settings = "TRACE_SEED = {}\n".format(seed)
    probes = [out / "settings.lua"]
    if area:
        settings += "FORCE_LAYER = {}\nFORCE_AREA = {}\n".format(*area)
        probes.append(EMU / "probes" / "force_area.lua")
    probes.append(EMU / "probes" / "player_trace.lua")
    (out / "settings.lua").write_text(settings)
    command = [sys.executable, str(EMU / "run_mesen.py"), rom, "--frames", str(FRAMES),
               "--out", str(out)]
    for item in START_GAME:
        command += ["--input", item]
    for probe in probes:
        command += ["--probe", str(probe)]
    ok = subprocess.run(command, stdout=subprocess.DEVNULL).returncode == 0
    print(name, "done" if ok else "FAILED")
    return ok


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("rom")
    parser.add_argument("--jobs", type=int, default=8, help="emulators run at once")
    args = parser.parse_args()
    runs = [("r{}".format(seed), seed, None) for seed in range(1, 9)]
    runs += [("a{}-{}".format(*area), 21 + i, area) for i, area in enumerate(AREAS)]
    with concurrent.futures.ThreadPoolExecutor(args.jobs) as pool:
        results = list(pool.map(lambda run: record(args.rom, *run), runs))
    sys.exit(0 if all(results) else 1)


if __name__ == "__main__":
    main()
