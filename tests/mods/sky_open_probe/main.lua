-- The sky open items probe. Headless, no test aid but
-- colossus.place_player (to walk the player far, in steps, as the world streams round them).
-- At the title: weather.get() each tick, which starts the sky service, so AOM_DIAG_SKY traces the opening's rain.
-- After a New Game at the shrine: a mod sky model in place of the world's dome (this mod's groups/block), the dome
-- and the model watched while the player walks far, then the rain round the camera.
-- With --warp malus: the thunder (Malus's EVIS_THUNDER_se rows) counted with his storm on, off and on again.
local tick = 0

local function say(fmt, ...)
    log.info(string.format("[sky-open] " .. fmt, ...))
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
local function playing()
    return u32("vschedGameTimeExec") == 1 and u32("__gameMode") & 1 == 0
end
local function steadyPlay(n, anyMode)
    local steady = 0
    while steady < n do
        local p = player()
        steady = (playing() and p and (anyMode or p.mode == "DEFAULT") and p.hp > 0) and steady + 1 or 0
        weather.get()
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
        parts[#parts + 1] = string.format("%s/%s/%s@(%.1f,%.1f,%.1f)", o.name, o.by, o.state, o.x, o.y, o.z)
    end
    return table.concat(parts, " ")
end
local function report(label)
    local w = weather.get()
    say("%s: sky %s layer %s lightning %s rain %s thunder %d dome moves %d | %s", label, w.sky, w.layer,
        tostring(w.lightning), tostring(w.rain), w.thunder, w.dome_moves, objs(w))
    return w
end
local function find(w, name, by)
    for _, o in ipairs(w.objects) do
        if o.name == name and o.by == by then return o end
    end
    return nil
end

local FIELD_X, FIELD_Z = 150, -294

local function rainPart()
    -- 1. the rain
    ambient.set { rain = true, blend = 0 }
    local on
    for i = 1, 900 do
        if weather.get().rain then on = i break end
        coroutine.yield()
    end
    local w = report("rain on")
    check("rain: the opening's rain stands", on ~= nil, on and string.format("after %d ticks", on) or "never")
    -- the two rain emitters hold the camera: each stays 6.59 from it in x/z (the cut's keys about their middle) and
    -- 19.38 over the player's feet, while the player walks
    local function rainAgainstCamera(label)
        local ws = weather.get()
        local pl = player()
        local n, live, worst = 0, 0, 0
        for _, o in ipairs(ws.objects) do
            if o.name == "OP1_C10_RAIN" and o.by == "mod" then
                n = n + 1
                if o.state == "on" then live = live + 1 end
                local d = math.sqrt((o.x - ws.camera[1]) ^ 2 + (o.z - ws.camera[3]) ^ 2)
                worst = math.max(worst, math.abs(d - 6.59), math.abs((o.y - pl.y) - 19.38))
            end
        end
        say("%s: %d rain emitters (%d emitting), camera (%.1f, %.1f, %.1f), player (%.1f, %.1f, %.1f), worst miss %.2f",
            label, n, live, ws.camera[1], ws.camera[2], ws.camera[3], pl.x, pl.y, pl.z, worst)
        return n == 2 and live == 2 and worst < 0.6, ws.camera
    end
    -- the rain's sheet quads (OP1_RAIN_MODEL, cut 10's op1_rain parts): each keeps its offset from the camera in x/z
    -- and from the player's feet in y at every step
    local quadsAt
    local function quadsAgainstCamera(label)
        local ws = weather.get()
        local pl = player()
        local offs, on = {}, 0
        for _, o in ipairs(ws.objects) do
            if o.name == "OP1_RAIN_MODEL" and o.by == "mod" then
                offs[#offs + 1] = { o.x - ws.camera[1], o.y - pl.y, o.z - ws.camera[3] }
                if o.state == "on" then on = on + 1 end
            end
        end
        quadsAt = quadsAt or offs
        local worst = 0
        for i, d in ipairs(offs) do
            local f = quadsAt[i]
            if f then
                worst = math.max(worst, math.abs(d[1] - f[1]), math.abs(d[2] - f[2]), math.abs(d[3] - f[3]))
            end
        end
        local first = offs[1] and string.format("(%.2f, %.2f, %.2f)", offs[1][1], offs[1][2], offs[1][3]) or "-"
        say("%s: %d sheet quads (%d on), the first at camera + %s, worst change %.2f", label, #offs, on, first, worst)
        return #offs == 4 and on == 4 and worst < 0.6
    end
    wait(120)
    local okAll, quadsOk, cams = true, true, {}
    for k = 0, 3 do
        if k > 0 then
            local pl = player()
            goTo(pl.x + 60, pl.z, 600)
            wait(90)
        end
        local ok, cam = rainAgainstCamera("rain, step " .. k)
        okAll = okAll and ok
        quadsOk = quadsAgainstCamera("rain quads, step " .. k) and quadsOk
        cams[#cams + 1] = cam
    end
    local moved = math.sqrt((cams[#cams][1] - cams[1][1]) ^ 2 + (cams[#cams][3] - cams[1][3]) ^ 2)
    check("rain: the emitters are live and follow the camera", okAll and moved > 100,
        string.format("the camera moved %.0f", moved))
    check("rain: the four sheet quads stand and follow the camera", quadsOk and moved > 100,
        string.format("the camera moved %.0f", moved))
    wait(600)
    w = report("rain after 600 more ticks")
    check("rain: still on", w.rain)
    ambient.reset(0)
    wait(120)
    w = report("rain reset")
    check("rain reset: gone", not w.rain and find(w, "OP1_RAIN_MODEL", "mod") == nil)
    assert(goTo(FIELD_X, FIELD_Z, 3600), "no ground at the field spot")
    steadyPlay(60)
end

local function shrinePart()
    assert(goTo(FIELD_X, FIELD_Z, 3600), "no ground at the field spot")
    steadyPlay(60)
    wait(120)
    local w0 = report("game")
    local dome0 = find(w0, "SKY_X", "game")
    check("the game's dome stands", dome0 ~= nil and dome0.state == "on")
    rainPart()

    -- 2. a mod's own sky model in place of the dome
    ambient.set { sky = { object = "AOM_BLOCK", group = "block", scale = 4 }, blend = 0 }
    local model
    for _ = 1, 600 do
        model = find(weather.get(), "AOM_BLOCK", "mod")
        if model and model.state == "on" then break end
        coroutine.yield()
    end
    local w = report("sky model")
    model = find(w, "AOM_BLOCK", "mod")
    local dome = find(w, "SKY_X", "game")
    check("sky model: the game's dome is hidden", dome ~= nil and dome.state == "hidden" and w.sky == "model")
    check("sky model: the mod's model stands where the dome stands", model ~= nil and model.state == "on" and
        math.abs(model.x - dome0.x) < 1 and math.abs(model.z - dome0.z) < 1,
        model and string.format("(%.1f, %.1f, %.1f) against (%.1f, %.1f, %.1f)", model.x, model.y, model.z, dome0.x,
            dome0.y, dome0.z) or "none")
    local near = placed.near(dome0.x, dome0.z, 50)
    local resident = false
    for _, o in ipairs(near) do
        if o.object == "SKY" and o.resident then resident = true end
    end
    check("sky model: no SKY row resident (placed.near)", not resident)

    -- 3. the dome while the world streams: the player walked far in steps, the dome and the model watched
    local moves0 = w.dome_moves
    local x, z = FIELD_X, FIELD_Z
    local route = {}
    for k = 1, 6 do route[#route + 1] = { FIELD_X + 200 * k, FIELD_Z } end
    for k = 1, 6 do route[#route + 1] = { FIELD_X + 1200, FIELD_Z + 200 * k } end
    local reached = 0
    for _, pt in ipairs(route) do
        if goTo(pt[1], pt[2], 600) then
            reached = reached + 1
            x, z = pt[1], pt[2]
        end
        wait(90)
        local ws = weather.get()
        local m, d = find(ws, "AOM_BLOCK", "mod"), find(ws, "SKY_X", "game")
        say("walk (%d, %d): dome moves %d, dome %s, model %s", pt[1], pt[2], ws.dome_moves,
            d and string.format("%s@(%.0f,%.0f)", d.state, d.x, d.z) or "-",
            m and string.format("%s@(%.0f,%.0f)", m.state, m.x, m.z) or "-")
    end
    local p = player()
    w = report("after the walk")
    model, dome = find(w, "AOM_BLOCK", "mod"), find(w, "SKY_X", "game")
    say("walk: %d of %d spots reached, the player at (%.0f, %.0f), %.0f from the field; dome moves %d -> %d",
        reached, #route, p.x, p.z, math.sqrt((p.x - FIELD_X) ^ 2 + (p.z - FIELD_Z) ^ 2), moves0, w.dome_moves)
    check("walk: the mod's model still stands where the dome stands", model ~= nil and model.state == "on" and
        dome ~= nil and math.abs(model.x - dome.x) < 1 and math.abs(model.z - dome.z) < 1)

    ambient.reset(0)
    wait(60)
    w = report("reset")
    check("reset: the game's dome back, no model", find(w, "SKY_X", "game") ~= nil and
        find(w, "SKY_X", "game").state == "on" and find(w, "AOM_BLOCK", "mod") == nil and w.layer == "game")

end

local function malusPart()
    steadyPlay(300, true)
    wait(120)
    local w = report("malus, the game's")
    local t0 = w.thunder
    wait(1800)
    w = report("malus, after 1800 ticks of his storm")
    local on = w.thunder - t0
    ambient.set { lightning = false, blend = 0 }
    wait(30)
    t0 = weather.get().thunder
    wait(1800)
    w = report("malus, after 1800 ticks with his storm off")
    local off = w.thunder - t0
    ambient.reset(0)
    wait(30)
    t0 = weather.get().thunder
    wait(1800)
    w = report("malus, after 1800 ticks with his storm on again")
    local back = w.thunder - t0
    say("thunder kicks: %d with his storm on, %d off, %d on again", on, off, back)
    check("thunder measured", true, string.format("%d / %d / %d", on, off, back))
end

local function main()
    -- the title: keep the sky service running (AOM_DIAG_SKY's traces) until play begins
    while not playing() or not player() do
        weather.get()
        coroutine.yield()
    end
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
        shrinePart()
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
