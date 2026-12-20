-- Writes player.csv: one row per frame from frame TRACE_FIRST (default 1500) with the buttons the
-- game saw and the player's state. Define TRACE_SEED to replace the scripted input, from that
-- frame on, with reproducible random walking, jumping, crouching and climbing.
do
    local first = TRACE_FIRST or 1500
    local out = assert(io.open(CONFIG.out .. "/player.csv", "w"))
    out:write("frame,held,pressed,camera,x,y,vy,state,layer,area,health,mode,slip,speed,object,pose,facing,placed,vx\n")
    local count = 0
    local function r(a) return emu.read(a, emu.memType.nesDebug) end

    if TRACE_SEED then
        local seed, buttons, left = TRACE_SEED, {}, 0
        local function random(n) -- xorshift, independent of the host's math library
            seed = seed ~ (seed << 13) & 0xFFFFFFFF
            seed = seed ~ (seed >> 17)
            seed = seed ~ (seed << 5) & 0xFFFFFFFF
            return seed % n
        end
        emu.addEventCallback(function()
            if count + 1 <= first then return end
            if left == 0 then
                local choices = { {}, { "right" }, { "right" }, { "left" }, { "left" }, { "up" },
                                  { "down" }, { "a" }, { "a", "right" }, { "a", "left" } }
                buttons = choices[random(#choices) + 1]
                left = 1 + random((buttons[1] == "a") and 4 or 60)
            end
            left = left - 1
            local state = { up = false, down = false, left = false, right = false,
                            a = false, b = false, select = false, start = false }
            for _, b in ipairs(buttons) do state[b] = true end
            emu.setInput(state, 0)
        end, emu.eventType.inputPolled)
    end

    -- Set when the player is carried by, or lands on, an object (code in PRG bank 6).
    local object = 0
    for _, address in ipairs({ 0x8528, 0x8579, 0x85C4 }) do
        emu.addMemoryCallback(function()
            local prg = emu.convertAddress(address, emu.memType.nesMemory, emu.cpuType.nes)
            if prg.address >> 14 == 6 then object = 1 end
        end, emu.callbackType.exec, address)
    end

    emu.addEventCallback(function()
        count = count + 1
        if count < first or count > CONFIG.frames then return end
        local camera = r(0x30) * 65536 + r(0x2F) * 256 + r(0x2E) -- world, 8.8
        local x = r(0x35A) * 256 + r(0x36C) -- on screen, 8.8
        local vy = r(0x37E) * 256 + r(0x390)
        out:write(string.format("%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d\n", count, r(0x06), r(0x04), camera, x,
            r(0x336) * 256 + r(0x348), vy, r(0x3EA), r(0x20), r(0x3D), r(0x503), r(0x1C), r(0x49), r(0x50C), object, r(0x312), r(0x3D8),
            TRACE_PLACED or 0, r(0x3F) * 256 + r(0x3E)))
        TRACE_PLACED = 0
        object = 0
    end, emu.eventType.endFrame)
    finalizers[#finalizers + 1] = function() out:close() end
end
