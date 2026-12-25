-- The sky probe: proves a look's sky and lightning and weather.lightning
-- against the game's own state, headless. Run from a New Game. At the shrine (no warp): the dome hidden and back, Malus's
-- dark dome added and taken away, the lightning on (its fog flashes counted) and off, one weather.lightning pass, an
-- ambient zone entered and left, and two cutscene steps. With --warp malus (the warp landing before the probe's
-- check at in-play + 900 ticks): Malus's own dark dome and lightning switched off by a look and back on reset.
local tick = 0

local function say(fmt, ...)
    log.info(string.format("[sky-probe] " .. fmt, ...))
end
local function wait(n)
    for _ = 1, n do coroutine.yield() end
end
local function player()
    local ok, x, y, z, yaw, hp, grip, mode = pcall(colossus.player)
    if not ok then return nil end
    return { x = x, y = y, z = z, mode = mode, hp = hp }
end
local function u32(name) return mem.read_u32(mem.cell_info(name).address) end
local function steadyPlay(n, anyMode)
    local steady = 0
    while steady < n do
        local p = player()
        local playing = u32("vschedGameTimeExec") == 1 and u32("__gameMode") & 1 == 0
        steady = (playing and p and (anyMode or p.mode == "DEFAULT") and p.hp > 0) and steady + 1 or 0
        coroutine.yield()
    end
end
local function goTo(x, z, maxTicks)
    for i = 1, maxTicks or 900 do
        colossus.place_player(x, 400, z, 0)
        coroutine.yield()
        if i >= 30 and colossus.terrain(0, x, z) then
            for _ = 1, 60 do
                colossus.place_player(x, 400, z, 0)
                coroutine.yield()
            end
            local y = colossus.terrain(0, x, z)
            if y then
                colossus.place_player(x, y + 1.5, z, 0)
                return y
            end
        end
    end
    return nil
end

local fails = 0
local function check(label, ok, detail)
    if not ok then fails = fails + 1 end
    say("%s: %s%s", label, ok and "PASS" or "FAIL", detail and (" (" .. detail .. ")") or "")
end

