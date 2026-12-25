-- Sample mod: every callback, log, json and require,
-- cells, a struct view and mem, and one callback that fails on purpose. tests/test_kernel.cpp runs it headless.
-- --8<-- [start:require]
local counter = require("lib.counter")
-- --8<-- [end:require]

-- --8<-- [start:state]
local state = json.load("state.json") or { loads = 0, ticks = 0 }
state.loads = state.loads + 1
log.info("loaded", state.loads, "time(s), ticks saved last time:", state.ticks)
-- --8<-- [end:state]

local ticks = counter.new(0)
local show = true
local speed = 1.0

-- --8<-- [start:data]
-- Step 3: two cells, a struct field, and the player object's position when there is one.
local function data_line(n)
    local g = cell.gcGlobalVar
    local cam = g.cameraPos
    local player = "none"
    local ok, members = pcall(objects.group, struct.address(g, "playerGroup"))
    if ok and members[1] then
        local layout = struct.ScriptCharObj(members[1]).scriptCharacter20.character70.layout
        local p = layout.posPtr
        player = p == 0 and "no position"
            or string.format("(%.2f, %.2f, %.2f)", mem.read_f32(p), mem.read_f32(p + 4), mem.read_f32(p + 8))
    end
    log.info(string.format("data tick %d: globalTimestamp %d, fadeState %d, camera (%.2f, %.2f, %.2f), player %s",
        n, cell.globalTimestamp, cell.fadeState, cam[0], cam[1], cam[2], player))
end
-- --8<-- [end:data]

-- --8<-- [start:tick]
mod.on_tick(function()
    local n = counter.step(ticks)
    if n == 1 or n % 600 == 0 then
        log.info("tick", n)
    end
    if n == 1 or n % 300 == 0 then
        data_line(n)
    end
end)
-- --8<-- [end:tick]

-- --8<-- [start:fail]
-- Fails on its third tick. The error turns this callback off and the first one keeps running.
mod.on_tick(function()
    if ticks.value >= 3 then
        error("deliberate failure at tick " .. ticks.value)
    end
end)
-- --8<-- [end:fail]

-- --8<-- [start:ui]
mod.on_draw_ui(function()
    imgui.text("ticks: " .. ticks.value)
    local changed
    changed, show = imgui.checkbox("Show the speed", show)
    if show then
        changed, speed = imgui.slider_float("Speed", speed, 0.5, 2.0)
    end
    if imgui.button("Write a log line") then
        log.warn("button pressed at tick", ticks.value)
    end
end)
-- --8<-- [end:ui]

-- --8<-- [start:save]
mod.on_save_config(function()
    state.ticks = ticks.value
    state.speed = speed
    json.save("state.json", state)
end)
-- --8<-- [end:save]

-- --8<-- [start:unload]
mod.on_unload(function()
    log.info("unloading after", ticks.value, "ticks")
end)
-- --8<-- [end:unload]
