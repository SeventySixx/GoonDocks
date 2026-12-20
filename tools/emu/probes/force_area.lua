-- Makes the game load area FORCE_AREA of layer FORCE_LAYER when a game starts, to check areas
-- that are hard to reach. Prepend a file defining both, and pass this probe before the others.
do
    local done = false
    emu.addMemoryCallback(function()
        if done then return end
        done = true
        emu.write(0x20, FORCE_LAYER, emu.memType.nesMemory)
        emu.write(0x3D, FORCE_AREA, emu.memType.nesMemory)
    end, emu.callbackType.exec, 0xE07D)
end
