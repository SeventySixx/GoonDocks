#!/usr/bin/env python3
"""Records the player traces used by the replay test into local/traces/.

  record_traces.py ROM [--jobs N]

Random play, reproducible from the seed: seeds 1-8 in the first area, then one seed in each of
fourteen areas that together cover every theme. Four short runs force the player through a
ladder into another area and back. Three more sink the player into a flooded area and swim
back. CMake picks the traces up on the next configure.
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
AREAS = [(0, 0), (0, 2), (0, 3), (0, 5), (0, 6), (0, 7), (2, 0), (2, 2), (2, 4), (2, 7),
         (0, 8), (0, 9), (1, 7), (1, 8)]  # the last four are flooded


# Puts a climbing player near an edge on frame 1600, with a given camera and row.
LADDER_EXIT = """emu.addEventCallback(function()
    PLACED = (PLACED or 0) + 1
    if PLACED == 1600 then
        local camera, row, w = {}, {}, function(a, v) emu.write(a, v, emu.memType.nesDebug) end
        w(0x2E, 0) w(0x2F, camera & 0xFF) w(0x30, camera >> 8) w(0x35A, 0x80) w(0x36C, 0)
        w(0x336, row) w(0x348, 0) w(0x3EA, 7)
        TRACE_PLACED = 1
    end
end, emu.eventType.endFrame)
"""
# Out of the area one way, wait for the next one to load, and back.
DOWN_AND_UP = (0xD0, ["1601-1640:down", "1660-1760:up"])
LADDERS = [  # start area (None: the first one), camera, direction
    (None, 0x0000, DOWN_AND_UP),
    (None, 0x0110, DOWN_AND_UP),
    (None, 0x0235, DOWN_AND_UP),
    ((2, 4), 0x0040, DOWN_AND_UP),  # out of layer 2 and back
]


def record_ladder(rom, number, area, camera, direction):
    out = TRACES / "ladder{}".format(number)
    out.mkdir(parents=True, exist_ok=True)
    row, inputs = direction
    settings = LADDER_EXIT.format(camera, row)
    probes = [out / "settings.lua"]
    if area:
        settings = "FORCE_LAYER = {}\nFORCE_AREA = {}\n".format(*area) + settings
        probes.append(EMU / "probes" / "force_area.lua")
    probes.append(EMU / "probes" / "player_trace.lua")
    (out / "settings.lua").write_text(settings)
    command = [sys.executable, str(EMU / "run_mesen.py"), rom, "--frames", "1800",
               "--out", str(out)]
    for item in START_GAME + inputs:
        command += ["--input", item]
    for probe in probes:
        command += ["--probe", str(probe)]
    ok = subprocess.run(command, stdout=subprocess.DEVNULL).returncode == 0
    print(out.name, "done" if ok else "FAILED")
    return ok


# On frame 1600 sends the player to a place, the way the exit of a room does.
WARP = """local frame, waiting = 0, false
emu.addEventCallback(function()
    frame = frame + 1
    local w = function(a, v) emu.write(a, v, emu.memType.nesDebug) end
    if frame == 1600 then
        w(0x20, {}) w(0x3D, {}) w(0x58, {}) w(0x59, {}) w(0x51F, 1) w(0x42, 0) w(0x1C, 0)
        waiting = true
    elseif waiting and frame > 1605 and emu.read(0x1C, emu.memType.nesDebug) == 3 then
        waiting, TRACE_PLACED = false, 1
    end
end, emu.eventType.endFrame)
"""
# Sink through a gap in the floor, then swim back up through it.
STROKES = ["{}-{}:a".format(f, f + 1) for f in range(1800, 2300, 16)]
DIVES = [  # layer, area, world column / 16, row
    (0, 8, 103, 0x90),  # down into 0:9
    (1, 7, 23, 0x90),  # down into 1:8
    (0, 7, 99, 0x90),  # down into 0:8
]


def record_dive(rom, number, place):
    out = TRACES / "dive{}".format(number)
    out.mkdir(parents=True, exist_ok=True)
    (out / "settings.lua").write_text(WARP.format(*place))
    command = [sys.executable, str(EMU / "run_mesen.py"), rom, "--frames", "2400",
               "--out", str(out)]
    for item in START_GAME + STROKES:
        command += ["--input", item]
    for probe in (out / "settings.lua", EMU / "probes" / "player_trace.lua"):
        command += ["--probe", str(probe)]
    ok = subprocess.run(command, stdout=subprocess.DEVNULL).returncode == 0
    mend(out / "player.csv")
    print(out.name, "done" if ok else "FAILED")
    return ok


# Above a moving platform of each kind and place: layer, area, world column / 16, row. The player
# drops onto it and then walks and jumps about at random.
RIDES = [
    (0, 3, 12, 0x38), (0, 4, 41, 0x38), (0, 5, 23, 0x60), (0, 6, 89, 0x38),  # bobbing, shuttle
    (1, 4, 52, 0x80), (1, 5, 65, 0x60), (1, 6, 33, 0x70), (1, 6, 67, 0x90),
    (2, 3, 82, 0x80), (2, 4, 23, 0x80), (2, 9, 83, 0x31), (2, 10, 116, 0x40),
    (3, 3, 50, 0x60), (3, 3, 115, 0x80),
]
# Near the walkers that shoot (type 39), where they come in while the player moves.
GUNMEN = [(0, 2, 18, 0x70), (0, 2, 50, 0x60), (0, 2, 62, 0x60), (0, 2, 96, 0x50),
          (0, 2, 108, 0x70), (0, 2, 118, 0xB0)]
# Near the hoppers (type 12).
HOPPERS = [(0, 7, 62, 0x70), (0, 7, 76, 0xA0), (0, 8, 40, 0x90), (0, 8, 100, 0x90),
           (0, 8, 116, 0xA0), (1, 7, 22, 0x80), (1, 7, 84, 0x70), (1, 8, 30, 0xB0),
           (1, 8, 88, 0xC0)]
# And near the two others of their family (types 37 and 38).
RUFFIANS = [(0, 0, 30, 0x80), (2, 0, 98, 0x50), (2, 4, 16, 0x90), (2, 4, 78, 0x90),
            (2, 4, 92, 0x90), (3, 2, 66, 0xC0)]
# Near the enemies of types 2, 36, 18 and 25, which live on dry land,
MOBS = [(0, 0, 8, 128), (0, 0, 40, 80), (0, 1, 54, 64), (2, 4, 102, 176), (2, 5, 122, 176),
        (2, 6, 125, 112), (0, 0, 23, 64), (0, 1, 24, 128), (0, 1, 40, 176), (0, 0, 45, 176),
        (0, 1, 39, 64), (2, 0, 124, 192), (3, 1, 44, 176), (3, 1, 62, 144), (3, 2, 82, 176),
        (2, 2, 76, 80), (2, 2, 96, 80), (1, 3, 40, 80)]
# and of types 3, 14 and 27, which live in water, where only runs without attacks are recorded.
WET_MOBS = [(1, 8, 84, 152), (0, 8, 108, 112), (1, 7, 38, 128), (0, 7, 60, 144), (0, 7, 72, 80),
            (0, 7, 106, 128), (1, 7, 36, 88), (0, 8, 52, 96), (0, 7, 92, 120)]


FIGHTS = 4  # Runs from each place with attacks.

# Fights with room for ammunition and keys, and something for a thief to take, where the enemies of
# types 26 and 32 are.
ITEMS = [(2, 4, 20, 0x80), (2, 4, 60, 0x80), (2, 4, 130, 0x80), (2, 7, 116, 0x50),
         (2, 9, 68, 0x70), (2, 9, 83, 0x31), (2, 10, 62, 0x70), (2, 10, 116, 0x40)]


def record_arms(rom, number, place, weapons, gear=(0, 0)):
    """A fight with a weapon and a sub-weapon given: weapons = (weapon, sub, ammo1, ammo2), and
    what the player wears: gear = (shoes, equipment)."""
    out = TRACES / "arms{}".format(number)
    out.mkdir(parents=True, exist_ok=True)
    weapon, sub, ammo1, ammo2 = weapons
    (out / "settings.lua").write_text(
        WARP.format(*place) + "TRACE_NO_ENEMIES = false\nTRACE_FIRST = 1500\n"
        "TRACE_SEED = {}\nTRACE_SEED_FROM = 1640\nTRACE_ATTACK = true\n"
        "TRACE_SUBWEAPON = {}\nTRACE_WEAPONS = {{ weapon = {}, sub = {}, ammo1 = {}, ammo2 = {} }}\n"
        "TRACE_GEAR = {{ shoes = {}, equipment = {} }}\n"
        .format(600 + number, "true" if sub else "false", weapon, sub, ammo1, ammo2, *gear))
    command = [sys.executable, str(EMU / "run_mesen.py"), rom, "--frames", "8000",
               "--out", str(out)]
    for item in START_GAME:
        command += ["--input", item]
    for probe in (out / "settings.lua", EMU / "probes" / "player_trace.lua"):
        command += ["--probe", str(probe)]
    ok = subprocess.run(command, stdout=subprocess.DEVNULL).returncode == 0
    mend(out / "player.csv")
    print(out.name, "done" if ok else "FAILED")
    return ok


def mend(path):
    """Once in a few tens of thousands of frames the probe's row is cut short and the next one
    follows on the same line (cause unknown): the cut row is dropped."""
    if not path.exists():
        return
    lines = path.read_text().splitlines()
    columns = lines[0].count(",") + 1
    kept = [lines[0]]
    for line in lines[1:]:
        fields = line.split(",")
        if len(fields) > columns:
            fields = fields[-columns:]
        if len(fields) == columns:
            kept.append(",".join(fields))
    path.write_text("\n".join(kept) + "\n")


def record_ride(rom, number, place, enemies=False, attack=False, items=False):
    """A run from a platform's place; with enemies, for the way they appear, and attacking."""
    kind = "items" if items else "fight" if attack else "walk" if enemies else "ride"
    out = TRACES / "{}{}".format(kind, number)
    out.mkdir(parents=True, exist_ok=True)
    (out / "settings.lua").write_text(
        WARP.format(*place) + "TRACE_NO_ENEMIES = {}\nTRACE_FIRST = 1500\n"
        "TRACE_SEED = {}\nTRACE_SEED_FROM = 1640\n".format(
            "false" if enemies else "true",
            (400 if items else 300 if attack else 200 if enemies else 100) + number)
        + ("TRACE_ATTACK = true\n" if attack else "")
        + ("TRACE_ITEMS = true\n" if items else ""))
    command = [sys.executable, str(EMU / "run_mesen.py"), rom,
               "--frames", "8000" if attack else "5000" if enemies else "3000",
               "--out", str(out)]
    for item in START_GAME:
        command += ["--input", item]
    for probe in (out / "settings.lua", EMU / "probes" / "player_trace.lua"):
        command += ["--probe", str(probe)]
    ok = subprocess.run(command, stdout=subprocess.DEVNULL).returncode == 0
    mend(out / "player.csv")
    print(out.name, "done" if ok else "FAILED")
    return ok


