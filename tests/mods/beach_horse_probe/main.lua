-- The Beach Episode horse probe, headless from a New Game, enabled with
-- mods_examples/beach_episode alone (its groups built by its make_mod.py): Agro on the dug ground of map chip 33,29.
--   stand    at each spot of plan.spots (around the pond's banks and shore, and off it in the chip's square) Agro is
--            put on the ground facing the spot's yaw and left 90 ticks: her height against the ground under her;
--   mount    the player put beside her presses triangle until he rides;
--   ride     with plan.spots[i].ride, the stick forward (one kick: a walk) for that many ticks, her height against the
--            ground under her every 10 ticks, then the stick back until she stands;
--   off      triangle: the dismount, then 240 ticks of the player and of Agro against the ground under each (their
--            mode, height, and the lowest they went under it).
-- The ground is terrain.ground from over the pair, with what answers it ("chip 33,29" is the dug collision); under
-- Agro it answers her own body (0.15 under her root wherever she stands), so her checks take the ground at her spot
-- before she is put there, and on the way only her height: a fall through the ground is a root under plan.floor
-- (default -10.5, below the pond's deepest bed -8.7 and the plain round it). Standing, each root is its own height
-- over the ground (Agro's measured first on the game's ground east of the dug chip, the player's at each spot before
-- he mounts); the player's dismount ends standing at his within 0.3, or swimming where she took him into the pond. Test aids: colossus.place_player (to each spot,
-- with playerEnableDeath 0 while a teleport holds him and while he is put beside her), agro.place; the pad is the
-- probe's (colossus.press, colossus.sticks). Nothing tops up life.
local tick, fails = 0, 0
local plan = json.load("plan.json") or {}
local POND = json.load("pond.json") -- the pond as approved, not read from the mod
POND.x0, POND.x1, POND.z0, POND.z1 = math.huge, -math.huge, math.huge, -math.huge
for _, p in ipairs(POND.outline) do
    POND.x0, POND.x1 = math.min(POND.x0, p[1]), math.max(POND.x1, p[1])
    POND.z0, POND.z1 = math.min(POND.z0, p[2]), math.max(POND.z1, p[2])
end
local FLOOR = plan.floor or -10.5
local AGRO_LIFT, PLAYER_LIFT = 1.35, 0.75 -- measured in main() and at each spot

local function say(fmt, ...)
    log.info(string.format("[beach-horse] " .. fmt, ...))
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
local function ground(x, z, top)
    local y, src = terrain.ground(x, z, top)
    return y, src or "none"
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
local function agroLine(label)
    local a = agro.state()
    local p = pl()
    if not a then
        say("%s: no Agro; the player at (%.2f, %.2f, %.2f) %s", label, p.x, p.y, p.z, p.mode)
        return nil
    end
    local ga, sa = ground(a.x, a.z, a.y + 3)
    local gp, sp = ground(p.x, p.z, p.y + 3)
    say("%s: Agro at (%.2f, %.2f, %.2f) yaw %.1f speed %.3f riding %s, %.2f over the ground (%s); the player at "
        .. "(%.2f, %.2f, %.2f) %s hp %.0f, %.2f over the ground (%s)", label, a.x, a.y, a.z, a.yaw, a.speed,
        tostring(a.riding), a.y - (ga or -999), sa, p.x, p.y, p.z, a.player_mode, p.hp, p.y - (gp or -999), sp)
    return a
end
local function mountUp()
    for _, side in ipairs({ -1.1, 1.1, -0.8, 0.8, -1.4, 1.4 }) do
        local a = agro.state()
        local yaw = math.rad(a.yaw)
        local px, pz = a.x + side * math.cos(yaw), a.z - side * math.sin(yaw)
        local gy = ground(px, pz, a.y + 3) or a.y
        death(false)
        colossus.place_player(px, gy + 0.3, pz, math.deg(math.atan(a.x - px, a.z - pz)))
        wait(20)
        death(true)
        colossus.press("triangle", 4)
        for _ = 1, 8 do
            wait(30)
            local s = agro.state()
            if s and s.riding and s.player_mode:find("RIDING") then return true end
        end
    end
    return false
