-- Probe of Beach Episode (with mods_examples/beach_episode) reloaded, or turned off and on in the pause menu's Mods
-- page, while its dug map chip is in and the player stands by the pond, his death on. On every tick the ground at five
-- places of the chip must answer at the height it had, and he must not leave it.
-- data/plan.json "run":
--   reload   its main.lua changes eight times on the spot (probe.json's watches), then away and back.
--   menu     the pad script turns it off in place, he goes away and back (the game's own ground), it is turned on in
--            place (the game's ground stays until the chip streams), away and back (the pond again), off and on in place.
--   refused  this mod has the chip first: the rope and the lounger come all the same, the pond once it is given back.
--   handover this mod has the chip first, the same dug ground, and gives it back while it stands: beach_episode may ask
--            for it at once, this mod's piece stands alone until the chip streams out, then beach_episode's does.
--   retry    its first two placed.add calls raise: the lounger and the umbrella come later, once each.
-- "STAGE done" ends it.
local tick, fails = 0, 0
local plan = json.load("plan.json") or { run = "reload" }
local BALL = "beach_episode/ball"
local HOME = { x = -310, z = 28, yaw = 270 }
local POINTS = { { -310, 28 }, { -320.5, 34.5 }, { -326, 45 }, { -350, 50 }, { -380, 80 } } -- the second the pond's bed
local CHIP = { x = 33, z = 29 }

local function say(f, ...) log.info(string.format("[beach-reload] " .. f, ...)) end
local function check(what, ok, detail)
    if not ok then fails = fails + 1 end
    say("%s: %s (%s)", what, ok and "PASS" or "FAIL", detail)
end
local function wait(n) for _ = 1, n do coroutine.yield() end end
local function player()
    local ok, x, y, z, _, hp, _, mode = pcall(colossus.player)
    return ok and { x = x, y = y, z = z, hp = hp, mode = mode } or nil
end
local function u32(name) return mem.read_u32(mem.cell_info(name).address) end
local function death(on) mem.write_u32(mem.cell_info("playerEnableDeath").address, on and 1 or 0) end
local function steady(n, limit)
    local s = 0
    for _ = 1, limit or 20000 do
        local p = player()
        s = (u32("vschedGameTimeExec") == 1 and u32("__gameMode") & 1 == 0 and p and p.mode == "DEFAULT" and p.hp > 0)
            and s + 1 or 0
        if s >= n then return true end
        coroutine.yield()
    end
    return false
end
local function goHome()
    death(false)
    local y
    for i = 1, 1800 do
        colossus.place_player(HOME.x, 400, HOME.z, HOME.yaw)
        coroutine.yield()
        y = i >= 30 and placed.ground(HOME.x, HOME.z, 60)
        if y and y > -20 then break end
    end
    for _ = 1, 30 do
        colossus.place_player(HOME.x, (y or 0) + 0.2, HOME.z, HOME.yaw)
        coroutine.yield()
    end
    local stood = steady(60, 1200)
    death(true)
    if not stood then error("the player does not stand by the pond") end
    wait(600)
end
-- far enough for the chip to stream out, held in the air: the ground there need not come in
local function away()
    death(false)
    for _ = 1, 900 do
        colossus.place_player(-1000, 300, -1000, 0)
        coroutine.yield()
    end
end
local function heights()
    local h = {}
    for i, q in ipairs(POINTS) do h[i] = placed.ground(q[1], q[2], 60) or false end
    return h
end
local function text(h)
    local t = {}
    for i, y in ipairs(h) do t[i] = y and string.format("%.2f", y) or "none" end
    return table.concat(t, " ")
end
-- `n` ticks (or until `stop`) of the ground at the heights `h` and the player on it.
local function hold(what, h, n, stop)
    local p0 = player()
    local none, moved, worst, fell, ticks = 0, 0, 0, 0, 0
    for _ = 1, n do
        coroutine.yield()
        ticks = ticks + 1
        local now = heights()
        for i, y in ipairs(now) do
            if not y then none = none + 1
            elseif h[i] then
                local d = math.abs(y - h[i])
                worst = math.max(worst, d)
                if d > 0.02 then moved = moved + 1 end
            end
        end
        local p = player()
        fell = math.max(fell, p and math.abs(p.y - p0.y) or 999)
        if stop and stop() then break end
    end
    local p = player()
    check(what .. ": the ground stays", none == 0 and moved == 0, string.format("%d ticks, %d places: without ground %d "
        .. "times, at another height %d times (at most %.3f off); now %s", ticks, #h, none, moved, worst,
        text(heights())))
    check(what .. ": and he stands on it", fell < 0.3 and p and p.hp > 0 and p.mode == "DEFAULT", string.format(
        "his height moved at most %.3f; %s, hp %.0f", fell, p and p.mode or "gone", p and p.hp or 0))
end
local function things()
    local n = { ball = 0, water = 0, EPISODE_LOUNGER = 0, EPISODE_UMBRELLA = 0 }
    local at = {}
    for _, b in ipairs(ball.list()) do if b.mod == "beach_episode" then n.ball = n.ball + 1 end end
    for _, b in ipairs(water.list()) do if b.name == "pond" then n.water = n.water + 1 end end
    for _, o in ipairs((placed.near(-318, 34, 25))) do
        local name = tostring(o.object or o.name or o.id)
        for k in pairs(n) do
            if name:find(k, 1, true) then
                n[k] = n[k] + 1
                at[k] = o.y
            end
        end
    end
    return n, at
end
-- The lounger's id: another one once the mod has reloaded and placed its own again.
local function lounger()
    for _, o in ipairs((placed.near(-318, 34, 25))) do
        if tostring(o.object or o.name or o.id):find("EPISODE_LOUNGER", 1, true) then return tostring(o.id) end
    end
end
local first -- the lounger's and the umbrella's heights the first time
local function stands(what, pond, props)
    local n, at = things()
    local w = pond and 1 or 0
    local p = props and 1 or 0
    local ok = n.ball == w and n.water == w and n.EPISODE_LOUNGER == p and n.EPISODE_UMBRELLA == p
    local off = 0
    if props and ok then
        first = first or at
        for k, y in pairs(at) do off = math.max(off, math.abs(y - first[k])) end
    end
    check(what .. ": its pieces", ok and off < 0.02, string.format("ball %d, water %d, lounger %d at %s, umbrella %d at "
        .. "%s", n.ball, n.water, n.EPISODE_LOUNGER, tostring(at.EPISODE_LOUNGER), n.EPISODE_UMBRELLA,
        tostring(at.EPISODE_UMBRELLA)))
end
local function untilEnabled(on, h, what)
    say("WAIT for beach_episode %s at tick %d", on and "on" or "off", tick)
    local function there() return (mod.enabled("beach_episode") and true or false) == on end
    hold(what .. " (waiting)", h, 8000, there)
    check(what .. ": the Mods page did it", there(), "at tick " .. tick)
end

local RUN = {}
function RUN.reload()
    local h = heights()
    stands("by the pond", true, true)
    for i = 1, 8 do
        local old = lounger()
        json.save("touch" .. i .. ".json", { at = tick })
        hold("reload " .. i, h, 3000, function() return (lounger() or old) ~= old end)
        check("reload " .. i .. ": it came", (lounger() or old) ~= old, "the lounger was " .. tostring(old) .. ", is "
            .. tostring(lounger()))
        hold("after reload " .. i, h, 120)
        stands("reload " .. i, true, true)
    end
    away()
    goHome()
    hold("back", h, 60)
    stands("back", true, true)
end
function RUN.menu()
    local dug = heights()
    stands("by the pond", true, true)
    untilEnabled(false, dug, "turned off")
    hold("turned off", dug, 300)
    stands("turned off", false, false)
    away()
    goHome()
    local plain = heights()
    check("off, away and back: the game's own ground", plain[2] and dug[2] and plain[2] > dug[2] + 1,
        "dug " .. text(dug) .. "; now " .. text(plain))
    stands("off, away and back", false, false)
    untilEnabled(true, plain, "turned on")
    hold("turned on", plain, 300)
    away()
    goHome()
    hold("on, away and back", dug, 60)
    stands("on, away and back", true, true)
    untilEnabled(false, dug, "off again")
    untilEnabled(true, dug, "on again")
    hold("on again", dug, 600)
    stands("on again", true, true)
end
function RUN.refused()
    local h = heights()
    wait(1300) -- past two more tries of its own
    stands("refused", false, true)
    check("refused: the rope", (game.call.SCRGetFirstObj(struct.address(cell.gcGlobalVar, "bossGroup")) or 0) ~= 0,
        "a colossus is up")
    hold("refused", h, 60)
    terrain.restore()
    wait(700)
    first = nil
    away()
    goHome()
    stands("given back", true, true)
end
function RUN.handover()
    local h = heights()
    local c = terrain.chips()[1]
    check("handover: this mod's chip stands", c and c.collision and h[2] and h[2] < -8, text(h))
    stands("handover, this mod's", false, true)
    terrain.restore()
    hold("given back in place", h, 900) -- past beach_episode's next try
    stands("given back in place", false, true) -- its pond waits for its own piece
    away()
    goHome()
    hold("handed over", h, 60)
    stands("handed over", true, true)
end
function RUN.retry()
    json.save("break.json", { at = tick })
    for _ = 1, 3000 do
        if not lounger() then break end
        coroutine.yield()
    end
    wait(200)
    local n = things()
    check("retry: refused at first", n.EPISODE_LOUNGER + n.EPISODE_UMBRELLA == 0, "neither stands")
    wait(1500)
    stands("retry", true, true)
end

local function main()
    steady(120)
    wait(120)
    steady(120)
    goHome()
    say("RUN %s from tick %d", plan.run, tick)
    RUN[plan.run]()
    say("STAGE done tick=%d fails=%d", tick, fails)
end
local co = coroutine.create(main)
local taken = false
mod.on_tick(function()
    tick = tick + 1
    if (plan.run == "refused" or plan.run == "handover") and not taken then
        -- as soon as there is a map; beach_episode waits for play
        local near = plan.run == "handover"
        taken = pcall(terrain.replace, { x = CHIP.x, z = CHIP.z, group = "beach_episode/pond",
            model = near and "nmo/episode_pond_l0.nmo" or "nmo/episode_pond_l1.nmo", layers = { near and 0 or 1 },
            collision = near and "EPISODE_POND" or nil })
    end
    if coroutine.status(co) ~= "suspended" then return end
    local ok, err = coroutine.resume(co)
    if not ok then say("STAGE failed: %s", tostring(err)) end
end)