local function objs(w)
    local parts = {}
    for _, o in ipairs(w.objects) do
        parts[#parts + 1] = string.format("%s/%s/%s@(%.0f,%.0f,%.0f)", o.name, o.by, o.state, o.x, o.y, o.z)
    end
    return table.concat(parts, " ")
end
local function report(label)
    local w = weather.get()
    say("%s: sky %s layer %s lightning %s passes %d | %s", label, w.sky, w.layer, tostring(w.lightning), w.passes,
        objs(w))
    return w
end
local function find(w, name, by)
    for _, o in ipairs(w.objects) do
        if o.name == name and o.by == by then return o end
    end
    return nil
end

-- Fog flashes over n ticks: a tick whose drawn fog (colour sum, near) leaves the settled value counts as a flash's
-- start. The settled value is the most common one seen.
local function fogKey()
    local f = ambient.get().fog
    return f.color[1] + f.color[2] + f.color[3], f.near
end
local function flashes(n, label)
    local seen, base = {}, nil
    local samples = {}
    for i = 1, n do
        local c, near = fogKey()
        samples[i] = { c, near }
        local k = string.format("%d/%.2f", c, near)
        seen[k] = (seen[k] or 0) + 1
        coroutine.yield()
    end
    local best = 0
    for k, v in pairs(seen) do
        if v > best then best, base = v, k end
    end
    local bc, bn = base:match("([^/]+)/(.+)")
    bc, bn = tonumber(bc), tonumber(bn)
    local count, inFlash, first, peak = 0, false, nil, 0
    for i, s in ipairs(samples) do
        local d = math.abs(s[1] - bc)
        local off = d > 6 or math.abs(s[2] - bn) > 0.5
        if off and not inFlash then
            count = count + 1
            first = first or i
        end
        if d > peak then peak = d end
        inFlash = off
    end
    say("%s: %d flashes in %d ticks (settled fog sum %d near %.2f, largest colour step %d, first at +%s)", label, count,
        n, bc, bn, peak, tostring(first))
    return count
end

-- Ticks (up to n) until weather.get lists `name` by the mod; the count, or nil.
local function untilMod(name, n)
    for i = 0, n do
        if find(weather.get(), name, "mod") then return i end
        coroutine.yield()
    end
    return nil
end

local FIELD_X, FIELD_Z = 150, -294 -- open ground east of the shrine (area 44)

local function shrinePart(p0)
    assert(goTo(FIELD_X, FIELD_Z, 3600), "no ground at the field spot")
    steadyPlay(60)
    wait(300)
    say("at the field: area %s, fog volumes %d", ambient.get().square, ambient.get().fog_volumes)
    local w0 = report("game")
    local sky0 = find(w0, "SKY_X", "game")
    check("the game's dome stands", sky0 ~= nil and sky0.state == "on" and w0.sky == "world")

    ambient.set { sky = "none", blend = 0 }
    wait(30)
    local w = report("sky none")
    local s = find(w, "SKY_X", "game")
    check("sky none: the dome is hidden", s ~= nil and s.state == "hidden" and w.layer == "mod")
    local near = placed.near(sky0.x, sky0.z, 50)
    local resident = false
    for _, o in ipairs(near) do
        if o.object == "SKY" and o.resident then resident = true end
    end
    check("sky none: no SKY row resident (placed.near)", not resident)

    ambient.set { sky = "malus", blend = 0 }
    wait(120)
    w = report("sky malus")
    local d = find(w, "EVIS_SKY", "mod")
    s = find(w, "SKY_X", "game")
    check("sky malus: the world's dome is back", s ~= nil and s.state == "on")
    check("sky malus: the dark dome stands at the world dome's place", d ~= nil and s ~= nil and
        math.abs(d.x - s.x) < 1 and math.abs(d.z - s.z) < 1, d and string.format("(%.1f, %.1f)", d.x, d.z) or "none")

    ambient.reset(0)
    wait(60)
    w = report("reset")
    check("reset: no mod object, sky world, layer game", find(w, "EVIS_SKY", "mod") == nil and w.sky == "world" and
        w.layer == "game" and find(w, "SKY_X", "game") ~= nil)

    local quiet = flashes(600, "the game's fog, no lightning")
    ambient.set { lightning = true, blend = 0 }
    say("lightning on: made after %s ticks", tostring(untilMod("SANCTUARY_ENV2", 600)))
    wait(30)
    say("lightning on: fog volumes %d", ambient.get().fog_volumes)
    w = report("lightning on")
    check("lightning on: the storm's flashes and bolt stand", find(w, "SANCTUARY_ENV", "mod") ~= nil and
        find(w, "SANCTUARY_ENV2", "mod") ~= nil and w.lightning)
    local lit = flashes(2400, "lightning on")
    check("lightning on: the fog flashes", lit > 0 and quiet == 0, string.format("%d against %d", lit, quiet))
    ambient.reset(0)
    wait(30)
    w = report("lightning reset")
    check("lightning reset: the animations are gone", find(w, "SANCTUARY_ENV", "mod") == nil and
        find(w, "SANCTUARY_ENV2", "mod") == nil and not w.lightning)
    local after = flashes(600, "after the reset")
    check("lightning reset: no flash after", after == 0)

    local passes0 = w.passes
    weather.lightning()
    say("weather.lightning: made after %s ticks", tostring(untilMod("SANCTUARY_ENV2", 600)))
    local t0 = tick
    w = report("weather.lightning")
    check("weather.lightning: one pass plays", find(w, "SANCTUARY_ENV2", "mod") ~= nil)
    local once = 0
    while weather.get().passes == passes0 and tick - t0 < 9000 do
        once = once + flashes(60, "once") -- in short windows, so each is logged
    end
    w = report("weather.lightning over")
    check("weather.lightning: ended by itself, flashed", w.passes == passes0 + 1 and
        find(w, "SANCTUARY_ENV2", "mod") == nil and once > 0, string.format("%d ticks, %d flashes", tick - t0, once))
    weather.lightning { seconds = 2 }
    untilMod("SANCTUARY_ENV2", 600)
    local t1 = tick
    while weather.get().passes == passes0 + 1 and tick - t1 < 600 do coroutine.yield() end
    check("weather.lightning{seconds = 2}: ended after about 120 ticks", math.abs((tick - t1) - 120) <= 4,
        string.format("%d ticks", tick - t1))

    -- an ambient zone round the player: in force inside, gone outside
    local p = player()
    ambient.zone("storm", { x = p.x, z = p.z, r = 60, sky = "malus", lightning = true, blend = 0 })
    wait(120)
    w = report("in the zone")
    check("zone: entering brings the dark dome and the lightning", find(w, "EVIS_SKY", "mod") ~= nil and
        find(w, "SANCTUARY_ENV2", "mod") ~= nil and w.layer == "mod")
    assert(goTo(p.x + 250, p.z, 3600), "no ground east of the field spot")
    wait(120)
    w = report("out of the zone")
    check("zone: leaving takes them away", find(w, "EVIS_SKY", "mod") == nil and
        find(w, "SANCTUARY_ENV2", "mod") == nil and w.layer == "game")
    ambient.zone("storm", nil)

    -- cutscene steps: the look's sky at once, the lightning step's pass after its stage loads (the step does not wait)
    local over = false
    local passes1 = weather.get().passes
    cutscene.play { name = "sky steps", on_end = function() over = true end,
        { ambient = { sky = "none", blend = 0 } }, { wait = 0.5 }, { lightning = { seconds = 1 } }, { wait = 0.2 } }
    local hidden, lit = false, false
    while not over do
        coroutine.yield()
        local sk = find(weather.get(), "SKY_X", "game")
        if sk and sk.state == "hidden" then hidden = true end
    end
    local t2 = tick
    while weather.get().passes == passes1 and tick - t2 < 600 do
        if find(weather.get(), "SANCTUARY_ENV2", "mod") then lit = true end
        coroutine.yield()
    end
    w = report("after the cutscene")
    check("cutscene steps: the ambient step hid the dome", hidden)
    check("cutscene steps: the lightning step played one", lit and w.passes == passes1 + 1)
    ambient.reset(0)
    wait(60)
    w = report("final reset")
    check("final reset: the game's sky", w.sky == "world" and w.layer == "game" and
        find(w, "SKY_X", "game") ~= nil and #w.objects == 1)
end

local function malusPart()
    steadyPlay(300, true)
    wait(120)
    local w = report("malus, the game's")
    check("malus: the game's dark dome and lightning stand", find(w, "EVIS_SKY", "game") ~= nil and
        find(w, "SANCTUARY_ENV2", "game") ~= nil and w.sky == "malus" and w.lightning)
    local game = flashes(1800, "malus, the game's lightning")
    ambient.set { sky = "world", lightning = false, blend = 0 }
    wait(30)
    w = report("malus, sky world + lightning off")
    local dk, lt, fl = find(w, "EVIS_SKY", "game"), find(w, "SANCTUARY_ENV2", "game"), find(w, "SANCTUARY_ENV", "game")
    check("malus: the look switches the game's three off", dk and dk.state == "off" and lt and lt.state == "off" and
        fl and fl.state == "off" and w.sky == "world" and not w.lightning)
    local off = flashes(1800, "malus, lightning off")
    check("malus: no flash while off, flashes before", off == 0 and game > 0, string.format("%d then %d", game, off))
    ambient.reset(0)
    wait(30)
    w = report("malus, reset")
    dk, lt, fl = find(w, "EVIS_SKY", "game"), find(w, "SANCTUARY_ENV2", "game"), find(w, "SANCTUARY_ENV", "game")
    check("malus: reset switches them on again", dk and dk.state == "on" and lt and lt.state == "on" and
        fl and fl.state == "on" and w.sky == "malus" and w.lightning)
    local back = flashes(1800, "malus, after the reset")
    check("malus: the flashes come back", back > 0)
end

local function main()
    local p0
    repeat
        steadyPlay(120)
        p0 = player()
    until ((p0.x + 300) ^ 2 + (p0.z + 278) ^ 2) < 400 ^ 2
    say("STAGE in-play tick=%d", tick)
    wait(900)
    local p = player()
    if p and ((p.x - p0.x) ^ 2 + (p.z - p0.z) ^ 2) > 150 ^ 2 then
        say("STAGE warped: Malus's part")
        malusPart()
    else
        say("STAGE shrine part")
        shrinePart(p0)
    end
    say("STAGE done tick=%d fails=%d", tick, fails)
end

local co = coroutine.create(main)
mod.on_tick(function()
    tick = tick + 1
    if coroutine.status(co) ~= "suspended" then return end
    local ok, err = coroutine.resume(co)
    if not ok then say("STAGE failed: %s", tostring(err)) end
end)
