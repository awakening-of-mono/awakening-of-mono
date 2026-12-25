-- The Beach Episode shadow probe: views of the lounger, the umbrella
-- and the ball for a frame capture, their shadows beside Wander's in the same light. Run with a renderer
-- (AOM_HIDDEN_WINDOW, never AOM_HEADLESS) and AOM_SHOT_FRAMES; each view is logged with the tick it starts at.
-- data/plan.json: { "views": [ { "name", "at": [x, z], "yaw", "hold", "walk"?, "shadow"?: false, "off_at"?: tick,
-- "near_ball"?: dx, "aim"?: degrees, "push"?: [ { "at", "x", "z" } ], "turns"?: [ { "at", "ticks", "rx"?, "ry"? } ] } ] }.
-- `aim` turns the camera with the right stick until it stands on that side of him (0: north of him, 90: east), so he
-- and what lies beyond him from there are in view.
-- `shadow` false turns the game's shadow switch (getShadowDispFlag's cell) off for the view, `off_at` at that tick of
-- the hold (the same still view with and without the shadows, for a frame difference); `debug_at` turns the game's
-- shadow debug view on at that tick (getShadowDebug's cell: shadowDisp draws the volumes themselves over the frame,
-- layer 3), off at the view's end; `near_ball` stands him
-- dx east of the ball (at most at the bank); `push` pushes the ball (ball.push) at a tick of the hold; `turns` hold
-- the right stick. The ball's place is logged every 30 ticks of a view.
-- Test aids: colossus.place_player (to each view), playerEnableDeath 0 while a teleport holds him, ball.push.
local tick = 0
local plan = json.load("plan.json") or {}
local BALL = "beach_episode/ball"
local BANK_X = -314.0

local function say(fmt, ...)
    log.info(string.format("[beach-shadow] " .. fmt, ...))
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
local function shadows(on) mem.write_u32(mem.cell_info("shadowDispFlag").address, on and 1 or 0) end
local function steadyPlay(n)
    local steady = 0
    while steady < n do
        local p = pl()
        local playing = u32("vschedGameTimeExec") == 1 and u32("__gameMode") & 1 == 0
        steady = (playing and p and p.mode == "DEFAULT" and p.hp > 0) and steady + 1 or 0
        coroutine.yield()
    end
end
local function goTo(x, z, yaw)
    death(false)
    local y
    for i = 1, 1800 do
        colossus.place_player(x, 400, z, yaw)
        coroutine.yield()
        y = i >= 30 and placed.ground(x, z, 60)
        if y and y > -20 then break end
    end
    for _ = 1, 30 do
        colossus.place_player(x, (y or 0) + 0.2, z, yaw)
        coroutine.yield()
    end
    return y
end
-- The camera's side of him: degrees from +z toward +x.
local function camAz()
    local c, p = cell.gcGlobalVar.cameraPos, pl()
    return math.deg(math.atan(c[0] - p.x, c[2] - p.z))
end
local function aim(want)
    local a0 = camAz()
    colossus.sticks { rx = 1, ticks = 8 }
    wait(8)
    local sign = ((camAz() - a0 + 540) % 360 - 180) >= 0 and 1 or -1
    for i = 1, 400 do
        local e = (want - camAz() + 540) % 360 - 180
        if math.abs(e) < 4 then
            colossus.sticks { ticks = 1 }
            return i, e
        end
        colossus.sticks { rx = sign * (e > 0 and 1 or -1) * math.max(0.35, math.min(1, math.abs(e) / 25)), ticks = 1 }
        coroutine.yield()
    end
    colossus.sticks { ticks = 1 }
    return nil
end
local function ballLine(v, i)
    local b = ball.state(BALL)
    if b then
        say("ball %s %d: at (%.2f, %.2f, %.2f), speed (%.2f, %.2f, %.2f), in water %s", v.name, i, b.x, b.y, b.z,
            b.vx or 0, b.vy or 0, b.vz or 0, tostring(b.in_water))
    end
end

local function view(v)
    local x, z = v.at[1], v.at[2]
    if v.near_ball then
        local b = ball.state(BALL)
        if b then x, z = math.max(b.x + v.near_ball, BANK_X), b.z end
    end
    local yr = math.rad(v.yaw)
    goTo(x, z, v.yaw)
    steadyPlay(30)
    death(true)
    if (v.walk or 0) > 0 then
        -- toward the view's heading, camera-relative, so the camera comes round behind him
        local c, q = cell.gcGlobalVar.cameraPos, pl()
        local fx, fz = q.x - c[0], q.z - c[2]
        local fl = math.max(0.001, math.sqrt(fx * fx + fz * fz))
        fx, fz = fx / fl, fz / fl
        local hx, hz = math.sin(yr), math.cos(yr)
        local fwd, side = hx * fx + hz * fz, hx * fz - hz * fx
        local m = math.max(0.001, math.abs(fwd), math.abs(side)) / 0.5
        colossus.sticks { lx = side / m, ly = -fwd / m, ticks = v.walk }
        wait(v.walk)
        colossus.sticks { ticks = 1 }
    end
    if v.aim then
        local n, e = aim(v.aim)
        say("aim %s: the camera at %.0f degrees of him after %s ticks", v.name, camAz(), tostring(n))
    end
    shadows(v.shadow ~= false)
    wait(60)
    local p = pl()
    local cam = cell.gcGlobalVar.cameraPos
    say("VIEW %s from tick %d: the player at (%.2f, %.2f, %.2f) facing (%.2f, %.2f), the camera at (%.2f, %.2f, %.2f); "
        .. "shadow switch %d", v.name, tick, p.x, p.y, p.z, math.sin(yr), math.cos(yr), cam[0], cam[1], cam[2],
        u32("shadowDispFlag"))
    for i = 1, v.hold do
        if v.debug_at == i then
            mem.write_u32(mem.cell_info("shadowDebug").address, 1)
            say("debug %s %d: the shadow volumes drawn (%d)", v.name, i, u32("shadowDebug"))
        end
        if v.off_at == i then
            shadows(false)
            say("switch %s %d: the shadow switch off (%d)", v.name, i, u32("shadowDispFlag"))
        end
        for _, q in ipairs(v.push or {}) do
            if q.at == i then
                ball.push(BALL, q.x, 0, q.z)
                say("push %s %d: (%.1f, %.1f)", v.name, i, q.x, q.z)
            end
        end
        local t
        for _, tt in ipairs(v.turns or {}) do
            if i >= tt.at and i < tt.at + tt.ticks then t = tt end
        end
        if v.turns then colossus.sticks { rx = t and t.rx or 0, ry = t and t.ry or 0, ticks = 1 } end
        if i % 30 == 0 then
            ballLine(v, i)
            if v.turns then
                local c = cell.gcGlobalVar.cameraPos
                say("cam %s %d: (%.2f, %.2f, %.2f)", v.name, i, c[0], c[1], c[2])
            end
        end
        coroutine.yield()
    end
    colossus.sticks { ticks = 1 }
    shadows(true)
    mem.write_u32(mem.cell_info("shadowDebug").address, 0)
    say("VIEW %s end tick %d", v.name, tick)
end

local function main()
    local p0
    repeat
        steadyPlay(120)
        p0 = pl()
    until ((p0.x + 300) ^ 2 + (p0.z + 278) ^ 2) < 400 ^ 2
    say("STAGE in-play tick=%d", tick)
    goTo(-309.0, 31.0, 270)
    for _ = 1, 1800 do
        if ball.state(BALL) then break end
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
