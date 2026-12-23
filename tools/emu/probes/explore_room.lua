-- For a JOB at a door: Up goes in, then buttons are tapped at random, which tries the commands of
-- the room. Goes after player_trace.lua, so that its buttons win over the random walk's.
if JOB.kind == "door" then
    local at, seed, buttons = 0, JOB.seed * 7919 + 1, {}
    local function random(n)
        seed = seed ~ (seed << 13) & 0xFFFFFFFF
        seed = seed ~ (seed >> 17)
        seed = seed ~ (seed << 5) & 0xFFFFFFFF
        return seed % n
    end
    emu.addEventCallback(function() at = at + 1 end, emu.eventType.endFrame)
    emu.addEventCallback(function()
        if at < 1330 then return end
        local state = { up = false, down = false, left = false, right = false,
                        a = false, b = false, select = false, start = false }
        if at < 1345 then
            state.up = false
        elseif at < 1500 then
            state.up = at % 30 < 20
        else
            if at % 14 == 0 then
                local choices = { "a", "a", "a", "a", "up", "down", "down", "left", "right", "b" }
                buttons = { choices[random(#choices) + 1] }
            end
            if at % 14 < 3 then
                for _, b in ipairs(buttons) do state[b] = true end
            end
        end
        emu.setInput(state, 0)
    end, emu.eventType.inputPolled)
end
