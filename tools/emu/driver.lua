-- Executed by Mesen 2 in test-runner mode. run_mesen.py prepends the CONFIG table.
local frame = 0
local trace
local finalizers = {} -- Probes append functions to run before the emulator stops.

local function write_file(name, data)
    local file = assert(io.open(CONFIG.out .. "/" .. name, "wb"))
    file:write(data)
    file:close()
end

local function read(address)
    return emu.read(address, emu.memType.nesDebug)
end

local function on_input_polled()
    local state = { up = false, down = false, left = false, right = false,
                    a = false, b = false, select = false, start = false }
    for _, span in ipairs(CONFIG.inputs) do
        -- "frame" counts completed frames, so the one being emulated is frame + 1.
        if frame + 1 >= span.first and frame + 1 <= span.last then
            for _, button in ipairs(span.buttons) do state[button] = true end
        end
    end
    emu.setInput(state, 0)
end

local function on_end_frame()
    frame = frame + 1
    if trace then
        local row = { frame }
        for _, address in ipairs(CONFIG.watch) do row[#row + 1] = read(address) end
        trace:write(table.concat(row, ","), "\n")
    end
    if CONFIG.screenshots[frame] then
        write_file(string.format("frame_%06d.png", frame), emu.takeScreenshot())
    end
    if CONFIG.dumps[frame] then
        local bytes = {}
        for address = 0, 0x7FF do bytes[#bytes + 1] = string.char(read(address)) end
        write_file(string.format("ram_%06d.bin", frame), table.concat(bytes))
    end
    if frame >= CONFIG.frames then
        if trace then trace:close() end
        for _, finalize in ipairs(finalizers) do finalize() end
        emu.stop(CONFIG.success)
    end
end

if #CONFIG.watch > 0 then
    trace = assert(io.open(CONFIG.out .. "/trace.csv", "w"))
    local header = { "frame" }
    for _, address in ipairs(CONFIG.watch) do
        header[#header + 1] = string.format("$%04X", address)
    end
    trace:write(table.concat(header, ","), "\n")
end

emu.addEventCallback(on_input_polled, emu.eventType.inputPolled)
emu.addEventCallback(on_end_frame, emu.eventType.endFrame)
