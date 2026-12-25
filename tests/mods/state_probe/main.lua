-- Probe of mod.save_state / mod.load_state. Run 1 (a New Game, then the
-- save gate's shrine save) sets the state once in play; run 2 (the load from the title) logs what the loaded save
-- brought back. Both log the story hash in play.
local tick = 0
local loaded, setDone, began = nil, false, false
-- A control run (data/control.json present) logs the same story hashes without ever setting a state.
local control = json.load("control.json") ~= nil

local function say(fmt, ...)
    log.info(string.format("[state-probe] " .. fmt, ...))
end
local function describe(v)
    if type(v) ~= "table" then return tostring(v) end
    local order = {}
    for k in pairs(v) do order[#order + 1] = tostring(k) end
    table.sort(order)
    local parts = {}
    for _, k in ipairs(order) do parts[#parts + 1] = k .. "=" .. describe(v[k] == nil and v[tonumber(k)] or v[k]) end
    return "{" .. table.concat(parts, " ") .. "}"
end

mod.on_state_loaded(function()
    loaded = mod.load_state()
    began = true -- a New Game or a load: the title's attract demo is over
    say("on_state_loaded at tick %d: %s", tick, describe(loaded))
end)

mod.on_tick(function()
    tick = tick + 1
    if setDone and tick % 100 == 0 then
        local ok, h = pcall(colossus.story_hash)
        if ok then say("tick %d: story hash %08x", tick, h) end
    end
    if setDone or not began then return end
    local ok, _, _, _, _, hp, _, mode = pcall(colossus.player)
    if not ok or mode ~= "DEFAULT" or hp <= 0 then return end
    setDone = true
    local hash = colossus.story_hash()
    if control then
        say("in play at tick %d: control run, no state set; story hash %08x", tick, hash)
    elseif loaded == nil then
        local state = { defeated = { "fox", "ram" }, unlocked = true, order = 3, best = 81.25,
            note = "kept apart from the story" }
        mod.save_state(state)
        say("in play at tick %d: state set %s; story hash %08x", tick, describe(mod.load_state()), hash)
    else
        say("in play at tick %d after a load: state %s; story hash %08x", tick, describe(mod.load_state()), hash)
    end
end)
