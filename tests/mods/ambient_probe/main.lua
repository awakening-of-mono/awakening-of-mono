-- Headless test of the ambient table, from a New Game. Each stage logs
-- "STAGE <name>"; the values are logged by ambient.get() so the log shows what the game's cells hold.
-- In play, not the title's attract demo (whose player also stands in DEFAULT): the game clock runs, the demo bit is
-- clear.
local function inPlay()
    return mem.read_u32(mem.cell_info("vschedGameTimeExec").address) == 1 and
        mem.read_u32(mem.cell_info("__gameMode").address) & 1 == 0
end
local tick = 0
local FIELD_X, FIELD_Z = 150, -294 -- open ground east of the shrine (area 44)
local AWAY_X, AWAY_Z = 150, -234
local AVION_X, AVION_Z = -1500, -300 -- the centre of square H4, Avion's

local function say(fmt, ...)
    log.info(string.format("[amb-probe] " .. fmt, ...))
end
local function stage(name)
    say("STAGE %s tick=%d", name, tick)
end
local function wait(n)
    for _ = 1, n do coroutine.yield() end
end
local function player()
    local x, y, z, yaw, hp, grip, mode = colossus.player()
    return { x = x, y = y, z = z, mode = mode, hp = hp }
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

local function v3(t) return string.format("%.3f,%.3f,%.3f", t[1], t[2], t[3]) end
local function fogs(f)
    return string.format("%d,%d,%d near %.2f far %.2f nr %.4f fr %.4f off %d", f.color[1], f.color[2], f.color[3],
        f.near, f.far, f.near_rate, f.far_rate, f.offset)
end
local function lights(l)
    local s = string.format("amb %s on %s", v3(l.ambient), tostring(l.ambient_on))
    for i, x in ipairs(l.lights) do
        s = s .. string.format(" | L%d %s col %s dir %s", i, x.on and "on" or "off", v3(x.color), v3(x.dir))
    end
    return s
end
local function show(label)
    local g = ambient.get()
    say("%s: layer %s%s area %d %s vols %d frames %d | fog %s | target %s | %s", label, g.layer,
        g.zone and (" (" .. g.zone .. ")") or "", g.area, g.square, g.fog_volumes, g.fog_frames, fogs(g.fog),
        fogs(g.fog_target), lights(g.light))
    return g
end

