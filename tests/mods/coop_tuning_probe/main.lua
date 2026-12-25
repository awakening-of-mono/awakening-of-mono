-- Is the player's tuning record per player in co-op? Run
-- with AOM_COOP=1. Each player's frame calls updatePowerWork(heapup, heapup2, jumpup, obj) with the three charge
-- times its PlayerWork's editWorkInitData holds (nico_player1): the objects seen, each one's record address, and
-- the jump-up time each passes before and after player.set("jump_charge_time", 0.5). Read-only but for that set.
-- Logs "STAGE done".
local tick = 0
local function say(fmt, ...) log.info(string.format("[coop-tuning] " .. fmt, ...)) end
local function wait(n) for _ = 1, n do coroutine.yield() end end

local seen = {}
hook.observe("updatePowerWork", function(calls)
    for i = 1, #calls do
        local c = calls[i]
        local s = seen[c.obj] or { n = 0 }
        s.n = s.n + 1
        s.jump, s.sword, s.bow = c.jumpupRate, c.heapupRate, c.heapup2Rate
        seen[c.obj] = s
    end
end, 64)

local function report(label)
    local n = 0
    for obj, s in pairs(seen) do
        n = n + 1
        local work = game.call.GetSCRCharaAIWorkPtr(obj)
        local rec = work ~= 0 and mem.read_u32(work + 0x184) or 0
        say("%s: obj 0x%08x, %d calls, record 0x%08x, sword %.4f bow %.4f jump %.4f", label, obj, s.n, rec, s.sword,
            s.bow, s.jump)
    end
    say("%s: %d players call updatePowerWork", label, n)
end

local function main()
    say("STAGE start")
    while true do
        local ok, _, _, _, _, hp, _, mode = pcall(colossus.player)
        local world = creatures.state()
        if ok and mode == "DEFAULT" and hp > 0 and world.active and not world.locked then break end
        coroutine.yield()
    end
    wait(600)
    report("game's values")
    seen = {}
    player.set("jump_charge_time", 0.5)
    wait(120)
    report("jump_charge_time 0.5")
    player.reset("jump_charge_time")
    say("STAGE done tick=%d", tick)
end

local co = coroutine.create(main)
mod.on_tick(function()
    tick = tick + 1
    if coroutine.status(co) ~= "suspended" then return end
    local ok, err = coroutine.resume(co)
    if not ok then say("STAGE failed: %s", tostring(err)) end
end)
