-- Saves the 2 KiB of nametable RAM (nametable.bin) and where the game thinks it is (area.txt) at
-- the end of the run. Appended to driver.lua through run_mesen.py --probe.
finalizers[#finalizers + 1] = function()
    local bytes = {}
    for i = 0, 0x7FF do bytes[#bytes + 1] = string.char(emu.read(i, emu.memType.nesNametableRam)) end
    local file = assert(io.open(CONFIG.out .. "/nametable.bin", "wb"))
    file:write(table.concat(bytes))
    file:close()
    local function r(a) return emu.read(a, emu.memType.nesDebug) end
    local info = assert(io.open(CONFIG.out .. "/area.txt", "w"))
    info:write(string.format("layer=%d area=%d theme=%d column=%d\n", r(0x20), r(0x3D), r(0x21), r(0x2C)))
    info:close()
end