-- Differences between a fog block or light and the expected one, as text; "" when they agree.
local function near(a, b, tol) return math.abs(a - b) <= (tol or 1e-3) end
local function fogDiff(f, e)
    local d = {}
    for k = 1, 3 do if f.color[k] ~= e.color[k] then d[#d + 1] = "color" .. k end end
    for _, k in ipairs({ "near", "far", "near_rate", "far_rate", "offset" }) do
        if not near(f[k], e[k]) then d[#d + 1] = string.format("%s %.4f vs %.4f", k, f[k], e[k]) end
    end
    return table.concat(d, ", ")
end
local function lightDiff(l, e)
    local d = {}
    for k = 1, 3 do if not near(l.ambient[k], e.ambient[k]) then d[#d + 1] = "ambient" .. k end end
    for i = 1, 3 do
        local a, b = l.lights[i], e.lights[i]
        if a.on ~= b.on then d[#d + 1] = "L" .. i .. " on" end
        for k = 1, 3 do
            if not near(a.color[k], b.color[k]) then d[#d + 1] = "L" .. i .. " color" .. k end
            if not near(a.dir[k], b.dir[k], 0.01) then d[#d + 1] = "L" .. i .. " dir" .. k end
        end
    end
    return table.concat(d, ", ")
end
local function verdict(label, d) say("%s: %s", label, d == "" and "MATCH" or ("DIFFER " .. d)) end

local function main()
    stage("start")
    local steady = 0
    while steady < 300 do
        local ok, p = pcall(player)
        steady = (ok and p.mode == "DEFAULT" and p.hp > 0 and inPlay()) and steady + 1 or 0
        coroutine.yield()
    end
    stage("in-play")
    assert(goTo(FIELD_X, FIELD_Z, 1800), "no ground at the field spot")
    wait(200)
    local g0 = show("game's own at the field")

    -- 1. The world's sets.
    local sets = ambient.sets()
    say("sets: %d", #sets)
    local byArea = {}
    for _, s in ipairs(sets) do
        byArea[s.area] = s
        say("set %d %s: fog %s | %s", s.area, s.square, fogs(s.fog), lights(s.light))
    end
    local avion = assert(byArea[47], "no set for area 47")
    verdict("field fog target vs its own set " .. g0.area, fogDiff(g0.fog_target, byArea[g0.area].fog))
    verdict("field light vs its own set " .. g0.area, lightDiff(g0.light, byArea[g0.area].light))
    stage("sets")

    -- 2. A look of its own, blended in over 2 s and out over 1 s.
    ambient.set { fog = { color = { 200, 60, 40 }, near = 20, far = 300 },
        light = { ambient = { 0.2, 0.2, 0.5 }, sun = { 2, 0.5, 0.5 }, sun_dir = { 90, 45 } }, blend = 2 }
    for f = 0, 150, 30 do
        show("set +" .. f)
        wait(30)
    end
    local gs = show("set held")
    verdict("set fog current", fogDiff(gs.fog, { color = { 200, 60, 40 }, near = 20, far = 300,
        near_rate = gs.fog_target.near_rate, far_rate = gs.fog_target.far_rate, offset = gs.fog_target.offset }))
    stage("set")
    ambient.reset(1)
    for f = 0, 90, 30 do
        show("reset +" .. f)
        wait(30)
    end
    local gr = show("reset held")
    verdict("reset fog current vs the game's before", fogDiff(gr.fog, g0.fog))
    verdict("reset light vs the game's before", lightDiff(gr.light, g0.light))
    stage("reset")

    -- 3. Avion's square's record, reused here.
    ambient.use("H4", 0.5)
    wait(60)
    local gu = show("use H4")
    verdict("use H4: fog target vs set 47", fogDiff(gu.fog_target, avion.fog))
    verdict("use H4: fog current vs set 47", fogDiff(gu.fog, avion.fog))
    verdict("use H4: light vs set 47", lightDiff(gu.light, avion.light))
    ambient.reset(0)
    wait(30)
    show("reset after use")
    stage("use")

    -- 4. An ambient zone round the field spot: Avion's set with a red fog.
    ambient.zone("probe", { x = FIELD_X, z = FIELD_Z, r = 15, use = "H4", fog = { color = { 255, 0, 0 } }, blend = 1 })
    wait(90)
    local gz = show("in the zone")
    local want = { color = { 255, 0, 0 }, near = avion.fog.near, far = avion.fog.far, near_rate = avion.fog.near_rate,
        far_rate = avion.fog.far_rate, offset = avion.fog.offset }
    verdict("zone: fog current", fogDiff(gz.fog, want))
    verdict("zone: light vs set 47", lightDiff(gz.light, avion.light))
    assert(goTo(AWAY_X, AWAY_Z, 900), "no ground away from the zone")
    for f = 0, 90, 30 do
        show("left the zone +" .. f)
        wait(30)
    end
    local gl = show("outside")
    verdict("left: fog current vs the game's", fogDiff(gl.fog, g0.fog))
    verdict("left: light vs the game's", lightDiff(gl.light, g0.light))
    assert(goTo(FIELD_X, FIELD_Z, 900), "no ground at the field spot")
    wait(90)
    show("back in the zone")
    ambient.zone("probe", nil)
    wait(90)
    show("zone removed")
    stage("zone")

    -- 5. A cutscene's ambient step.
    local ended = false
    cutscene.play { name = "amb", letterbox = false,
        { ambient = "H4", blend = 0 }, { wait = 1 }, { call = function() show("cutscene step H4") end },
        { ambient = false, blend = 0 }, { wait = 0.5 },
        on_end = function() ended = true end }
    while not ended do coroutine.yield() end
    show("after the cutscene")
    stage("cutscene")

    -- 6. The game's own look in Avion's square.
    local y = goTo(AVION_X, AVION_Z, 3600)
    say("at H4: ground %s", tostring(y))
    wait(300)
    local gh = show("game's own at H4")
    verdict("game at H4: fog target vs set 47", fogDiff(gh.fog_target, avion.fog))
    verdict("game at H4: light vs set 47", lightDiff(gh.light, avion.light))

    -- 7. The look drawn at H4 (its fog volumes included), taken and set back at the field.
    local cap = ambient.capture()
    assert(goTo(FIELD_X, FIELD_Z, 3600), "no ground back at the field")
    wait(200)
    show("field again, game's own")
    cap.blend = 1
    ambient.set(cap)
    wait(90)
    local gc = show("captured H4 look at the field")
    verdict("capture: fog current vs the game's at H4", fogDiff(gc.fog, gh.fog_target))
    verdict("capture: light vs the game's at H4", lightDiff(gc.light, gh.light))
    ambient.reset(0)
    wait(30)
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
