-- Logs graphics-set loads and pattern-table uploads to gfx.csv, and saves the final CHR-RAM and
-- palette RAM (chr.bin, palette.bin). Appended to driver.lua through run_mesen.py --probe.
do
    local out = assert(io.open(CONFIG.out .. "/gfx.csv", "w"))
    out:write("event,frame,value\n")
    local sites = {} -- CPU address of the code writing to the pattern tables -> byte count

    emu.addMemoryCallback(function()
        local state = emu.getState()
        out:write(string.format("set,%d,%d\n", state["ppu.frameCount"], state["cpu.a"]))
    end, emu.callbackType.exec, 0xC219)

    emu.addMemoryCallback(function()
        local state = emu.getState()
        if (state["ppu.videoRamAddr"] & 0x3FFF) < 0x2000 then
            sites[state["cpu.pc"]] = (sites[state["cpu.pc"]] or 0) + 1
        end
    end, emu.callbackType.write, 0x2007)

    local function save(name, mem_type, size)
        local bytes = {}
        for i = 0, size - 1 do bytes[#bytes + 1] = string.char(emu.read(i, mem_type)) end
        local file = assert(io.open(CONFIG.out .. "/" .. name, "wb"))
        file:write(table.concat(bytes))
        file:close()
    end

    finalizers[#finalizers + 1] = function()
        for pc, count in pairs(sites) do out:write(string.format("site,%04X,%d\n", pc, count)) end
        out:close()
        save("chr.bin", emu.memType.nesChrRam, 0x2000)
        save("palette.bin", emu.memType.nesPaletteRam, 0x20)
    end
end
