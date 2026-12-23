-- Writes player.csv: one row per frame from frame TRACE_FIRST (default 1500) with the buttons the
-- game saw and the player's state. Define TRACE_SEED to replace the scripted input, from that
-- frame on, with reproducible random walking, jumping, crouching and climbing.
do
    local first = TRACE_FIRST or 1500
    local out = assert(io.open(CONFIG.out .. "/player.csv", "w"))
    out:write("frame,held,pressed,camera,x,y,vy,state,layer,area,health,mode,slip,speed,object,pose,facing,placed,vx,first,last")
    local fields = { "type", "flags", "x", "y", "state", "timer", "center", "dir", "cooldown",
                     "base", "ovx", "ovy", "ridden", "entry", "sprite", "pose", "delay" }
    for slot = 5, 7 do
        for _, name in ipairs(fields) do out:write(",s" .. slot .. name) end
    end
    for slot = 8, 15 do
        for _, name in ipairs({ "type", "flags", "x", "y", "delay", "kind", "hp", "struck", "tint", "state", "sxh", "sxl", "syh", "syl",
                            "gravity", "limit", "aux", "dir", "yfrac", "anim", "apose", "adelay", "sprite", "shot", "phase", "mark" }) do
            out:write(",e" .. slot .. name)
        end
    end
    out:write(",scrolled,cursor,checked,clock,random,safety,knocked,blink,hazard,previous,wtype,wstate,wx,wy,wpose,wdelay,wsprite,wtimer,rnd,shiftlow,shifthigh,oldlow,oldhigh,newlow,newhigh,noenemies,keys,ammo1,ammo2,maxkeys,max1,max2,levels,items,uses,drop,prize,cycle,fentry0,fentry1,ftimer0,ftimer1,weapon,subweapon")
    for slot = 1, 4 do
        for _, name in ipairs({ "type", "state", "x", "y", "vx", "vy", "timer", "flags", "dir", "sprite", "pose", "delay", "aux" }) do
            out:write(",w" .. slot .. name)
        end
    end
    out:write(",pflags")
    for slot = 1, 2 do
        for _, name in ipairs({ "drag", "lift", "up" }) do out:write(",w" .. slot .. name) end
    end
    for slot = 8, 15 do out:write(",e" .. slot .. "hitby") end
    out:write(",opened,gear,swing\n")
    local count = 0
    local given, armed = false, false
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
            if count + 1 <= (TRACE_SEED_FROM or first) then return end
            if left == 0 then
                local choices = { {}, { "right" }, { "right" }, { "left" }, { "left" }, { "up" },
                                  { "down" }, { "a" }, { "a", "right" }, { "a", "left" } }
                -- Fighting runs also use the yo-yo, often.
                if TRACE_ATTACK then
                    for _ = 1, 3 do
                        for _, more in ipairs({ { "b" }, { "b", "right" }, { "b", "left" },
                            { "b", "down" }, { "b", "a" } }) do
                            choices[#choices + 1] = more
                        end
                    end
                end
                -- Runs with a sub-weapon also use it (Up and B), often.
                if TRACE_SUBWEAPON then
                    for _ = 1, 3 do
                        choices[#choices + 1] = { "up", "b" }
                        choices[#choices + 1] = { "up", "b", "right" }
                        choices[#choices + 1] = { "up", "b", "left" }
                    end
                end
                buttons = choices[random(#choices) + 1]
                left = 1 + random((buttons[1] == "a" or buttons[1] == "b") and 4 or 60)
            end
            left = left - 1
            local state = { up = false, down = false, left = false, right = false,
                            a = false, b = false, select = false, start = false }
            for _, b in ipairs(buttons) do state[b] = true end
            emu.setInput(state, 0)
        end, emu.eventType.inputPolled)
    end

    -- The random number is read by the logic of a frame, not when the frame ends.
    local logic_random = 0
    emu.addMemoryCallback(function()
        logic_random = emu.read(0x0F, emu.memType.nesDebug)
    end, emu.callbackType.exec, 0xE282)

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
        out:write(string.format("%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d", count, r(0x06), r(0x04), camera, x,
            r(0x336) * 256 + r(0x348), vy, r(0x3EA), r(0x20), r(0x3D), r(0x503), r(0x1C), r(0x49), r(0x50C), object, r(0x312), r(0x3D8),
            TRACE_PLACED or 0, r(0x3F) * 256 + r(0x3E), r(0x50), r(0x51)))
        for i = 5, 7 do
            for _, value in ipairs({ r(0x3C6 + i), r(0x300 + i), r(0x35A + i) * 256 + r(0x36C + i),
                                     r(0x336 + i), r(0x3EA + i), r(0x444 + i), r(0x432 + i),
                                     r(0x48C + i), r(0x47A + i),
                                     r(0x49E + i) * 256 + r(0x348 + i),
                                     r(0x3A2 + i) * 256 + r(0x3B4 + i),
                                     r(0x37E + i) * 256 + r(0x390 + i), r(0x468 + i),
                                     r(0x456 + i), r(0x312 + i), r(0x40E + i), r(0x3FC + i) }) do
                out:write("," .. value)
            end
        end
        for i = 8, 15 do
            for _, value in ipairs({ r(0x3C6 + i), r(0x300 + i), r(0x35A + i) * 256 + r(0x36C + i),
                                     r(0x336 + i), r(0x49E + i), r(0x432 + i), r(0x444 + i), r(0x456 + i), r(0x324 + i), r(0x3EA + i),
                                     r(0x3A2 + i), r(0x3B4 + i), r(0x37E + i), r(0x390 + i), r(0x47A + i),
                                     r(0x48C + i), r(0x468 + i), r(0x3D8 + i), r(0x348 + i), r(0x420 + i),
                                     r(0x40E + i), r(0x3FC + i), r(0x312 + i), r(0x4A8 + i), r(0x4B0 + i), r(0x4B8 + i) }) do
                out:write("," .. value)
            end
        end
        out:write(string.format(",%d,%d,%d,%d,%d,%d,%d,%d,%d", r(0x60), r(0x61), r(0x63) * 256 + r(0x62),
                                r(0x02), r(0x0F), r(0x516), r(0x523), r(0x324), r(0x52F)))
        -- The player's earlier state and the first weapon slot.
        out:write(string.format(",%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d", r(0x3A2), r(0x3C7), r(0x3EB),
                                r(0x35B), r(0x337), r(0x40F), r(0x3FD), r(0x313), r(0x445), logic_random,
                                r(0x4E), r(0x4F), r(0x31), r(0x32), r(0x2F), r(0x30),
                                TRACE_NO_ENEMIES and 1 or 0))
        -- What the player carries and the counters of drops and pick-ups.
        for a = 0x500, 0x507 do
            if a ~= 0x503 then out:write("," .. r(a)) end
        end
        out:write(string.format(",%d,%d,%d,%d,%d", r(0x50B), r(0x50E), r(0x51D), r(0x524), r(0x525)))
        out:write(string.format(",%d,%d,%d,%d", r(0x52B), r(0x52C), r(0x52D), r(0x52E)))
        out:write(string.format(",%d,%d", r(0x517), r(0x518)))
        -- The player's weapons: slots 1 to 4.
        for i = 1, 4 do
            out:write(string.format(",%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d", r(0x3C6 + i), r(0x3EA + i),
                r(0x35A + i) * 256 + r(0x36C + i), r(0x336 + i) * 256 + r(0x348 + i),
                r(0x3A2 + i) * 256 + r(0x3B4 + i), r(0x37E + i) * 256 + r(0x390 + i), r(0x444 + i),
                r(0x432 + i), r(0x468 + i), r(0x312 + i), r(0x40E + i), r(0x3FC + i), r(0x47A + i)))
        end
        out:write(string.format(",%d", r(0x432)))
        -- Slots 1 and 2 as a boomerang needs them, and which weapons each enemy still has on it.
        for i = 1, 2 do
            out:write(string.format(",%d,%d,%d", r(0x47A + i), r(0x48C + i), r(0x456 + i)))
        end
        for i = 8, 15 do out:write("," .. r(0x456 + i)) end
        out:write(string.format(",%d,%d,%d\n", r(0x5C), r(0x509), r(0x3B4)))
        -- A run can be given room for ammunition and keys, and what thieves are after: without
        -- items it would have none. Once, when it has arrived.
        if TRACE_ITEMS and not given and count > 1640 then
            for a = 0x504, 0x506 do emu.write(a, 9, emu.memType.nesDebug) end
            emu.write(0x50B, r(0x50B) | 4, emu.memType.nesDebug)
            given = true
        end
        -- A run can be given a weapon, a sub-weapon and ammunition: TRACE_WEAPONS = { weapon = n,
        -- sub = n, ammo1 = n, ammo2 = n }. Once, when it has arrived.
        if TRACE_WEAPONS and not armed and count > 1640 then
            local w = TRACE_WEAPONS
            for a = 0x504, 0x506 do emu.write(a, 9, emu.memType.nesDebug) end
            emu.write(0x517, w.weapon or 0, emu.memType.nesDebug)
            emu.write(0x518, w.sub or 0, emu.memType.nesDebug)
            emu.write(0x501, w.ammo1 or 0, emu.memType.nesDebug)
            emu.write(0x502, w.ammo2 or 0, emu.memType.nesDebug)
            -- The slingshot has its shots; it and the boomerang are owned (thieves are after it).
            if w.weapon == 1 then
                emu.write(0x50E, 40, emu.memType.nesDebug)
                emu.write(0x50B, r(0x50B) | 2, emu.memType.nesDebug)
            elseif w.weapon == 2 then
                emu.write(0x50B, r(0x50B) | 4, emu.memType.nesDebug)
            end
            armed = true
        end
        -- A run can be given shoes and equipment: TRACE_GEAR = { shoes = n, equipment = bits }.
        if TRACE_GEAR and not dressed and count > 1640 then
            emu.write(0x50C, TRACE_GEAR.shoes, emu.memType.nesDebug)
            emu.write(0x509, TRACE_GEAR.equipment, emu.memType.nesDebug)
            dressed = true
        end
        -- Enemies are not implemented yet: a run can do without them.
        if TRACE_NO_ENEMIES then
            for i = 8, 11 do emu.write(0x3C6 + i, 0, emu.memType.nesDebug) end
        end
        TRACE_PLACED = 0
        object = 0
    end, emu.eventType.endFrame)
    finalizers[#finalizers + 1] = function() out:close() end
end