end

-- Agro's lowest root over n ticks (sampled every tick) and where.
local function watchAgro(n, label)
    local low, at = 1e9, nil
    for i = 1, n do
        coroutine.yield()
        local a = agro.state()
        if a and a.y < low then low, at = a.y, { a.x, a.y, a.z } end
        if label and i % 30 == 0 then agroLine(string.format("%s +%d", label, i)) end
    end
    return low, at
end

-- Triangle: the dismount, then 240 ticks of the player and of Agro against the ground under each.
local function dismount(s, a1)
    colossus.press("triangle", 4)
    local lowP, lowA, modes, lastM, atP = 1e9, 1e9, {}, nil, nil
    for i = 1, 240 do
        coroutine.yield()
        local p = pl()
        local b = agro.state()
        local gp, sp = ground(p.x, p.z, a1.y + 4)
        if gp and p.y - gp < lowP then lowP, atP = p.y - gp, string.format("+%d (%.2f, %.2f, %.2f) %s over %.2f (%s)",
            i, p.x, p.y, p.z, p.mode, gp, sp) end
        if not gp and p.y < a1.y - 3 then lowP, atP = math.min(lowP, -99), string.format("+%d (%.2f, %.2f, %.2f) %s "
            .. "over no ground", i, p.x, p.y, p.z, p.mode) end
        if b and b.y < lowA then lowA = b.y end
        local m = b and b.player_mode or p.mode
        if m ~= lastM then
            modes[#modes + 1] = string.format("%d:%s(%.2f,%.2f,%.2f)", i, m, p.x, p.y, p.z)
            lastM = m
        end
        if i % 30 == 0 then agroLine(string.format("%s off +%d", s.name, i)) end
    end
    local p = pl()
    local gp, sp = ground(p.x, p.z, a1.y + 4)
    say("%s: dismount modes %s", s.name, table.concat(modes, " "))
    local swim = p.mode:find("^SWIM") ~= nil
    check(s.name .. ": the dismount lands him on the ground", p.y > FLOOR and lowP > -1.0 and gp ~= nil and p.hp > 0
        and (swim or math.abs(p.y - gp - PLAYER_LIFT) < 0.3), string.format("ends at (%.2f, %.2f, %.2f) %s, %.2f over "
        .. "the ground (%s; standing he is %.2f over it); lowest %.2f over it at %s", p.x, p.y, p.z, p.mode,
        p.y - (gp or -999), sp, PLAYER_LIFT, lowP, tostring(atP)))
    check(s.name .. ": Agro stays on the ground", lowA > FLOOR and lowA > a1.y - 1.0,
        string.format("her lowest root %.2f, %.2f before the dismount", lowA, a1.y))
end

-- The stick toward a world place, camera-relative (the look probe's way), its side flipped by `sense`.
local sense = 1
local function steer(a, tx, tz)
    local cam = cell.gcGlobalVar.cameraPos
    local fx, fz = a.x - cam[0], a.z - cam[2]
    local fl = math.max(0.001, math.sqrt(fx * fx + fz * fz))
    fx, fz = fx / fl, fz / fl
    local dx, dz = tx - a.x, tz - a.z
    local dl = math.max(0.001, math.sqrt(dx * dx + dz * dz))
    dx, dz = dx / dl, dz / dl
    local fwd = dx * fx + dz * fz
    local side = (dx * fz - dz * fx) * sense
    local m = math.max(0.001, math.abs(fwd), math.abs(side))
    colossus.sticks { lx = side / m, ly = -fwd / m, ticks = 2 }
end

-- The way her yaw (0 faces +z) is off the bearing from her to (tx, tz), in -180..180 degrees.
local function headingOff(a, tx, tz)
    return (math.deg(math.atan(tx - a.x, tz - a.z)) - a.yaw + 540) % 360 - 180
end
local GALLOP_STRAIGHT, GALLOP_OFF = 90, 8 -- ticks of kicks alone; the heading error the stick then corrects

-- With s.from: Agro put at s.from facing s.at, mounted there, galloped (a kick every 20 ticks) and stopped within 6 of
-- it, then the dismount as at a spot. She is put facing s.at, so the kicks alone hold the line; the camera-relative
-- stick, which turned her away while the camera still swung round behind her after the mount, only corrects her
-- heading after GALLOP_STRAIGHT ticks, when it is more than GALLOP_OFF degrees off. On the way: what answers the
-- ground under her.
local function gallopIn(s)
    local fx, fz, tx, tz = s.from[1], s.from[2], s.at[1], s.at[2]
    local yaw = math.deg(math.atan(tx - fx, tz - fz))
    say("SPOT %s from tick %d: galloped from (%.2f, %.2f) to (%.2f, %.2f), heading %.0f", s.name, tick, fx, fz, tx, tz,
        yaw)
    goTo(fx + 2, fz, yaw)
    steadyPlay(30)
    local g0 = ground(fx, fz, 400)
    agro.place(fx, (g0 or 0) + 0.5, fz, yaw)
    watchAgro(60)
    if not mountUp() then
        agroLine(s.name .. " not mounted")
        check(s.name .. ": mounted", false)
        return nil
    end
    agroLine(s.name .. " mounted")
    local low, srcs, lastSrc = 1e9, {}, nil
    local reached = false
    local d0 = math.sqrt((fx - tx) ^ 2 + (fz - tz) ^ 2)
    local steered, flipAt = 0, nil
    for i = 1, 1200 do
        if i % 20 == 1 then colossus.press("cross", 4) end
        local a0 = agro.state()
        if i > GALLOP_STRAIGHT and math.abs(headingOff(a0, tx, tz)) > GALLOP_OFF then
            steer(a0, tx, tz)
            steered = steered + 1
            flipAt = flipAt or i + 60
        end
        coroutine.yield()
        local a = agro.state()
        if flipAt and i == flipAt and math.abs(headingOff(a, tx, tz)) > 45 then
            sense = -sense
            say("%s: the stick's side flipped (%.1f degrees off after 60 ticks of it)", s.name, headingOff(a, tx, tz))
        end
        local _, src = ground(a.x, a.z, a.y + 3)
        low = math.min(low, a.y)
        if src ~= lastSrc then
            srcs[#srcs + 1] = string.format("%d:%s(%.1f,%.1f)", i, src, a.x, a.z)
            lastSrc = src
        end
        if i % 30 == 0 then agroLine(string.format("%s gallop +%d", s.name, i)) end
        if math.sqrt((a.x - tx) ^ 2 + (a.z - tz) ^ 2) < 6 then
            reached = true
            break
        end
    end
    say("%s: %d of the gallop's ticks steered", s.name, steered)
    colossus.sticks { ly = 1, ticks = 240 }
    for _ = 1, 240 do
        coroutine.yield()
        local a = agro.state()
        low = math.min(low, a.y)
        if a.speed == 0 then break end
    end
    colossus.sticks { ticks = 1 }
    local a = agroLine(s.name .. " stopped")
    say("%s: the ground on the way: %s", s.name, table.concat(srcs, " "))
    check(s.name .. ": the gallop in keeps her on the ground", reached and low > FLOOR and a ~= nil and a.y > FLOOR,
        string.format("reached %s; her lowest root %.2f (the floor %.1f)", tostring(reached), low, FLOOR))
    return a
end

local function spot(s)
    if s.from then
        if not gallopIn(s) then return end
        local a1 = agro.state()
        return dismount(s, a1)
    end
    local x, z = s.at[1], s.at[2]
    say("SPOT %s from tick %d: (%.2f, %.2f) yaw %.0f%s", s.name, tick, x, z, s.yaw,
        s.ride and string.format(", ridden %d ticks", s.ride) or "")
    -- the player first, 3 beyond the spot away from the pond (on dry ground), so the area streams in round it
    local ox, oz = x - POND.x, z - POND.z
    local best = math.huge
    for _, p in ipairs(POND.outline) do
        local d = (x - p[1]) ^ 2 + (z - p[2]) ^ 2
        if d < best then best, ox, oz = d, x - p[1], z - p[2] end
    end
    local ol = math.max(0.001, math.sqrt(ox * ox + oz * oz))
    goTo(x + 3 * ox / ol, z + 3 * oz / ol, s.yaw)
    steadyPlay(30)
    local p0 = pl()
    local gp0 = ground(p0.x, p0.z, p0.y + 3)
    if gp0 then PLAYER_LIFT = p0.y - gp0 end
    local g0, src0 = ground(x, z, 40)
    if not g0 then
        check(s.name .. ": ground at the spot", false, "nothing answers")
        return
    end
    agro.place(x, g0 + 0.5, z, s.yaw)
    local lowStand = watchAgro(90)
    local a = agroLine(s.name .. " standing")
    check(s.name .. ": Agro stands on the ground", a ~= nil and lowStand > g0 + AGRO_LIFT - 0.3 and
        math.abs(a.y - g0 - AGRO_LIFT) < 0.3, string.format("the ground %.2f (%s), she at %.2f (%.2f over it; on the "
        .. "game's ground %.2f), lowest %.2f", g0, src0, a and a.y or -999, a and a.y - g0 or -999, AGRO_LIFT,
        lowStand))
    if not mountUp() then
        agroLine(s.name .. " not mounted")
        check(s.name .. ": mounted", false)
        return
    end
    agroLine(s.name .. " mounted")
    if s.ride then
        colossus.sticks { lx = s.steer or 0, ly = -1, ticks = s.ride }
        colossus.press("cross", 4)
        local lowRide, at = watchAgro(s.ride, s.name .. " ride")
        colossus.sticks { lx = 0, ly = 1, ticks = 300 }
        for _ = 1, 300 do
            coroutine.yield()
            local b = agro.state()
            if b and b.speed == 0 then break end
        end
        colossus.sticks { ticks = 1 }
        wait(30)
        local b = agroLine(s.name .. " ridden")
        check(s.name .. ": Agro walks the ground without sinking", b ~= nil and lowRide > FLOOR and b.y > FLOOR,
            string.format("her lowest root %.2f%s (the floor %.1f)", lowRide, at and string.format(" at (%.2f, %.2f, "
                .. "%.2f)", at[1], at[2], at[3]) or "", FLOOR))
    else
        colossus.sticks { ticks = 60 }
        wait(60)
    end
    dismount(s, agro.state())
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
    wait(60)
    for _ = 1, 600 do
        if agro.state() then break end
        coroutine.yield()
    end
    if not agro.state() then
        say("STAGE failed: no Agro in the world")
        return
    end
    local rx, rz = plan.reference and plan.reference[1] or -290.0, plan.reference and plan.reference[2] or 34.5
    goTo(rx + 3, rz, 270)
    steadyPlay(30)
    local gr, srcr = ground(rx, rz, 40)
    agro.place(rx, (gr or 0) + 0.5, rz, 270)
    wait(120)
    local ar = agro.state()
    if gr and ar then AGRO_LIFT = ar.y - gr end
    say("reference: Agro standing at (%.2f, %.2f, %.2f) on the ground %.2f (%s): %.2f over it", ar and ar.x or 0,
        ar and ar.y or 0, ar and ar.z or 0, gr or -999, srcr, AGRO_LIFT)
    local g = cell.gcGlobalVar
    say("collision groups: world 0x%08x, horse 0x%08x, horse path 0x%08x, terrain 0x%08x, char type 0x%08x",
        g.worldColiGroup, g.horseColiGroup, g.horsePathColiGroup, g.terrainColiGroup, g.charTypeColiGroup0)
    say("STAGE spots tick=%d", tick)
    for _, s in ipairs(plan.spots or {}) do spot(s) end
    say("STAGE done tick=%d fails=%d", tick, fails)
end

local co = coroutine.create(main)
mod.on_tick(function()
    tick = tick + 1
    if coroutine.status(co) ~= "suspended" then return end
    local ok, err = coroutine.resume(co)
    if not ok then say("STAGE failed: %s", tostring(err)) end
end)
