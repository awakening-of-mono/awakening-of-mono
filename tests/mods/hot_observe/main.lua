-- Hook-cost probe: one batched observer, at most 1 recorded call a
-- tick, on each of four hot functions, so every call of them takes the hook line's cold path while Lua runs once a
-- tick per function.
local names = { "GetLayoutClass", "GetMeshClass", "GetCharacterClass", "iosGetRandom" }
local total = {}
for _, name in ipairs(names) do
    total[name] = 0
    hook.observe(name, function(calls)
        total[name] = total[name] + #calls + (calls.dropped or 0)
    end, 1)
end

local tick = 0
local function report()
    local parts = {}
    for _, name in ipairs(names) do
        parts[#parts + 1] = name .. "=" .. total[name]
    end
    log.info("hot_observe tick " .. tick .. " " .. table.concat(parts, " "))
end

mod.on_tick(function()
    tick = tick + 1
    if tick % 500 == 0 then
        report()
    end
end)
mod.on_unload(report)
