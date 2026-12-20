-- Makes the game's own loader load graphics set FORCE_SET in place of set 2 (first area), to check
-- sets whose areas are hard to reach. Prepend a file defining FORCE_SET, and pass this probe
-- before gfx_uploads.lua so that the log records the replaced value.
do
    emu.addMemoryCallback(function()
        local state = emu.getState()
        if state["cpu.a"] == 2 then
            state["cpu.a"] = FORCE_SET
            emu.setState(state)
        end
    end, emu.callbackType.exec, 0xC219)
end