# Takes the player's last energy now and then, so that he loses lives where the random play has
# taken him.
DEATH = """do
    local frame = 0
    emu.addEventCallback(function()
        frame = frame + 1
        local r = function(a) return emu.read(a, emu.memType.nesDebug) end
        local w = function(a, v) emu.write(a, v, emu.memType.nesDebug) end
        if (frame == {} or frame == {}) and r(0x1C) == 3 and r(0x532) == 0 then
            w(0x503, 0) w(0x532, 0xFF) w(0x3EA, 0x80)
        end
    end, emu.eventType.endFrame)
end
"""
DEATHS = [(1700, 2200), (1731, 2313), (1802, 2450), (1877, 2521)]


def record_death(rom, number, place, frames):
    out = TRACES / "death{}".format(number)
    out.mkdir(parents=True, exist_ok=True)
    (out / "settings.lua").write_text(
        DEATH.format(*frames) + WARP.format(*place)
        + "TRACE_SEED = {}\nTRACE_SEED_FROM = 1640\n".format(500 + number))
    command = [sys.executable, str(EMU / "run_mesen.py"), rom, "--frames", "3000",
               "--out", str(out)]
    for item in START_GAME:
        command += ["--input", item]
    for probe in (out / "settings.lua", EMU / "probes" / "player_trace.lua"):
        command += ["--probe", str(probe)]
    ok = subprocess.run(command, stdout=subprocess.DEVNULL).returncode == 0
    mend(out / "player.csv")
    print(out.name, "done" if ok else "FAILED")
    return ok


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
    mend(out / "player.csv")
    print(name, "done" if ok else "FAILED")
    return ok


