-- The held loads probe after its reload (main.lua's last phase): the watcher copied this file over main.lua and the
-- developer mode's file check reloaded the mod, dropping its state as a disable does. Its water body must be gone and
-- with it the reference it held on stage 353 (back to the count main.lua read before it, at the same place).
local tick, fails = 0, 0
local function say(fmt, ...)
    log.info(string.format("[held] " .. fmt, ...))
end
local function check(label, ok, detail)
    if not ok then fails = fails + 1 end
    say("%s: %s%s", label, ok and "PASS" or "FAIL", detail and (" (" .. detail .. ")") or "")
end

local phase = json.load("phase.json") or {}
say("reloaded: main_after.lua runs (main.lua's phase %s at tick %s, %s fails)", tostring(phase.phase),
    tostring(phase.tick), tostring(phase.fails))

mod.on_tick(function()
    tick = tick + 1
    if tick ~= 300 then return end
    local bodies = 0
    for _, b in ipairs(water.list() or {}) do
        if b.mod == "held_loads_probe" then bodies = bodies + 1 end
    end
    local r = game.call.stagemanager_checkstageAlreadyLoadRequested(353)
    say("after the reload: stage 353 refs %d (before the hold %s); this mod's bodies %d", r, tostring(phase.base),
        bodies)
    check("the reload took the body away and let go of stage 353", phase.base ~= nil and r == phase.base and
        bodies == 0, string.format("refs %d, before %s; %d bodies", r, tostring(phase.base), bodies))
    say("STAGE done tick=%d fails=%d", tick, fails + (phase.fails or 0))
end)
