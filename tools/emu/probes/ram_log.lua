-- Appends the 2 KiB of RAM to ram.bin at the end of every frame from frame RAM_LOG_FIRST
-- (define it in a file passed before this probe; default 1). Record n is frame FIRST + n.
do
    local first = RAM_LOG_FIRST or 1
    local out = assert(io.open(CONFIG.out .. "/ram.bin", "wb"))
    local count = 0
    emu.addEventCallback(function()
        count = count + 1
        if count < first or count > CONFIG.frames then return end
        local bytes = {}
        for i = 0, 0x7FF do bytes[#bytes + 1] = string.char(emu.read(i, emu.memType.nesDebug)) end
        out:write(table.concat(bytes))
    end, emu.eventType.endFrame)
    finalizers[#finalizers + 1] = function() out:close() end
end