def main():
    global TRACES
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("rom")
    parser.add_argument("--water", action="store_true",
                        help="only the runs that attack in the hoppers' water areas, into "
                        "local/scratch/water (the player still diverges there after an attack: "
                        "not part of the standard traces)")
    parser.add_argument("--arms", metavar="WEAPON,SUB,AMMO1,AMMO2",
                        help="only fights with this weapon, sub-weapon and ammunition (values of "
                        "$0517, $0518, $0501, $0502), from the places of the ordinary fights, into "
                        "local/scratch/arms")
    parser.add_argument("--gear", metavar="SHOES,EQUIPMENT",
                        help="with --arms: the shoes worn and the equipment ($050C, $0509)")
    parser.add_argument("--places", metavar="LAYER,AREA,COLUMN,ROW;...",
                        help="with --arms: fight from these places instead")
    parser.add_argument("--out", help="with --arms: the folder, instead of local/scratch/arms")
    parser.add_argument("--jobs", type=int, default=8, help="emulators run at once")
    args = parser.parse_args()
    if args.arms:
        TRACES = ROOT / (args.out or "local/scratch/arms")
        weapons = tuple(int(v) for v in args.arms.split(","))
        places = MOBS + GUNMEN + RUFFIANS + RIDES
        if args.places:
            places = [tuple(int(v, 0) for v in p.split(",")) for p in args.places.split(";")]
        gear = tuple(int(v, 0) for v in args.gear.split(",")) if args.gear else (0, 0)
        with concurrent.futures.ThreadPoolExecutor(args.jobs) as pool:
            results = list(pool.map(lambda item: record_arms(args.rom, *item, weapons, gear),
                                    enumerate(places, 1)))
        sys.exit(0 if all(results) else 1)
    if args.water:
        TRACES = ROOT / "local" / "scratch" / "water"
        with concurrent.futures.ThreadPoolExecutor(args.jobs) as pool:
            results = list(pool.map(lambda item: record_ride(args.rom, *item, True, True),
                                    enumerate(HOPPERS * FIGHTS, 301)))
        sys.exit(0 if all(results) else 1)
    runs = [("r{}".format(seed), seed, None) for seed in range(1, 9)]
    runs += [("a{}-{}".format(*area), 21 + i, area) for i, area in enumerate(AREAS)]
    with concurrent.futures.ThreadPoolExecutor(args.jobs) as pool:
        results = list(pool.map(lambda run: record(args.rom, *run), runs))
        results += pool.map(lambda item: record_ladder(args.rom, *item),
                            [(n, *ladder) for n, ladder in enumerate(LADDERS, 1)])
        results += pool.map(lambda item: record_dive(args.rom, *item), enumerate(DIVES, 1))
        results += pool.map(lambda item: record_ride(args.rom, *item), enumerate(RIDES, 1))
        results += pool.map(lambda item: record_ride(args.rom, *item, True), enumerate(RIDES, 1))
        # Fights need luck to land a hit: several runs from each place.
        results += pool.map(lambda item: record_ride(args.rom, *item, True, True),
                            enumerate(RIDES * FIGHTS, 1))
        results += pool.map(lambda item: record_ride(args.rom, *item, True, True, True),
                            enumerate(ITEMS * FIGHTS, 1))
        results += pool.map(lambda item: record_ride(args.rom, *item, True, True),
                            enumerate(GUNMEN * FIGHTS, 101))
        results += pool.map(lambda item: record_ride(args.rom, *item, True, True),
                            enumerate(RUFFIANS * FIGHTS, 201))
        results += pool.map(lambda item: record_ride(args.rom, *item, True, True),
                            enumerate(MOBS * FIGHTS, 401))
        results += pool.map(lambda item: record_ride(args.rom, *item, True),
                            enumerate(WET_MOBS, 401))
        # In the water of the hoppers (type 12) too, without attacks.
        results += pool.map(lambda item: record_ride(args.rom, *item, True),
                            enumerate(HOPPERS * FIGHTS, 301))
        results += pool.map(lambda item: record_death(args.rom, *item),
                            [(n, place, DEATHS[n % len(DEATHS)])
                             for n, place in enumerate(RIDES, 1)])
    sys.exit(0 if all(results) else 1)


if __name__ == "__main__":
    main()
