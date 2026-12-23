#!/usr/bin/env python3
"""Records a game played by hand in Mesen 2, to be compared with the port afterwards.

    record_play.py ROM [--out DIR]

Opens Mesen with its window and the ROM, and runs a script that writes, every frame, what
player_trace.lua records (DIR/player.csv), and in DIR/game.csv the program's state, the frame
counter, the buttons and the sounds asked for. Play normally and close Mesen to end; loading a
save state or rewinding would spoil the recording. Each run gets its own directory.
"""
import argparse
import datetime
import subprocess
from pathlib import Path

from run_mesen import REPO, find_mesen

PREFIX = """
CONFIG = {out = "%s", frames = math.huge}
TRACE_FIRST = 1
frame = 0
finalizers = {}
-- A line at a time, so that nothing is lost when the emulator is closed.
local open = io.open
io.open = function(...)
    local file = open(...)
    if file then file:setvbuf("line") end
    return file
end
do
    local out = assert(io.open(CONFIG.out .. "/game.csv", "w"))
    out:write("frame,mode,sub,clock,pressed,held,sounds\\n")
    local sounds = {}
    local function r(a) return emu.read(a, emu.memType.nesDebug) end
    emu.addMemoryCallback(function()
        sounds[#sounds + 1] = string.format("%%02X", emu.getState()["cpu.a"])
    end, emu.callbackType.exec, 0xC1CC)
    emu.addEventCallback(function()
        frame = frame + 1
        out:write(string.format("%%d,%%d,%%d,%%d,%%d,%%d,%%s\\n", frame, r(0), r(1), r(2), r(4), r(6),
                                table.concat(sounds, " ")))
        sounds = {}
    end, emu.eventType.endFrame)
end
"""


def main():
    parser = argparse.ArgumentParser(
        description=__doc__, formatter_class=argparse.RawTextHelpFormatter)
    parser.add_argument("rom", type=Path)
    parser.add_argument("--out", type=Path)
    args = parser.parse_args()

    stamp = datetime.datetime.now().strftime("%Y%m%d-%H%M%S")
    out = (args.out or REPO / "local" / "play" / stamp).resolve()
    out.mkdir(parents=True, exist_ok=True)
    script = out / "record.lua"
    trace = (Path(__file__).parent / "probes" / "player_trace.lua").read_text(encoding="utf-8")
    script.write_text(PREFIX % out.as_posix() + trace, encoding="utf-8")
    print(out, flush=True)
    subprocess.run([find_mesen(), str(args.rom.resolve()), str(script),
                    "--debug.scriptWindow.allowIoOsAccess=true"])


if __name__ == "__main__":
    main()
