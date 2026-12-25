-- The Beach Episode look probe: still views of the example for a frame capture.
-- Run with a renderer (AOM_HIDDEN_WINDOW, never AOM_HEADLESS) and AOM_SHOT_FRAMES; each view is held for its
-- `hold` ticks, long enough for a shot every 100 frames to land in it, and logged with the tick it starts at.
-- data/plan.json: { "views": [ { "name", "at": [x, z], "yaw", "hold", "walk"?, "swim"?: [x, z], "from"?: [x, z],
-- "top"?, "turns"?: [ { "at", "ticks", "rx"?, "ry"?, "lx"?, "ly"? } ] } ] }. `top`: the ground is looked for under it
-- (under a tree's branches; default 60).
-- A view walks `walk` ticks toward its yaw first, so the camera comes round behind him; a swim view starts on dry
-- ground at `from`, drops him into the pond at `at` and swims toward `swim`, logging his mode, the water's answer and the camera's height over the
-- surface each tick. `turns` hold the right stick (the camera turning) and, with lx/ly, the left one (he walks or swims
-- and the camera follows) from tick `at` of the hold for `ticks`; the camera is logged every 30 ticks of a hold.
-- Test aids: colossus.place_player (to each view), playerEnableDeath 0 while a teleport holds him.
local tick = 0
local plan = json.load("plan.json") or {}
local POND = json.load("pond.json") -- the pond as approved, not read from the mod
POND.x0, POND.x1, POND.z0, POND.z1 = math.huge, -math.huge, math.huge, -math.huge
for _, p in ipairs(POND.outline) do
    POND.x0, POND.x1 = math.min(POND.x0, p[1]), math.max(POND.x1, p[1])
    POND.z0, POND.z1 = math.min(POND.z0, p[2]), math.max(POND.z1, p[2])
end

local function say(fmt, ...)
    log.info(string.format("[beach-look] " .. fmt, ...))
end
local function wait(n)
    for _ = 1, n do coroutine.yield() end
end
local function pl()
    local ok, x, y, z, yaw, hp, grip, mode = pcall(colossus.player)
    if not ok then return nil end
    return { x = x, y = y, z = z, yaw = yaw, mode = mode, hp = hp }
end
local function u32(name) return mem.read_u32(mem.cell_info(name).address) end
local function death(on) mem.write_u32(mem.cell_info("playerEnableDeath").address, on and 1 or 0) end
local function steadyPlay(n)
    local steady = 0
    while steady < n do
        local p = pl()
        local playing = u32("vschedGameTimeExec") == 1 and u32("__gameMode") & 1 == 0
        steady = (playing and p and p.mode == "DEFAULT" and p.hp > 0) and steady + 1 or 0
        coroutine.yield()
    end
end
local function goTo(x, z, yaw, y0, top)
    death(false)
    local y
    for i = 1, 1800 do
        colossus.place_player(x, y0 or 400, z, yaw)
        coroutine.yield()
        y = i >= 30 and placed.ground(x, z, top or 60)
        if y and y > -20 then break end
    end
    for _ = 1, 30 do
        colossus.place_player(x, (y0 or (y or 0) + 0.2), z, yaw)
        coroutine.yield()
    end
    return y
end
-- The stick toward a world heading, camera-relative.
local function stickHeading(wx, wz, ticks, scale, turn)
    local cam = cell.gcGlobalVar.cameraPos
    local p = pl()
    local fx, fz = p.x - cam[0], p.z - cam[2]
    local fl = math.max(0.001, math.sqrt(fx * fx + fz * fz))
    fx, fz = fx / fl, fz / fl
    local fwd = wx * fx + wz * fz
    local side = wx * fz - wz * fx
    local m = math.max(0.001, math.abs(fwd), math.abs(side)) / (scale or 1)
    colossus.sticks { lx = side / m, ly = -fwd / m, rx = turn and turn.rx or 0, ry = turn and turn.ry or 0,
        ticks = ticks }
end
-- The turn of v.turns active at tick i of a hold, or nil.
local function turnAt(v, i)
    for _, t in ipairs(v.turns or {}) do
        if i >= t.at and i < t.at + t.ticks then return t end
    end
    return nil
end
local function camLine(v, i)
    local cam = cell.gcGlobalVar.cameraPos
    local p = pl()
    local t = turnAt(v, i)
    say("cam %s %d: the camera at (%.2f, %.2f, %.2f), %.2f over the surface; the player at (%.2f, %.2f, %.2f) %s; "
        .. "sticks %s", v.name, i, cam[0], cam[1], cam[2], cam[1] - POND.y, p.x, p.y, p.z, p.mode,
        t and string.format("r %.1f,%.1f l %.1f,%.1f", t.rx or 0, t.ry or 0, t.lx or 0, t.ly or 0) or "none")
end

local function view(v)
    local yr = math.rad(v.yaw)
    local hx, hz = math.sin(yr), math.cos(yr)
    if v.swim then
        -- from dry ground beside the pond (a place in the water is never the steady standing play waits for)
        goTo(v.from[1], v.from[2], v.yaw)
        steadyPlay(30)
        for _ = 1, 10 do
            colossus.place_player(v.at[1], POND.y + 1.0, v.at[2], v.yaw)
            coroutine.yield()
        end
        death(true)
        local trace, last, toggles, flips, lastIn = {}, nil, 0, 0, nil
        say("VIEW %s from tick %d: swimming from (%.2f, %.2f) toward (%.2f, %.2f)", v.name, tick, v.at[1], v.at[2],
            v.swim[1], v.swim[2])
        for i = 1, v.hold do
            local p = pl()
            local dx, dz = v.swim[1] - p.x, v.swim[2] - p.z
            local dl = math.sqrt(dx * dx + dz * dz)
            local t = turnAt(v, i)
            if t and (t.lx or t.ly) then
                colossus.sticks { lx = t.lx or 0, ly = t.ly or 0, rx = t.rx or 0, ry = t.ry or 0, ticks = 1 }
            elseif i > 60 and dl > 1.0 and i < v.hold - 240 then
                stickHeading(dx / dl, dz / dl, 2, 0.6, t)
            else
                colossus.sticks { rx = t and t.rx or 0, ry = t and t.ry or 0, ticks = 1 }
            end
            if i % 30 == 0 and v.turns then camLine(v, i) end
            local w = water.state()
            local cam = cell.gcGlobalVar.cameraPos
            local key = p.mode
            if key ~= last then
                if last and (last:find("SWIM") ~= nil) ~= (key:find("SWIM") ~= nil) then toggles = toggles + 1 end
                trace[#trace + 1] = string.format("%d:%s(%.2f,%.2f,%.2f)", i, p.mode, p.x, p.y, p.z)
                last = key
            end
            if lastIn ~= nil and lastIn ~= w.in_water then flips = flips + 1 end
            lastIn = w.in_water
            if i % 30 == 0 then
                say("swim %s %d: %s at (%.2f, %.2f, %.2f), in water %s, surface %s, depth %s, intrusion %s, body %s; "
                    .. "the camera at (%.2f, %.2f, %.2f), %.2f over the surface", v.name, i, p.mode, p.x, p.y, p.z,
                    tostring(w.in_water), tostring(w.surface), tostring(w.depth), tostring(w.intrusion),
                    tostring(w.body), cam[0], cam[1], cam[2], cam[1] - POND.y)
            end
            coroutine.yield()
        end
        say("VIEW %s end tick %d: swim/not-swim changes %d, in-water flips %d; modes %s", v.name, tick, toggles, flips,
            table.concat(trace, " "))
        colossus.sticks { ticks = 1 }
        return
    end
    goTo(v.at[1], v.at[2], v.yaw, nil, v.top)
    steadyPlay(30)
    death(true)
    if (v.walk or 0) > 0 then
        stickHeading(hx, hz, v.walk, 0.5)
        wait(v.walk)
        colossus.sticks { ticks = 1 }
    end
    wait(60)
    local p = pl()
    local cam = cell.gcGlobalVar.cameraPos
    say("VIEW %s from tick %d: the player at (%.2f, %.2f, %.2f) yaw %.0f, the camera at (%.2f, %.2f, %.2f)", v.name, tick,
        p.x, p.y, p.z, v.yaw, cam[0], cam[1], cam[2])
    local b = ball.state("beach_episode/ball")
    if b then say("VIEW %s: the ball at (%.2f, %.2f, %.2f)", v.name, b.x, b.y, b.z) end
    for i = 1, v.hold do
        local t = turnAt(v, i)
        if v.turns then
            colossus.sticks { lx = t and t.lx or 0, ly = t and t.ly or 0, rx = t and t.rx or 0, ry = t and t.ry or 0,
                ticks = 1 }
            if i % 30 == 0 then camLine(v, i) end
        end
        coroutine.yield()
    end
    colossus.sticks { ticks = 1 }
    say("VIEW %s end tick %d", v.name, tick)
end

local function main()
    local p0
    repeat
        steadyPlay(120)
        p0 = pl()
    until ((p0.x + 300) ^ 2 + (p0.z + 278) ^ 2) < 400 ^ 2
    say("STAGE in-play tick=%d", tick)
    goTo(POND.x1 + 4, POND.z, 270)
    -- until the pond's water and ball are up (beach_episode adds them once the dug chip stands)
    for _ = 1, 1800 do
        if ball.state("beach_episode/ball") then break end
        coroutine.yield()
    end
    wait(120)
    for _, v in ipairs(plan.views or {}) do view(v) end
    say("STAGE done tick=%d", tick)
end

local co = coroutine.create(main)
mod.on_tick(function()
    tick = tick + 1
    if coroutine.status(co) ~= "suspended" then return end
    local ok, err = coroutine.resume(co)
    if not ok then say("STAGE failed: %s", tostring(err)) end
end)
