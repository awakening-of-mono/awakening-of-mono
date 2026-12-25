-- A smoke run of the example mods_examples/beach_ball, enabled beside it,
-- headless from a New Game: the player is taken to the shrine cliff's plateau; the example brings up its ball and its
-- pool; the ball rests on the ground at its place; the player runs into it and it rolls away; out of the example's
-- range the ball and the pool go; back in range the ball comes back where it was left.
-- Test aids: colossus.place_player (to the north plain, the plateau, and out of range), playerEnableDeath 0.
local tick, fails = 0, 0
local AT = { x = -86.0, z = -244.0 }  -- the example's BALL.at
local NAME = "beach_ball/beach_ball"

local function say(fmt, ...)
    log.info(string.format("[ball-smoke] " .. fmt, ...))
end
local function wait(n)
    for _ = 1, n do coroutine.yield() end
end
local function check(label, ok, detail)
    if not ok then fails = fails + 1 end
    say("%s: %s%s", label, ok and "PASS" or "FAIL", detail and (" (" .. detail .. ")") or "")
end
local function pl()
    local ok, x, y, z, yaw, hp, grip, mode = pcall(colossus.player)
    if not ok then return nil end
    return { x = x, y = y, z = z, yaw = yaw, mode = mode, hp = hp }
end
local function u32(name) return mem.read_u32(mem.cell_info(name).address) end
local function steadyPlay(n)
    local steady = 0
    while steady < n do
        local p = pl()
        local playing = u32("vschedGameTimeExec") == 1 and u32("__gameMode") & 1 == 0
        steady = (playing and p and p.hp > 0 and p.mode == "DEFAULT") and steady + 1 or 0
        coroutine.yield()
    end
end
local function goTo(x, z, yaw, maxTicks, minY)
    for i = 1, maxTicks or 900 do
        colossus.place_player(x, 400, z, yaw)
        coroutine.yield()
        local y = i >= 30 and placed.ground(x, z, 60)
        if y and y > (minY or -1e9) then
            for _ = 1, 30 do
                colossus.place_player(x, 400, z, yaw)
                coroutine.yield()
            end
            y = placed.ground(x, z, 60) or y
            colossus.place_player(x, y + 0.2, z, yaw)
            return y
        end
    end
    return nil
end
local function toPlateau(x, z, yaw)
    goTo(-287, -190, 0, 3600, -20)
    steadyPlay(90)
    return goTo(x, z, yaw, 3600, -5)
end
local function pool()
    for _, b in ipairs(water.list()) do
        if b.mod == "beach_ball" and b.name == "pool" then return b end
    end
end
local function fmt(s) return s and string.format("(%.3f, %.3f, %.3f)", s.x, s.y, s.z) or "-" end

local stickSense = 1
local function stickToward(x, z, ticks)
    local cam = cell.gcGlobalVar.cameraPos
    local p = pl()
    local fx, fz = p.x - cam[0], p.z - cam[2]
    local fl = math.max(0.001, math.sqrt(fx * fx + fz * fz))
    fx, fz = fx / fl, fz / fl
    local dx, dz = x - p.x, z - p.z
    local fwd = dx * fx + dz * fz
    local side = (dx * fz - dz * fx) * stickSense
    local m = math.max(0.001, math.abs(fwd), math.abs(side))
    colossus.sticks { lx = side / m, ly = -fwd / m, ticks = ticks }
end

local function main()
    local p0
    repeat
        steadyPlay(120)
        p0 = pl()
    until ((p0.x + 300) ^ 2 + (p0.z + 278) ^ 2) < 400 ^ 2
    say("STAGE in-play tick=%d", tick)
    mem.write_u32(mem.cell_info("playerEnableDeath").address, 0)
    check("out of range at the start, no ball", ball.state(NAME) == nil and pool() == nil)
    -- to the plateau, 4 east of the ball
    toPlateau(AT.x + 4, AT.z, 270)
    steadyPlay(30)
    local s
    for _ = 1, 900 do
        coroutine.yield()
        s = ball.state(NAME)
        if s and s.drawn then break end
    end
    local pb = pool()
    check("in range: the ball is up and drawn", s ~= nil and s.drawn, s and string.format("at %s, object %s, held %s",
        fmt(s), tostring(s.object), tostring(s.held)) or "no ball")
    check("and the pool", pb ~= nil, pb and string.format("surface %.3f, its model %s", pb.y, tostring(pb.surface))
        or "no pool")
    for _ = 1, 600 do
        coroutine.yield()
        s = ball.state(NAME)
        if s and s.asleep then break end
    end
    local gy = placed.ground(s.x, s.z, s.y + 2) or -99
    check("it rests on the ground at its place", s.asleep and math.abs(s.y - 0.6 - gy) < 0.03 and
        math.sqrt((s.x - AT.x) ^ 2 + (s.z - AT.z) ^ 2) < 1.5,
        string.format("at %s, %.3f over the ground, %.2f from its place", fmt(s), s.y - gy,
            math.sqrt((s.x - AT.x) ^ 2 + (s.z - AT.z) ^ 2)))
    -- a run at it from the east, westward (away from the cliff)
    local p = pl()
    local b0 = s
    for i = 1, 150 do
        stickToward(b0.x - 8, b0.z, 2)
        coroutine.yield()
        if i == 20 then
            local q = pl()
            if math.sqrt((q.x - b0.x + 8) ^ 2 + (q.z - b0.z) ^ 2) > math.sqrt((p.x - b0.x + 8) ^ 2 + (p.z - b0.z) ^ 2) then
                stickSense = -stickSense
            end
        end
    end
    colossus.sticks { ticks = 1 }
    s = ball.state(NAME)
    check("the player runs into it and it rolls", s.pushes >= 1 and math.sqrt((s.x - b0.x) ^ 2 + (s.z - b0.z) ^ 2) > 1,
        string.format("pushes %d, now at %s, %.2f from where it rested", s.pushes, fmt(s),
            math.sqrt((s.x - b0.x) ^ 2 + (s.z - b0.z) ^ 2)))
    for _ = 1, 900 do
        coroutine.yield()
        s = ball.state(NAME)
        if s.asleep then break end
    end
    local left = s
    say("the ball rests again at %s", fmt(left))
    -- out of range (the example lets them go past 220): held over the plain north of the shrine
    for _ = 1, 60 do
        colossus.place_player(-320, 400, -20, 0)
        coroutine.yield()
    end
    check("out of range the ball and the pool go", ball.state(NAME) == nil and pool() == nil)
    toPlateau(AT.x + 4, AT.z, 270)
    steadyPlay(30)
    for _ = 1, 900 do
        coroutine.yield()
        s = ball.state(NAME)
        if s and s.drawn then break end
    end
    check("back in range the ball comes back where it was left", s ~= nil and
        math.sqrt((s.x - left.x) ^ 2 + (s.z - left.z) ^ 2) < 0.05,
        s and string.format("at %s (left at %s)", fmt(s), fmt(left)) or "no ball")
    say("STAGE done tick=%d fails=%d", tick, fails)
end

local co = coroutine.create(main)
mod.on_tick(function()
    tick = tick + 1
    if coroutine.status(co) ~= "suspended" then return end
    local ok, err = coroutine.resume(co)
    if not ok then say("STAGE failed: %s", tostring(err)) end
end)
