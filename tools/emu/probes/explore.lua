-- Starts a game at the place of JOB (defined by explore.py) with everything one can carry, and
-- writes game.csv: the program's state, the frame counter, the buttons and the sounds asked for.
-- Goes before player_trace.lua, whose random walk plays the game.
TRACE_FIRST = 1
TRACE_ATTACK = true
TRACE_SUBWEAPON = true
TRACE_SEED = JOB.seed
TRACE_SEED_FROM = 1330
do
    local function r(a) return emu.read(a, emu.memType.nesDebug) end
    local function w(a, v) emu.write(a, v, emu.memType.nesDebug) end
    -- After the new game has set its own place, before it is loaded (7:CECF).
    emu.addMemoryCallback(function()
        w(0x20, JOB.layer)
        w(0x3D, JOB.area)
        w(0x58, JOB.column // 16)
        w(0x59, JOB.row)
        w(0x22, 9)    -- lives
        w(0x500, 3)   -- keys, and most keys
        w(0x504, 3)
        w(0x501, 16)  -- ammunition, and most of it
        w(0x502, 16)
        w(0x505, 16)
        w(0x506, 16)
        w(0x503, 64)  -- energy
        w(0x507, 4)
        w(0x50A, 0xFF) -- every tool
        w(0x50B, 0x1F) -- every weapon
        w(0x50E, 32)   -- slingshot shots
        w(0x518, 1)    -- bombs on Up+B
    end, emu.callbackType.exec, 0xCECF)

    local out = assert(io.open(CONFIG.out .. "/game.csv", "w"))
    out:write("frame,mode,sub,clock,pressed,held,sounds\n")
    local sounds, at = {}, 0
    emu.addMemoryCallback(function()
        sounds[#sounds + 1] = string.format("%02X", emu.getState()["cpu.a"])
    end, emu.callbackType.exec, 0xC1CC)
    emu.addEventCallback(function()
        at = at + 1
        out:write(string.format("%d,%d,%d,%d,%d,%d,%s\n", at, r(0), r(1), r(2), r(4), r(6),
                                table.concat(sounds, " ")))
        sounds = {}
    end, emu.eventType.endFrame)
    finalizers[#finalizers + 1] = function() out:close() end
end
