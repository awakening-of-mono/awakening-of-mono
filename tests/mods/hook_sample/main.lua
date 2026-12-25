-- Sample mod for step 4: one of each hook kind and game.call, none of
-- which changes what the game does, so a run with it logs what a run without it logs plus these lines.
local counts = {}
local function count(name)
    counts[name] = (counts[name] or 0) + 1
end

-- --8<-- [start:prepost]
-- Lua pre and post hooks on two cold functions: every call is logged with its arguments.
for _, name in ipairs({ "fadeIn", "fadeOut" }) do
    hook.add(name, function(args)
        count(name)
        log.info(string.format("%s pre: %.3f, wait %d, release %d", name, args.speed or args.duration, args.wait,
            args.releaseGame))
    end, function(args)
        log.info(name .. " post")
    end)
end
-- --8<-- [end:prepost]

-- --8<-- [start:noreturn]
-- A pre hook on a function that never returns: its post would never run, so it has none.
hook.add("st_gameflow", function()
    count("st_gameflow")
    log.info("st_gameflow entered")
end)
-- --8<-- [end:noreturn]

-- --8<-- [start:skip]
-- hook.skip: the hook makes the call itself through game.call, which skips this hook, then skips the original.
hook.add("ReleaseGame", function(args)
    count("ReleaseGame")
    game.call.ReleaseGame(args.bits)
    return hook.skip
end)
-- --8<-- [end:skip]

-- --8<-- [start:rule]
-- Native rules, run in C++ with no Lua call: scale by 1, so the values stay what they were.
hook.rule("PauseGame", { arg = "bits", scale = 1 })
hook.rule("getPlayerMaxHp", { result = true, scale = 1 })
-- --8<-- [end:rule]

-- --8<-- [start:observe]
-- A batched observer on a hot function: one Lua call a tick with every call of that tick.
local camCalls, camTicks = 0, 0
hook.observe("get_main_cameraman", function(calls)
    camCalls = camCalls + #calls
    camTicks = camTicks + 1
end, 64)
-- --8<-- [end:observe]

-- --8<-- [start:call]
local tick = 0
mod.on_tick(function()
    tick = tick + 1
    if tick == 1 then
        local ok, err = pcall(game.call.fadeIn, 1.0, 0, 0)
        log.info("game.call.fadeIn from on_tick refused: " .. tostring(not ok) .. " (" .. tostring(err) .. ")")
    end
    if tick == 1 or tick % 600 == 0 then
        log.info(string.format("tick %d: max hp %.1f, max grip %.1f; get_main_cameraman %d calls over %d ticks",
            tick, game.call.getPlayerMaxHp(), game.call.getPlayerMaxGrip(), camCalls, camTicks))
    end
end)
-- --8<-- [end:call]

mod.on_unload(function()
    local names = {}
    for name in pairs(counts) do names[#names + 1] = name end
    table.sort(names)
    local parts = {}
    for _, name in ipairs(names) do parts[#parts + 1] = name .. " " .. counts[name] end
    log.info("hook calls: " .. table.concat(parts, ", ") .. "; get_main_cameraman observed " .. camCalls)
end)

log.info("hook sample loaded, " .. #hook.list() .. " hookable functions")
