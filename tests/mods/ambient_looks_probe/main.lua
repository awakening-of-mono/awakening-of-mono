-- The ambient looks probe: run from a New Game with --warp <colossus>, it waits
-- for the warp, lets the fog settle, and logs the look the game draws there (ambient.capture: the fog target, fog
-- volumes included, and the light) as one LOOK line. With data/target.json ({"use": "<colossus>"}) it then checks that
-- ambient.use of that name gives the captured look, at the spot and back on the plain east of the shrine, and that the
-- colossus's square still means its area record.
local tick = 0
local FIELD_X, FIELD_Z = 150, -294 -- open ground east of the shrine (area 44)

local function say(fmt, ...)
    log.info(string.format("[looks-probe] " .. fmt, ...))
end
local function wait(n)
    for _ = 1, n do coroutine.yield() end
end
local function player()
    local ok, x, y, z, yaw, hp, grip, mode = pcall(colossus.player)
    if not ok then return nil end
    return { x = x, y = y, z = z, mode = mode, hp = hp }
end
local function cellU32(name)
    return mem.read_u32(mem.cell_info(name).address)
end
-- n ticks in a row of play (not the title's attract demo, not a load), the player standing (or, with anyMode,
-- in any state: Hydrus's spot is in the water).
local function steadyPlay(n, anyMode)
    local steady = 0
    while steady < n do
        local p = player()
        local playing = cellU32("vschedGameTimeExec") == 1 and cellU32("__gameMode") & 1 == 0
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

local function num(v) return string.format("%.4f", v):gsub("0+$", ""):gsub("%.$", "") end
local function fogs(f)
    return string.format("%d,%d,%d near %s far %s nr %s fr %s off %d", f.color[1], f.color[2], f.color[3], num(f.near),
        num(f.far), num(f.near_rate), num(f.far_rate), f.offset)
end
local function lights(l)
    local s = string.format("amb %s,%s,%s on %s", num(l.ambient[1]), num(l.ambient[2]), num(l.ambient[3]),
        tostring(l.ambient_on))
    for i, x in ipairs(l.lights) do
        s = s .. string.format(" | L%d %s col %s,%s,%s dir %s,%s,%s", i, x.on and "on" or "off", num(x.color[1]),
            num(x.color[2]), num(x.color[3]), num(x.dir[1]), num(x.dir[2]), num(x.dir[3]))
    end
    return s
end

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
    -- A New Game begins at the shrine (-300, -278).
    local p0
    repeat
        steadyPlay(120)
        p0 = player()
    until ((p0.x + 300) ^ 2 + (p0.z + 278) ^ 2) < 400 ^ 2
    say("STAGE in-play tick=%d at (%.1f, %.1f, %.1f)", tick, p0.x, p0.y, p0.z)
    local warped = false
    for _ = 1, 9000 do
        coroutine.yield()
        local p = player()
        if p and ((p.x - p0.x) ^ 2 + (p.z - p0.z) ^ 2) > 150 ^ 2 then
            warped = true
            break
        end
    end
    if not warped then
        say("NOWARP the player never left the start")
        return
    end
    steadyPlay(300, true)
    wait(240)
    local p = player()
    local g = ambient.get()
    say("player mode %s", tostring(p.mode))
    local cap = ambient.capture()
    say("LOOK area %d %s at (%.1f, %.1f, %.1f) vols %d | fog %s | %s", g.area, g.square, p.x, p.y, p.z,
        g.fog_volumes, fogs(cap.fog), lights(cap.light))
    say("record of %s for comparison follows", g.square)
    for _, s in ipairs(ambient.sets()) do
        if s.area == g.area then
            say("RECORD area %d %s | fog %s | %s", s.area, s.square, fogs(s.fog), lights(s.light))
            verdict("drawn fog vs the area record", fogDiff(cap.fog, s.fog))
        end
    end

    local ok, target = pcall(json.load, "target.json")
    if not (ok and type(target) == "table" and target.use) then
        say("STAGE done tick=%d", tick)
        return
    end
    local name = target.use
    ambient.use(name, 0)
    wait(60)
    local gu = ambient.get()
    verdict(string.format("use(%q) at the spot: fog target vs drawn", name), fogDiff(gu.fog_target, cap.fog))
    verdict(string.format("use(%q) at the spot: light vs drawn", name), lightDiff(gu.light, cap.light))
    ambient.reset(0)
    wait(30)
    assert(goTo(FIELD_X, FIELD_Z, 3600), "no ground at the field spot")
    steadyPlay(60)
    wait(200)
    local gf = ambient.get()
    say("field, game's own: fog %s vols %d", fogs(gf.fog), gf.fog_volumes)
    ambient.use(name, 1)
    wait(120)
    local gp = ambient.get()
    say("field, use(%q): fog %s | %s", name, fogs(gp.fog), lights(gp.light))
    verdict(string.format("use(%q) on the plain: fog current vs drawn at the spot", name), fogDiff(gp.fog, cap.fog))
    verdict(string.format("use(%q) on the plain: light vs drawn at the spot", name), lightDiff(gp.light, cap.light))
    if target.square then
        ambient.use(target.square, 0)
        wait(60)
        local gs = ambient.get()
        for _, s in ipairs(ambient.sets()) do
            if s.square == string.upper(target.square) then
                verdict(string.format("use(%q): fog target vs record %d", target.square, s.area),
                    fogDiff(gs.fog_target, s.fog))
            end
        end
    end
    ambient.reset(0)
    wait(30)
    say("STAGE done tick=%d", tick)
end

local co = coroutine.create(main)
mod.on_tick(function()
    tick = tick + 1
    if coroutine.status(co) ~= "suspended" then return end
    local ok, err = coroutine.resume(co)
    if not ok then say("FAILED: %s", tostring(err)) end
end)
