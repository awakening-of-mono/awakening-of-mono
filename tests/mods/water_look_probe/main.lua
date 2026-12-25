-- Headless test of a water body's surface model and underwater look, from a New
-- Game. Each stage logs "STAGE <name>". Run with AOM_DIAG_SURFLOOK=1 for the display layer of every drawn surface.
--   PELAGIA: (plan.pelagia) the player held on the deepest bed of Pelagia's lake, so the game camera follows him under
--           the surface: the game's own underwater flag, its fog, and ambient.capture() there.
--   POND:   a 40 x 40 body on the field east of the shrine, its surface the mod's POND_WATER (groups/pond) and a look
--           under it; a cutscene camera under the surface, then over it, then under a body with underwater = false.
--           plan.default_look: the body takes the default look (underwater left out) instead of the probe's.
local tick = 0
local plan = json.load("plan.json") or {}
local LAKE = { x0 = -985, x1 = -736, z0 = -1652, z1 = -1343, y = 11.08 } -- Pelagia's lake's water entries
local FIELD_X, FIELD_Z = 150, -294                                        -- open ground east of the shrine
local LOOK = { fog = { color = { 20, 40, 160 }, near = 2, far = 60, near_rate = 255, far_rate = 64, offset = 40 },
    blend = 0.1 }

local function say(fmt, ...)
    log.info(string.format("[water-look] " .. fmt, ...))
end
local function stage(name)
    say("STAGE %s tick=%d", name, tick)
end
local function wait(n)
    for _ = 1, n do coroutine.yield() end
end
local function hold(x, y, z, n)
    for _ = 1, n do
        colossus.place_player(x, y, z, 0)
        coroutine.yield()
    end
end
local function fogStr(f)
    return string.format("%d,%d,%d near %.2f far %.2f rates %.1f/%.1f offset %d", f.color[1], f.color[2], f.color[3],
        f.near, f.far, f.near_rate, f.far_rate, f.offset)
end
local function nowLine(label)
    local g = ambient.get()
    say("%s: layer %s%s cam %.2f,%.2f,%.2f under_water %s volumes %d frames %d target %s | drawn %s", label, g.layer,
        g.zone and ("/" .. g.zone) or "", g.camera[1], g.camera[2], g.camera[3], tostring(g.under_water),
        g.fog_volumes, g.fog_frames, fogStr(g.fog_target), fogStr(g.fog))
    return g
end
local function sameFog(a, b)
    return a.color[1] == b.color[1] and a.color[2] == b.color[2] and a.color[3] == b.color[3] and
        math.abs(a.near - b.near) < 0.01 and math.abs(a.far - b.far) < 0.01 and
        math.abs(a.near_rate - b.near_rate) < 0.01 and math.abs(a.far_rate - b.far_rate) < 0.01 and
        a.offset == b.offset
end
local function check(label, ok)
    say("%s: %s", label, ok and "PASS" or "FAIL")
end

-- ------------------------------------------------ PELAGIA: the game's look under its lake
local function pelagia()
    stage("pelagia")
    hold((LAKE.x0 + LAKE.x1) / 2, 40, (LAKE.z0 + LAKE.z1) / 2, 500)
    local bx, bz, by = nil, nil, 1e9
    for x = LAKE.x0 + 10, LAKE.x1 - 10, 20 do
        for z = LAKE.z0 + 10, LAKE.z1 - 10, 20 do
            local g = placed.ground(x, z, LAKE.y - 0.5)
            if g and g < by then bx, bz, by = x, z, g end
        end
    end
    if not bx then
        say("pelagia: no bed found under the lake")
        return
    end
    say("pelagia: deepest bed sampled %.2f at (%.1f, %.1f), %.2f under the surface", by, bx, bz, LAKE.y - by)
    local under, captured = 0, false
    for i = 0, 900 do
        colossus.place_player(bx, by + 1, bz, 0)
        coroutine.yield()
        local g = ambient.get()
        under = g.under_water and under + 1 or 0
        if i % 60 == 0 then nowLine(string.format("pelagia held on the bed +%d", i)) end
        if under >= 150 and g.fog_frames == 0 and not captured then
            captured = true
            nowLine("pelagia under, settled")
            local c = ambient.capture()
            local l = c.light
            say("CAPTURE underwater: fog %s; ambient %.3f,%.3f,%.3f on %s", fogStr(c.fog), l.ambient[1], l.ambient[2],
                l.ambient[3], tostring(l.ambient_on))
            for k, li in ipairs(l.lights or {}) do
                say("CAPTURE light %d: on %s color %.3f,%.3f,%.3f dir %.1f,%.1f,%.1f", k, tostring(li.on), li.color[1],
                    li.color[2], li.color[3], li.dir[1], li.dir[2], li.dir[3])
            end
            break
        end
    end
    if not captured then say("pelagia: the camera did not stay under the game's water; no capture") end
    -- up at the surface: the camera above it
    hold(bx, LAKE.y + 6, bz, 200)
    nowLine("pelagia over the lake")
end

-- ------------------------------------------------ POND: a mod body's surface and look
local function goTo(x, z, maxTicks)
    for i = 1, maxTicks or 900 do
        colossus.place_player(x, 400, z, 0)
        coroutine.yield()
        if i >= 30 and colossus.terrain(0, x, z) then
            for _ = 1, 60 do
                colossus.place_player(x, 400, z, 0)
                coroutine.yield()
            end
            return colossus.terrain(0, x, z)
        end
    end
    return nil
end

local function camStep(at, look, t)
    return { camera = { at = at, look = look }, time = t }
end

local function pond()
    stage("pond")
    local g0 = assert(goTo(FIELD_X, FIELD_Z, 1800), "no ground at the field")
    for _, d in ipairs({ { 1, 0, "+x" }, { -1, 0, "-x" }, { 0, 1, "+z" }, { 0, -1, "-z" } }) do
        local row = {}
        for t = 0, 40, 10 do
            local g = colossus.terrain(0, FIELD_X + d[1] * t, FIELD_Z + d[2] * t)
            row[#row + 1] = g and string.format("%.2f", g) or "-"
        end
        say("ground %s from the field, every 10: %s", d[3], table.concat(row, " "))
    end
    local y = g0 + 4
    local body = { x = FIELD_X, z = FIELD_Z, w = 40, d = 40, y = y,
        surface = { object = "POND_WATER", group = "pond" } }
    if not plan.default_look then body.underwater = LOOK end
    water.add("pond", body)
    for _, b in ipairs(water.list()) do
        say("list: %s/%s %s y %.3f surface %s", b.mod, b.name, b.kind, b.y, tostring(b.surface))
    end
    -- the player on dry ground 30 off the pond's edge; the game camera above the ground
    hold(FIELD_X + 45, g0 + 2, FIELD_Z, 300)
    local base = nowLine("pond: the player beside it")
    check("game camera over dry ground: the game's look", base.layer == "game")

    -- a cutscene camera under the surface, then over it, looking across the pond
    local under = { FIELD_X - 10, y - 1.5, FIELD_Z }
    local over = { FIELD_X - 10, y + 3, FIELD_Z }
    cutscene.play { name = "water-look", letterbox = false,
        camStep(under, { FIELD_X + 10, y - 1.5, FIELD_Z }, 3),
        camStep(over, { FIELD_X + 10, y - 2, FIELD_Z }, 3),
        end_blend = 0 }
    wait(90)
    local u = nowLine("pond: cutscene camera under the surface")
    -- the default: ambient.use("underwater"), the look the PELAGIA stage captured under Pelagia's lake
    local want = plan.default_look and
        { color = { 20, 30, 30 }, near = 5, far = 400, near_rate = 255, far_rate = 0, offset = 59 } or LOOK.fog
    check("camera under: layer water/pond", u.layer == "water" and u.zone == "pond")
    if want then
        local w = { color = want.color, near = want.near, far = want.far, near_rate = want.near_rate,
            far_rate = want.far_rate, offset = want.offset }
        check("camera under: fog target is the look's", sameFog(u.fog_target, w))
        check("camera under: fog drawn is the look's (blend 0.1 s done)", sameFog(u.fog, w))
    end
    wait(180)
    local o = nowLine("pond: cutscene camera over the surface")
    check("camera over: the game's look again", o.layer == "game")
    check("camera over: fog target back to the game's", sameFog(o.fog_target, base.fog_target))
    wait(120)
    local o2 = nowLine("pond: after the cutscene")
    check("after: fog drawn back to the game's", sameFog(o2.fog, base.fog))

    -- the same pond with underwater = false: the camera under it keeps the game's look
    stage("pond-no-look")
    body.underwater = false
    water.add("pond", body)
    cutscene.play { name = "water-look-2", letterbox = false, camStep(under, { FIELD_X + 10, y - 1.5, FIELD_Z }, 2),
        end_blend = 0 }
    wait(60)
    local n = nowLine("pond (underwater false): camera under the surface")
    check("no look: the game's look under the surface", n.layer == "game")
    wait(90)

    stage("pond-remove")
    say("remove: %s; bodies left %d", tostring(water.remove("pond")), #water.list())
    wait(120)
end

local started = false
mod.on_state_loaded(function() started = true end)

local function main()
    stage("start")
    while not started do coroutine.yield() end
    stage("new-game")
    local steady = 0
    while steady < 300 do
        local ok, x, y, z, yaw, hp, grip, mode = pcall(colossus.player)
        steady = (ok and mode == "DEFAULT" and hp and hp > 0) and steady + 1 or 0
        coroutine.yield()
    end
    stage("in-play")
    if plan.pelagia ~= false then pelagia() end
    pond()
    stage("done")
end

local co = coroutine.create(main)
mod.on_tick(function()
    tick = tick + 1
    if coroutine.status(co) ~= "suspended" then return end
    local ok, err = coroutine.resume(co)
    if not ok then
        say("FAILED: %s", tostring(err))
        stage("failed")
    end
end)
