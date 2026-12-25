-- The Beach Episode water probe, from a New Game, enabled with
-- mods_examples/beach_episode alone (its groups built by its make_mod.py): the mod pond beside the game's own small
-- pond 20 away. data/plan.json lists the phases, each optional:
--   rides     {name, from: [x, z], to: [x, z], ticks, kicks, reach}: Agro put at `from` facing `to` (again before
--             each mount try), mounted, turned at a trot to face `to` when she is off it (the stick's left or right:
--             `turn_sign` +1 when its right raises her yaw), kicked `kicks` times in all 20 ticks apart (1: a walk,
--             slowed back to one after a turn) and steered at `to` for `ticks`, then stopped and dismounted; every
--             tick her root, speed, the game's water fields on her (waterIn, waterDepth) and her root's distance to
--             the mod pond's water's edge (negative over its water); `reach`: she must come this near the edge or the
--             ride measured nothing; `arrive`: she must come this near `to`;
--   whistles  {name, player: [x, z], agro: [x, z], ticks, reach}: the player on foot at `player`, Agro riderless at
--             `agro`, the whistle (agro.call); the same every tick while she comes;
--   shores    {name, mode, at: [x, z], to: [x, z], from: [x, z], ...}: the player into the shallows at `at` (put
--             there, or walked in from dry ground at `from`), out toward `to` and standing on the shore (shorePhase
--             below); `lake` = {center: [x, z], surface}: a game lake's wading place found from its middle. Every tick
--             from the phase's first the game's particle records by user (effect.pool(true): each row and what its
--             emitters follow) and the rows kicked;
--   views     the player's views as tests/mods/beach_look_probe's (walk, swim with turns, a drop: `drop` the height
--             over the surface he is let go at; `body`: a box of the probe's own for the view, with or without its
--             surface model, or with the model placed apart so the body has no reflection plane), each logging the
--             particle rows kicked (by name, with their ticks and surface settings), the display layer each particle
--             effect draws in, the particle records in use, and the game's underwater flag against the camera's
--             height over the surface, per view;
--   balls     beach_episode's ball dropped in, floating, kicked across, rolled out and on land, with its rings, wake
--             and splash per step (ballPhase below);
--   looks     the free camera held on a point (the two ponds' colour from the same height: lookPhase below);
--   hops      the teleport across the map to a game lake while Agro comes to the whistle, and back (hopPhase below);
--   cycles    in and out of a rest spot's hold radius without a teleport (cyclePhase below).
-- A ball phase or a view with `cam` = {back, up, yaw} holds the free camera (workbench.camera, developer mode) on the
-- ball or the player every tick: `back` away from it along the compass bearing `yaw` (0: +z), `up` over the pond's
-- surface (or over `base`).
-- Frames: run with AOM_HIDDEN_WINDOW and AOM_SHOT_FRAMES; AOM_FRAME_MARK puts the host frame in the log.
-- Test aids: colossus.place_player (to each start, playerEnableDeath 0 while a teleport holds him), agro.place,
-- ball.set (the ball's place and velocity at each ball phase); the pad is the probe's (colossus.press,
-- colossus.sticks). Nothing tops up life. `plan.order` runs the lists in another order.
local tick, fails = 0, 0
local plan = json.load("plan.json") or {}
local POND = json.load("pond.json") -- the pond as approved, not read from the mod
POND.x0, POND.x1, POND.z0, POND.z1 = math.huge, -math.huge, math.huge, -math.huge
for _, p in ipairs(POND.outline) do
    POND.x0, POND.x1 = math.min(POND.x0, p[1]), math.max(POND.x1, p[1])
    POND.z0, POND.z1 = math.min(POND.z0, p[2]), math.max(POND.z1, p[2])
end
local SMALL = plan.small_pond or { x0 = -344.4, x1 = -338.0, z0 = 15.1, z1 = 21.6, y = -4.55 }

local function say(fmt, ...)
    log.info(string.format("[beach-water] " .. fmt, ...))
end
local function wait(n)
    for _ = 1, n do coroutine.yield() end
end
local function check(label, ok, detail)
    if not ok then fails = fails + 1 end
    say("%s: %s%s", label, ok and "PASS" or "FAIL", detail and (" (" .. detail .. ")") or "")
end
local function addr(v)
    if type(v) == "number" then return v end
    return v and struct.address(v) or 0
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
local function inSmall(x, z) return x >= SMALL.x0 and x <= SMALL.x1 and z >= SMALL.z0 and z <= SMALL.z1 end

-- Agro's water as the game holds it on her character class, and the mod body under her.
local function agroWater(a)
    local cc = struct.CharacterClass(addr(game.call.GetCharacterClass(a.obj)))
    local body = water.at(a.x, a.z)
    return cc.waterIn, cc.waterDepth, body
end
local function agroLine(label)
    local a = agro.state()
    local p = pl()
    if not a then
        say("%s: no Agro; the player at (%.2f, %.2f, %.2f) %s", label, p.x, p.y, p.z, p.mode)
        return nil
    end
    local wi, wd, body = agroWater(a)
    say("%s: Agro at (%.2f, %.2f, %.2f) yaw %.1f speed %.3f riding %s, waterIn %d depth %.2f, mod body %s; the "
        .. "player at (%.2f, %.2f, %.2f) %s", label, a.x, a.y, a.z, a.yaw, a.speed, tostring(a.riding), wi, wd,
        body and string.format("%.2f", body) or "none", p.x, p.y, p.z, a.player_mode)
    return a
end
-- `face` (degrees): she is put back where she stands facing it before each try (she turns while she waits).
local function mountUp(face)
    for _, side in ipairs({ -1.1, 1.1, -0.8, 0.8, -1.4, 1.4 }) do
        local a = agro.state()
        if face then
            say("mount: Agro at yaw %.1f before the try, put back facing %.1f", a.yaw, face)
            agro.place(a.x, a.y, a.z, face)
            coroutine.yield()
            a = agro.state()
        end
        local yaw = math.rad(a.yaw)
        local px, pz = a.x + side * math.cos(yaw), a.z - side * math.sin(yaw)
        local gy = placed.ground(px, pz, a.y + 3) or a.y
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
-- The way her yaw (0 faces +z) is off the bearing from her to (tx, tz), in -180..180 degrees.
local function headingOff(a, tx, tz)
    return (math.deg(math.atan(tx - a.x, tz - a.z)) - a.yaw + 540) % 360 - 180
end

-- The mod pond's water's edge: a 0.25 grid over its box, wet where the body is over the place and the ground under
-- its surface; each wet place's crossing toward a dry neighbour, put where the depth is 0 between them.
local EDGE
local function buildEdge()
    local step = 0.25
    local x0, z0 = POND.x0 - 1.5, POND.z0 - 1.5
    local nx = math.floor((POND.x1 - POND.x0 + 3) / step) + 1
    local nz = math.floor((POND.z1 - POND.z0 + 3) / step) + 1
    local depth = {}
    local n, wetN = 0, 0
    for j = 0, nz - 1 do
        for i = 0, nx - 1 do
            local x, z = x0 + i * step, z0 + j * step
            local d = -1
            if water.at(x, z) then
                local g = terrain.ground(x, z, POND.y + 3)
                d = g and POND.y - g or -3
            end
            depth[j * nx + i] = d
            if d > 0 then wetN = wetN + 1 end
            n = n + 1
            if n % 400 == 0 then coroutine.yield() end
        end
    end
    local pts = {}
    for j = 0, nz - 1 do
        for i = 0, nx - 1 do
            local d = depth[j * nx + i]
            if d > 0 then
                for _, o in ipairs({ { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } }) do
                    local ii, jj = i + o[1], j + o[2]
                    local e = (ii >= 0 and jj >= 0 and ii < nx and jj < nz) and depth[jj * nx + ii] or -1
                    if e <= 0 then
                        local t = d / (d - e)
                        pts[#pts + 1] = { x0 + (i + o[1] * t) * step, z0 + (j + o[2] * t) * step }
                    end
                end
            end
        end
    end
    EDGE = { pts = pts, depth = depth, x0 = x0, z0 = z0, nx = nx, nz = nz, step = step }
    say("EDGE: %d wet places of a %.2f grid over the pond's box, %d crossings on its water's edge", wetN, step, #pts)
end
-- A root's distance to the edge, negative over the water (the nearest grid place wet); nil before the edge is built.
local function edgeDist(x, z)
    if not EDGE or #EDGE.pts == 0 then return nil end
    local best = math.huge
    for _, q in ipairs(EDGE.pts) do
        local d = (q[1] - x) ^ 2 + (q[2] - z) ^ 2
        if d < best then best = d end
    end
    best = math.sqrt(best)
    local i = math.floor((x - EDGE.x0) / EDGE.step + 0.5)
    local j = math.floor((z - EDGE.z0) / EDGE.step + 0.5)
    if i >= 0 and j >= 0 and i < EDGE.nx and j < EDGE.nz and (EDGE.depth[j * EDGE.nx + i] or -1) > 0 then
        best = -best
    end
    return best
end
local function edgeText(x, z)
    local d = edgeDist(x, z)
    return d and string.format("%.2f", d) or "?"
end

-- Over a ride or a whistle: the game's water on her, her root over the pond's water, her nearest to its edge.
local function waterTrack()
    return { maxDepth = 0, inTicks = 0, wetTicks = 0, deepest = nil, nearest = nil, speedMax = 0, nearSpeed = 0 }
end
local function trackStep(t, a)
    local wi, wd = agroWater(a)
    if wi ~= 0 then
        t.inTicks = t.inTicks + 1
        if wd > t.maxDepth then t.maxDepth, t.deepest = wd, { a.x, a.y, a.z } end
    end
    t.speedMax = math.max(t.speedMax, a.speed)
    local d = edgeDist(a.x, a.z)
    if d then
        if d < 0 then t.wetTicks = t.wetTicks + 1 end
        if not t.nearest or d < t.nearest[4] then
            t.nearest = { a.x, a.y, a.z, d }
            t.nearSpeed = a.speed
        end
    end
end
local function trackLine(name, t)
    return string.format("%s: in the game's water %d ticks, deepest %.2f%s; her root over the pond's water %d ticks; "
        .. "nearest the water's edge %s; top speed %.3f", name, t.inTicks, t.maxDepth, t.deepest and string.format(
        " at (%.2f, %.2f, %.2f)", t.deepest[1], t.deepest[2], t.deepest[3]) or "", t.wetTicks, t.nearest and
        string.format("%.2f at (%.2f, %.2f, %.2f), speed %.3f there", t.nearest[4], t.nearest[1], t.nearest[2],
        t.nearest[3], t.nearSpeed) or "never measured", t.speedMax)
end

-- Which way the stick's left and right turn her: +1 when lx > 0 raises her yaw. Learned on the first turn.
local TURN = plan.turn_sign
local function turnStick(off, full)
    local s = TURN or 1
    local m = full and 1 or math.max(0.25, math.min(1, math.abs(off) / 20))
    return s * (off > 0 and 1 or -1) * m
end
-- Turned to face (tx, tz) at a trot: two kicks 20 ticks apart and the stick's side with the stick forward until she
-- is within 12 degrees of it (at a stand or a walk the stick's side barely turns her: 8 degrees in 360 ticks, none
-- in 600 at the walk's start); a walk ride (`walk`) then pulls the stick back until she slows to a walk. -> the
-- kicks it took (0 when she already faced it), nil when she never came round.
local function faceTarget(name, tx, tz, walk)
    local a = agro.state()
    local off = headingOff(a, tx, tz)
    if math.abs(off) <= 12 then return 0 end
    for i = 1, 300 do
        if i == 1 or i == 21 then colossus.press("cross", 4) end
        a = agro.state()
        off = headingOff(a, tx, tz)
        if math.abs(off) <= 12 then
            say("%s: faces the target after %d ticks of a turn at speed %.3f (%.1f degrees off, yaw %.1f) at (%.2f, "
                .. "%.2f), %s from the edge", name, i - 1, a.speed, off, a.yaw, a.x, a.z, edgeText(a.x, a.z))
            if walk then
                for j = 1, 120 do
                    colossus.sticks { ly = 1, ticks = 2 }
                    coroutine.yield()
                    a = agro.state()
                    if a.speed <= 1.1 then
                        say("%s: slowed to %.3f after %d ticks of the stick pulled back", name, a.speed, j)
                        break
                    end
                end
            end
            return 2
        end
        colossus.sticks { lx = turnStick(off, true), ly = -1, ticks = 2 }
        coroutine.yield()
    end
    colossus.sticks { ticks = 1 }
    say("%s: not facing the target after 300 ticks of a turn at a trot (%.1f degrees off)", name, off)
    return nil
end

local results = {}
local function ride(r)
    local fx, fz, tx, tz = r.from[1], r.from[2], r.to[1], r.to[2]
    local yaw = math.deg(math.atan(tx - fx, tz - fz))
    local kicks = r.kicks or 3
    say("RIDE %s from tick %d: (%.2f, %.2f) toward (%.2f, %.2f), heading %.0f, %d kick(s)", r.name, tick, fx, fz, tx,
        tz, yaw, kicks)
    goTo(fx - 3 * math.sin(math.rad(yaw)), fz - 3 * math.cos(math.rad(yaw)), yaw)
    steadyPlay(30)
    local g0 = placed.ground(fx, fz, 40)
    agro.place(fx, (g0 or 0) + 0.5, fz, yaw)
    wait(60)
    if not mountUp(yaw) then
        agroLine(r.name .. " not mounted")
        check(r.name .. ": mounted", false)
        return
    end
    local a = agroLine(r.name .. " mounted")
    say("%s: mounted %.1f degrees off the bearing (placed facing it)", r.name, headingOff(a, tx, tz))
    wait(30)
    local kicked = faceTarget(r.name, tx, tz, kicks == 1)
    if not kicked then check(r.name .. ": turned to face the pond", false) end
    local more = kicks - (kicked or 1)
    if kicked == 2 and kicks == 1 then more = 0 end
    local t = waterTrack()
    local closest, still = math.huge, 0
    for i = 1, r.ticks do
        if i % 20 == 1 and more * 20 >= i then colossus.press("cross", 4) end
        local off = headingOff(agro.state(), tx, tz)
        colossus.sticks { lx = math.abs(off) > 2 and turnStick(off) or 0, ly = -1, ticks = 2 }
        coroutine.yield()
        a = agro.state()
        trackStep(t, a)
        still = a.speed < 0.2 and still + 1 or 0
        if r.arrive and still >= 60 then -- she sometimes rears at a kick and then stands
            say("%s +%d: she stands at (%.2f, %.2f); kicked on", r.name, i, a.x, a.z)
            more = math.floor(i / 20) + 1 + kicks
            still = 0
        end
        closest = math.min(closest, math.sqrt((a.x - tx) ^ 2 + (a.z - tz) ^ 2))
        if r.arrive and closest <= r.arrive then break end
        if i % 10 == 0 then
            agroLine(string.format("%s +%d (%.1f off, %s from the edge)", r.name, i, headingOff(a, tx, tz),
                edgeText(a.x, a.z)))
        end
    end
    colossus.sticks { ly = 1, ticks = 120 }
    wait(120)
    colossus.sticks { ticks = 1 }
    agroLine(r.name .. " stopped")
    say("RIDE %s: %s", r.name, trackLine(r.name, t))
    if r.arrive then
        check(r.name .. ": she gets there", closest <= r.arrive, string.format("within %.2f of it", closest))
    end
    -- the dismount where she stopped (pressed again while he still rides)
    colossus.press("triangle", 4)
    local modes, lastM = {}, nil
    for i = 1, 240 do
        coroutine.yield()
        local p = pl()
        if i % 60 == 0 and p.mode:find("RIDING") then colossus.press("triangle", 4) end
        if p.mode ~= lastM then
            modes[#modes + 1] = string.format("%d:%s(%.2f,%.2f,%.2f)", i, p.mode, p.x, p.y, p.z)
            lastM = p.mode
        end
    end
    local p = pl()
    local gp = placed.ground(p.x, p.z, p.y + 3)
    say("RIDE %s: dismount modes %s; ends at (%.2f, %.2f, %.2f) %s hp %.0f, %.2f over the ground", r.name,
        table.concat(modes, " "), p.x, p.y, p.z, p.mode, p.hp, p.y - (gp or -999))
    results[r.name] = t
    return t
end

local function whistle(w)
    say("WHISTLE %s from tick %d: the player at (%.2f, %.2f), Agro at (%.2f, %.2f)", w.name, tick, w.player[1],
        w.player[2], w.agro[1], w.agro[2])
    local yaw = math.deg(math.atan(w.agro[1] - w.player[1], w.agro[2] - w.player[2]))
    goTo(w.player[1], w.player[2], yaw)
    steadyPlay(30)
    local g = placed.ground(w.agro[1], w.agro[2], 40)
    agro.place(w.agro[1], (g or 0) + 0.5, w.agro[2], yaw + 180)
    wait(60)
    death(true)
    local ok, err = pcall(agro.call)
    if not ok then say("%s: agro.call: %s", w.name, tostring(err)) end
    local t = waterTrack()
    local nearP = math.huge
    for i = 1, w.ticks do
        coroutine.yield()
        local a = agro.state()
        trackStep(t, a)
        nearP = math.min(nearP, math.sqrt((a.x - w.player[1]) ^ 2 + (a.z - w.player[2]) ^ 2))
        if i % 15 == 0 then agroLine(string.format("%s +%d (%s from the edge)", w.name, i, edgeText(a.x, a.z))) end
    end
    say("WHISTLE %s: %s; nearest him %.2f", w.name, trackLine(w.name, t), nearP)
    results[w.name] = t
    return t
end

-- The effects' water queries and particles, per view.
local acc = {}
local function bump(k) acc[k] = (acc[k] or 0) + 1 end
local surfQ = {}
hook.observe("GetWaterSurfacePositionY", function(cs)
    local p = pl()
    for i = 1, #cs do
        local c = cs[i]
        local pa = addr(c.posQuad)
        if pa ~= 0 and p then
            local x, y, z = mem.read_f32(pa), mem.read_f32(pa + 4), mem.read_f32(pa + 8)
            if math.abs(x - p.x) < 6 and math.abs(z - p.z) < 6 then
                local oy = (c.ret or 0) ~= 0 and addr(c.out) ~= 0 and mem.read_f32(addr(c.out)) or nil
                bump(string.format("surfaceY near him ret %d", c.ret or -1))
                if #surfQ < 12 then
                    surfQ[#surfQ + 1] = string.format("(%.2f,%.2f,%.2f) %.1f..%.1f -> %s", x, y, z, c.rayStartY or 0,
                        c.rayEndY or 0, oy and string.format("%.3f", oy) or "none")
                end
            end
        end
    end
end, 2048)
-- The display layer each particle effect draws in, as particleEffectDispatch picks it: 19 for orient type 4 (flat,
-- turned on the XY axis), else 11, or 18 / 21 by the sheet's layer select and the display gate.
hook.observe("particleEffectDispatch", function(cs)
    local gate = u32("particleDispGate")
    for i = 1, #cs do
        local head = addr(cs[i].emitterRef)
        if head ~= 0 then
            local idx = mem.read_u32(head + 0x10 + 0x118)
            local cls = mem.read_u32(mem.read_u32(head) + 0x48)
            local orient = mem.read_u32(mem.read_u32(cls + 0xD4) + idx * 0x1BC + 0xC)
            local sel, mode = mem.read_u32(cls + 0xC4), mem.read_u32(cls + 0xC0)
            local layer = 11
            if orient == 4 then
                layer = 19
            elseif gate == 0 then
                if sel == 0 then layer = 18 end
            elseif sel == 1 then
                layer = 18
            elseif sel == 2 then
                layer = 21
            end
            local shown = not ((mode == 1 and gate == 0) or (mode == 2 and gate == 1))
            bump(string.format("particle dispatch layer %d (orient %d, select %d, gate mode %d, gate %d)%s", layer,
                orient, sel, mode, gate, shown and "" or " not drawn"))
        end
    end
end, 2048)
for _, n in ipairs({ "create_and_boot_particle_geodisp", "animeTableKickEffKind" }) do
    hook.observe(n, function(cs) for _ = 1, #cs do bump(n) end end, 1024)
end
-- The particle rows kicked (SequenceKickParticle's row: an _SParticleSheetData record, its name string at +0x24), by
-- name, with the ticks of the view each was kicked at; each row's surface settings logged once: its main LOD (+0x48)
-- heightSnapMode (+0xC8: 1 lays every card on the surface its emitter found), layer select, emitters (+0xD0, +0xD4,
-- 0x1BC each) with their orient, attach, count, endless, rate, life, size and ceiling / floor modes (3: the surface).
local function cstr(a)
    if a == 0 then return "" end
    local t = {}
    for i = 0, 63 do
        local ch = mem.read_u8(a + i)
        if ch == 0 then break end
        t[#t + 1] = string.char(ch)
    end
    return table.concat(t)
end
local rowNames, rowLogged, kickTicks = {}, {}, {}
local viewTick = 0
local function rowName(r)
    if not rowNames[r] then rowNames[r] = cstr(mem.read_u32(r + 0x24)) end
    return rowNames[r]
end
local function rowInfo(r, name)
    if rowLogged[r] then return end
    rowLogged[r] = true
    local lod = mem.read_u32(r + 0x48)
    if lod == 0 then
        say("ROW %s: no main LOD", name)
        return
    end
    local n, eff = mem.read_u32(lod + 0xD0), mem.read_u32(lod + 0xD4)
    say("ROW %s 0x%08x: max live %d, height snap %d, layer select %d, display gate %d, %d emitter(s)", name, r,
        mem.read_u32(lod + 0x1C), mem.read_u32(lod + 0xC8), mem.read_u32(lod + 0xC4), mem.read_u32(lod + 0xC0), n)
    for i = 0, math.min(n, 8) - 1 do
        local e = eff + i * 0x1BC
        say("ROW %s emitter %d: orient %d attach %d count %d endless %d rate %.2f life %.2f size %.3f grow %.4f "
            .. "speed %.2f ceiling mode %d (%.2f) floor mode %d (%.2f)", name, i + 1, mem.read_u32(e + 0xC),
            mem.read_u32(e), mem.read_u32(e + 4), mem.read_u32(e + 0x10), mem.read_f32(e + 0x1C),
            mem.read_f32(e + 0x24), mem.read_f32(e + 0x54), mem.read_f32(e + 0x5C), mem.read_f32(e + 0x3C),
            mem.read_u32(e + 0x15C), mem.read_f32(e + 0xB4), mem.read_u32(e + 0x160), mem.read_f32(e + 0x140))
    end
end
hook.observe("SequenceKickParticle", function(cs)
    for i = 1, #cs do
        local r = addr(cs[i].particleId)
        if r ~= 0 then
            local name = rowName(r)
            rowInfo(r, name)
            bump("SequenceKickParticle " .. name)
            local t = kickTicks[name] or {}
            kickTicks[name] = t
            t[#t + 1] = viewTick
        end
    end
end, 1024)
local function flushFx(name)
    local keys = {}
    for k in pairs(acc) do keys[#keys + 1] = k end
    table.sort(keys)
    for _, k in ipairs(keys) do say("FX %s: %s x%d", name, k, acc[k]) end
    for _, s in ipairs(surfQ) do say("FX %s: surface query %s", name, s) end
    keys = {}
    for k in pairs(kickTicks) do keys[#keys + 1] = k end
    table.sort(keys)
    for _, k in ipairs(keys) do
        local t = kickTicks[k]
        local shown = {}
        for j = 1, math.min(#t, 40) do shown[j] = tostring(t[j]) end
        say("FX %s: kicks of %s at ticks %s%s", name, k, table.concat(shown, " "), #t > 40 and " ..." or "")
    end
    acc, surfQ, kickTicks = {}, {}, {}
end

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
    say("cam %s %d: the camera at (%.2f, %.2f, %.2f); the player at (%.2f, %.2f, %.2f) %s; sticks %s", v.name, i,
        cam[0], cam[1], cam[2], p.x, p.y, p.z, p.mode, t and string.format("r %.1f,%.1f l %.1f,%.1f", t.rx or 0,
        t.ry or 0, t.lx or 0, t.ly or 0) or "none")
end
local function stickHeading(wx, wz, ticks, scale, t)
    local cam = cell.gcGlobalVar.cameraPos
    local p = pl()
    local fx, fz = p.x - cam[0], p.z - cam[2]
    local fl = math.max(0.001, math.sqrt(fx * fx + fz * fz))
    fx, fz = fx / fl, fz / fl
    local fwd = wx * fx + wz * fz
    local side = wx * fz - wz * fx
    local m = math.max(0.001, math.abs(fwd), math.abs(side)) / (scale or 1)
    colossus.sticks { lx = side / m, ly = -fwd / m, rx = t and t.rx or 0, ry = t and t.ry or 0, ticks = ticks }
end

-- The free camera on (tx, ty, tz) as `c` places it (the header); returns the pose set.
local function aim(tx, ty, tz, c)
    local yr = math.rad(c.yaw or 0)
    local cx, cz = tx + (c.back or 5) * math.sin(yr), tz + (c.back or 5) * math.cos(yr)
    local cy = (c.base or POND.y) + (c.up or 2.5)
    local look = math.deg(math.atan(tx - cx, tz - cz))
    local pitch = math.deg(math.atan(ty - cy, math.sqrt((tx - cx) ^ 2 + (tz - cz) ^ 2)))
    workbench.camera { x = cx, y = cy, z = cz, yaw = look, pitch = pitch }
    return cx, cy, cz, look, pitch
end
local function freeCam(on)
    local ok, r = pcall(workbench.free_camera, on)
    if not ok then say("free camera: %s", tostring(r)) end
end

-- A body of the probe's own for one view (`body`: a box, its surface model EPISODE_WATER from beach_episode's group or
-- none): added first, the view taken once its surface stands, removed after.
local function probeBody(b)
    local spec = { x = b.x, z = b.z, w = b.w, d = b.d, y = b.y, bed = "lake" }
    if b.surface then
        spec.surface = { object = b.object or "EPISODE_WATER", group = b.group or "beach_episode/water",
            lake = "avion" }
    end
    water.add(b.name, spec)
    for _ = 1, 900 do
        local up = not b.surface
        for _, l in ipairs(water.list()) do
            if l.mod == "beach_water_probe" and l.name == b.name and l.surface and l.surface ~= "" then up = true end
        end
        if up then break end
        coroutine.yield()
    end
    -- `placed`: the same model placed with placed.add over a body with no surface (uniform scale): it draws, and the
    -- body publishes no reflection plane
    if b.placed then
        b.placedId = placed.add { object = "EPISODE_WATER", group = "beach_episode/water", x = b.x, y = b.y - 0.03,
            z = b.z, scale = b.placed }
        wait(120)
    end
    say("BODY %s: a box %.1f x %.1f at (%.1f, %.1f), surface %.2f, %s", b.name, b.w, b.d, b.x, b.z, b.y,
        b.surface and ("with " .. (b.object or "EPISODE_WATER")) or b.placed and string.format(
            "EPISODE_WATER placed apart (scale %.1f, %s)", b.placed, tostring(b.placedId)) or "no surface model")
end

-- The game's particle records in use now (800 in all): the frame's cards, every effect's.
local function cardsInUse()
    local ok, pool = pcall(effect.pool)
    return ok and pool and (800 - pool.free_particles) or -1
end
local function spread(t)
    if #t == 0 then return "none" end
    local c = {}
    for i, v in ipairs(t) do c[i] = v end
    table.sort(c)
    return string.format("median %d, max %d", c[math.floor((#c + 1) / 2)], c[#c])
end

local function view(v)
    while tick < (v.start_at or 0) do coroutine.yield() end
    acc, surfQ, kickTicks, viewTick = {}, {}, {}, 0
    local cards = {}
    if v.body then probeBody(v.body) end
    if v.drop or v.swim then
        -- from dry ground at `from` (a place in the water is never the steady standing play waits for), or straight
        -- over the water (`surface`: a game lake's, its streamed bed answering first)
        if v.from then
            goTo(v.from[1], v.from[2], v.yaw)
            steadyPlay(30)
        else
            death(false)
            for i = 1, 1800 do
                colossus.place_player(v.at[1], (v.surface or POND.y) + 30, v.at[2], v.yaw)
                coroutine.yield()
                if i >= 60 and placed.ground(v.at[1], v.at[2], (v.surface or POND.y) + 20) then break end
            end
        end
        local y0 = (v.surface or POND.y) + (v.drop or 1.0)
        for _ = 1, 10 do
            colossus.place_player(v.at[1], y0, v.at[2], v.yaw)
            coroutine.yield()
        end
        death(true)
    else
        goTo(v.at[1], v.at[2], v.yaw, nil, v.top)
        steadyPlay(30)
        death(true)
        if (v.walk or 0) > 0 then
            local yr = math.rad(v.yaw)
            stickHeading(math.sin(yr), math.cos(yr), v.walk, v.speed or 1.0)
            wait(v.walk)
            colossus.sticks { ticks = 1 }
            wait(60)
        end
    end
    local p = pl()
    local cam = cell.gcGlobalVar.cameraPos
    say("VIEW %s from tick %d: the player at (%.2f, %.2f, %.2f) %s, the camera at (%.2f, %.2f, %.2f)", v.name, tick,
        p.x, p.y, p.z, p.mode, cam[0], cam[1], cam[2])
    local last
    local trace = {}
    if v.cam then freeCam(true) end
    for i = 1, v.hold do
        viewTick = i
        p = pl()
        if v.cam then
            local cx, cy, cz = aim(p.x, p.y, p.z, v.cam)
            if i % 30 == 1 then
                say("VIEW %s %d: the free camera at (%.2f, %.2f, %.2f) on him at (%.2f, %.2f, %.2f)", v.name, i, cx,
                    cy, cz, p.x, p.y, p.z)
            end
        end
        local t = turnAt(v, i)
        local s0 = v.start or 30
        if v.to and not v.swim then
            -- on foot: one hold of the stick toward `to` (as the look probe's walk), then the stick let go
            if i == s0 + 1 then
                local dx, dz = v.to[1] - p.x, v.to[2] - p.z
                local dl = math.max(0.001, math.sqrt(dx * dx + dz * dz))
                stickHeading(dx / dl, dz / dl, v.hold - 60 - s0, v.speed or 1.0)
            elseif i == v.hold - 60 then
                colossus.sticks { ticks = 1 }
            end
        elseif v.to and i > s0 and i < v.hold - 60 then
            local dx, dz = v.to[1] - p.x, v.to[2] - p.z
            local dl = math.sqrt(dx * dx + dz * dz)
            if dl > 0.8 then
                stickHeading(dx / dl, dz / dl, 2, v.speed or 0.6, t)
            else
                colossus.sticks { rx = t and t.rx or 0, ry = t and t.ry or 0, ticks = 1 }
            end
        else
            colossus.sticks { lx = t and t.lx or 0, ly = t and t.ly or 0, rx = t and t.rx or 0, ry = t and t.ry or 0,
                ticks = 1 }
        end
        if p.mode ~= last then
            trace[#trace + 1] = string.format("%d:%s(%.2f,%.2f,%.2f)", i, p.mode, p.x, p.y, p.z)
            last = p.mode
        end
        cards[#cards + 1] = cardsInUse()
        -- the game's underwater flag (the particles' display gate) against the camera's height over the surface
        local fp = addr(game.call.getFogUnderWater())
        local flag = fp ~= 0 and mem.read_u32(fp) or -1
        local camY = cell.gcGlobalVar.cameraPos[1] - (v.surface or POND.y)
        bump(string.format("underwater flag %d with the camera %+.1f over the surface", flag,
            math.floor(camY * 5 + 0.5) / 5))
        if i % 30 == 0 then
            local w = water.state()
            camLine(v, i)
            say("water %s %d: in water %s, surface %s, depth %s, body %s", v.name, i, tostring(w.in_water),
                tostring(w.surface), tostring(w.depth), tostring(w.body))
        end
        coroutine.yield()
    end
    if v.cam then freeCam(false) end
    colossus.sticks { ticks = 1 }
    say("VIEW %s end tick %d: modes %s", v.name, tick, table.concat(trace, " "))
    say("VIEW %s: particle records in use a tick %s", v.name, spread(cards))
    flushFx(v.name)
    if v.body then
        if v.body.placedId then placed.restore(v.body.placedId) end
        water.remove(v.body.name)
        wait(60)
    end
end

-- Beach Episode's ball and its rings, wake and splash on the pond. Each `balls`
-- phase puts the ball at `at` (`drop`: its lowest point that far over the pond's surface; `float`: floating on it;
-- else `lift` over the ground there) with velocity `v` and `water_fx` (default 1), and follows it for `ticks`: every
-- step's water effects (ball.state's fx) against the ball's centre and the surface it floats on, the particle records
-- in use, and in `expect` the kinds it must make (at least n) or must not (0). The player watches from `watch`
-- ([x, z, yaw]), walking `walk` ticks toward the yaw first so the camera comes round behind him.
-- `same`: the ball goes on from the last phase, not put anywhere; `dry_after`: none once it has left the water.
-- `out`: it rolls up the bank and out of the pond: it ends out of the water, on the ground, at least `out` of the way
-- from the pond's centre to its outline along its own ray, having met no wall in the phase; its lowest point's
-- greatest height over the ground once out of the water is logged (a roll, not a leap). `into`: [x, z, r], it
-- ends afloat within r of there. `stays`: the bank turns it back (a wall met, or it rolls back): it ends in the
-- water. `pusher` = {from: [x, z], ticks, speed, hold}: the
-- player is put on the ground at `from` (in the shallows; the teleport held `hold` ticks, default 3, and he stands
-- until 70 ticks have passed) before the ball, and walks with the stick from there toward the ball's place and on for
-- `ticks`: the ball is his push's alone; with `swim` he is put in the water at its surface there, and swims; with
-- `steer` he keeps behind a ball that drifts sideways off his line.
-- `turn`: "rolls": afloat, its drawn object turns as it travels, forward about the axis across its way, and the turn
-- dies away with its speed; "still": floating in place it hardly turns (turnStep, turnCheck below).
local BALL = "beach_episode/ball"
local function pondShare(x, z)
    local dx, dz = x - POND.x, z - POND.z
    local far, a = 0, POND.outline[#POND.outline]
    for _, b in ipairs(POND.outline) do -- the ray's last crossing of the outline
        local ex, ez = b[1] - a[1], b[2] - a[2]
        local det = ex * dz - ez * dx
        if det ~= 0 then
            local ax, az = a[1] - POND.x, a[2] - POND.z
            local t, u = (ex * az - ez * ax) / det, (dx * az - dz * ax) / det
            if u >= 0 and u <= 1 and t > far then far = t end
        end
        a = b
    end
    return far > 0 and 1 / far or 0
end
local function qmul(a, b)
    return { a[4] * b[1] + a[1] * b[4] + a[2] * b[3] - a[3] * b[2],
        a[4] * b[2] - a[1] * b[3] + a[2] * b[4] + a[3] * b[1],
        a[4] * b[3] + a[1] * b[2] - a[2] * b[1] + a[3] * b[4], a[4] * b[4] - a[1] * b[1] - a[2] * b[2] - a[3] * b[3] }
end
-- A tick afloat (in the water, off the bed) from ball state `a` to `b`: the turn of the drawn object read back from
-- the game, its share about the axis across the travel (up x travel), and the travel over the radius.
local function turnStep(t, a, b)
    if not (a.turn and b.turn and a.in_water and b.in_water) or a.on_ground or b.on_ground then return end
    local d = qmul(b.turn, { -a.turn[1], -a.turn[2], -a.turn[3], a.turn[4] })
    local w = d[4] < 0 and -1 or 1
    local n = math.sqrt(d[1] ^ 2 + d[2] ^ 2 + d[3] ^ 2)
    local ang = 2 * math.atan(n, w * d[4])
    t.ticks, t.angle = t.ticks + 1, t.angle + ang
    t.spin = math.max(t.spin, b.spin)
    local dx, dz = b.x - a.x, b.z - a.z
    local go = math.sqrt(dx * dx + dz * dz)
    t.travel = t.travel + go / b.radius
    if go > 1e-6 and n > 1e-9 then
        local along = w * (d[1] * dz - d[3] * dx) / (n * go)
        t.forward = t.forward + ang * along
        if b.speed > 0.5 then t.axis = math.min(t.axis or 1, along) end
    end
end
local function turnCheck(bp, t, s)
    local detail = string.format("%d ticks afloat: turned %.3f rad, %.3f of it forward about the axis across its way, "
        .. "travel over radius %.3f; that axis against the turn's at least %s while faster than 0.5; spin at most "
        .. "%.3f, %.3f at the end at speed %.3f", t.ticks, t.angle, t.forward, t.travel, t.axis and
        string.format("%.3f", t.axis) or "-", t.spin, s.spin, s.speed)
    if bp.turn == "still" then
        check("BALL " .. bp.name .. ": hardly turns", t.ticks > 0 and t.angle < 0.1, detail)
    else
        check("BALL " .. bp.name .. ": turns as it goes", t.travel > 1 and t.forward > 0.7 * t.travel and
            t.angle < 1.3 * t.travel and (t.axis or 0) > 0.95, detail)
        check("BALL " .. bp.name .. ": and the turn dies away with its speed", t.spin > 1 and
            s.spin < 1.5 * s.speed / s.radius + 0.05, string.format("spin %.3f, speed over radius %.3f at the end",
            s.spin, s.speed / s.radius))
    end
end
local function ballPhase(bp)
    if bp.watch then
        goTo(bp.watch[1], bp.watch[2], bp.watch[3] or 270)
        steadyPlay(30)
        death(true)
        if (bp.walk or 0) > 0 then
            -- a few steps toward his yaw bring the game camera round behind him (it stays put on a teleport)
            local yr = math.rad(bp.watch[3] or 270)
            stickHeading(math.sin(yr), math.cos(yr), bp.walk, bp.speed or 0.5)
            wait(bp.walk)
            colossus.sticks { ticks = 1 }
            wait(60)
        end
    end
    -- `start_at`: the phase waits for this probe tick, so a frame capture's window (AOM_SHOT_FRAMES) holds it
    while tick < (bp.start_at or 0) do coroutine.yield() end
    local pushDir
    if bp.pusher then
        local f = bp.pusher.from
        local dx, dz = bp.at[1] - f[1], bp.at[2] - f[2]
        local dl = math.max(0.001, math.sqrt(dx * dx + dz * dz))
        pushDir = { dx / dl, dz / dl }
        death(false)
        local gy = placed.ground(f[1], f[2], POND.y + 5) or POND.y
        -- a few ticks only: each tick of a teleport into the water kicks his standing ripples again (shorePhase)
        local hold = bp.pusher.hold or 3
        for _ = 1, hold do
            colossus.place_player(f[1], bp.pusher.swim and POND.y - 0.3 or gy + 0.2, f[2], math.deg(math.atan(dx, dz)))
            coroutine.yield()
        end
        wait(70 - math.min(hold, 40))
        death(true)
        local p = pl()
        say("BALL %s: the player at (%.2f, %.2f, %.2f) %s, the ground %.2f under the surface", bp.name, p.x, p.y, p.z,
            p.mode, POND.y - gy)
    end
    local s = ball.state(BALL)
    if not s then
        check("BALL " .. bp.name .. ": the ball is there", false)
        return
    end
    if not bp.same then
        local r = s.radius
        local x, z = bp.at[1], bp.at[2]
        local y
        if bp.drop then
            y = POND.y + r + bp.drop
        elseif bp.float then
            y = POND.y + r - 0.265 * r / 0.6
        else
            y = (placed.ground(x, z, POND.y + 20) or POND.y) + r + (bp.lift or 0)
        end
        local v = bp.v or { 0, 0, 0 }
        ball.set(BALL, { x = x, y = y, z = z, vx = v[1], vy = v[2], vz = v[3], water_fx = bp.water_fx or 1 })
    end
    say("BALL %s from tick %d", bp.name, tick)
    local n = { ring = 0, wake = 0, splash = 0 }
    local skipped0 = s.fx_skipped or 0
    local walls0 = s.walls or 0
    local lastStep, steps, firstWet, lastWet, lastFx = nil, 0, nil, nil, nil
    local dry, offSurface, offEmitter, offBall, maxScale, minScale = 0, 0, 0, 0, 0, 99
    local perTick, timeline, cards, live, gaps = {}, {}, {}, {}, {}
    local lastWakeAt
    local outLift, outAt, path = 0, nil, {}
    local turned = { ticks = 0, angle = 0, forward = 0, travel = 0, spin = 0 }
    if bp.cam then freeCam(true) end
    for i = 1, bp.ticks do
        if pushDir then
            if i <= bp.pusher.ticks then
                local dx, dz = pushDir[1], pushDir[2]
                if bp.pusher.steer then
                    local b, p = ball.state(BALL), pl()
                    local side = (b.z - p.z) * dx - (b.x - p.x) * dz
                    dx, dz = dx - 1.5 * side * dz, dz + 1.5 * side * dx
                    local l = math.sqrt(dx * dx + dz * dz)
                    dx, dz = dx / l, dz / l
                end
                stickHeading(dx, dz, 2, bp.pusher.speed or 1.0)
            elseif i == bp.pusher.ticks + 1 then
                colossus.sticks { ticks = 1 }
                local p = pl()
                say("BALL %s %d: the stick let go; the player at (%.2f, %.2f, %.2f) %s", bp.name, i, p.x, p.y, p.z,
                    p.mode)
            end
        end
        if bp.cam then
            local b = ball.state(BALL)
            local cx, cy, cz = aim(b.x, b.y, b.z, bp.cam)
            if i % 30 == 1 then
                say("BALL %s %d: the free camera at (%.2f, %.2f, %.2f) on the ball at (%.2f, %.2f, %.2f)", bp.name, i,
                    cx, cy, cz, b.x, b.y, b.z)
            end
        end
        local before = ball.state(BALL)
        coroutine.yield()
        s = ball.state(BALL)
        turnStep(turned, before, s)
        if before.in_water and s.on_ground and not before.on_ground then
            say("BALL %s %d: from afloat onto the ground, spin %.2f to %.2f, speed over radius %.2f to %.2f", bp.name,
                i, before.spin, s.spin, before.speed / s.radius, s.speed / s.radius)
        end
        if lastWet and not s.in_water then
            outAt = outAt or i
            if s.ground then
                outLift = math.max(outLift, (s.y - s.ground) * math.cos(math.rad(s.slope or 0)) - s.radius)
            end
        end
        if (bp.out or bp.stays or bp.trace) and i % 10 == 0 and #path < 30 then
            path[#path + 1] = string.format("%d:(%.2f,%.2f,%.2f)%s%s", i, s.x, s.y, s.z, s.in_water and "w" or "",
                s.on_ground and "g" or "")
        end
        if s.in_water then
            firstWet = firstWet or i
            lastWet = i
        end
        if s.fx_step ~= lastStep then
            lastStep = s.fx_step
            steps = steps + 1
            local k = #s.fx
            perTick[k] = (perTick[k] or 0) + 1
            for _, f in ipairs(s.fx) do
                n[f.kind] = (n[f.kind] or 0) + 1
                lastFx = i
                if not s.in_water then dry = dry + 1 end
                offBall = math.max(offBall, math.sqrt((f.x - s.x) ^ 2 + (f.z - s.z) ^ 2))
                if s.surface then offSurface = math.max(offSurface, math.abs(f.y - s.surface)) end
                if f.surface and s.surface then
                    offEmitter = math.max(offEmitter, math.abs(f.surface - s.surface))
                elseif s.surface then
                    offEmitter = math.huge
                end
                maxScale, minScale = math.max(maxScale, f.scale), math.min(minScale, f.scale)
                if f.kind == "wake" then
                    if lastWakeAt then
                        gaps[#gaps + 1] = math.sqrt((f.x - lastWakeAt[1]) ^ 2 + (f.z - lastWakeAt[2]) ^ 2)
                    end
                    lastWakeAt = { f.x, f.z }
                end
                if #timeline < 60 then
                    timeline[#timeline + 1] = string.format("%d:%s(%.2f,%.3f,%.2f)%s x%.2f", i, f.kind, f.x, f.y, f.z,
                        f.surface and string.format(" found %.3f", f.surface) or " found none", f.scale)
                end
            end
        end
        cards[#cards + 1] = cardsInUse()
        live[#live + 1] = s.fx_live
        if i % 30 == 0 then
            say("BALL %s %d: (%.2f, %.3f, %.2f) speed %.2f, in water %s, depth %s, surface %s; ripples %d wakes %d "
                .. "splashes %d, its cards alive %d, particle records in use %d", bp.name, i, s.x, s.y, s.z, s.speed,
                tostring(s.in_water), s.depth and string.format("%.3f", s.depth) or "-",
                s.surface and string.format("%.3f", s.surface) or "-", s.ripples, s.wakes, s.splashes, s.fx_live,
                cards[#cards])
        end
    end
    local ticks = {}
    for k, c in pairs(perTick) do ticks[#ticks + 1] = string.format("%d effect(s) on %d steps", k, c) end
    table.sort(ticks)
    say("BALL %s: rings %d, wake cards %d, splashes %d over %d steps (%s); in the water ticks %s..%s; kicked out of "
        .. "the water %d; furthest from the ball's centre %.3f, from its surface %.4f, the emitter's surface off by "
        .. "%s; scale %.2f..%.2f", bp.name, n.ring, n.wake, n.splash, steps, table.concat(ticks, ", "),
        tostring(firstWet), tostring(lastWet), dry, offBall, offSurface, tostring(offEmitter),
        minScale > maxScale and 0 or minScale, maxScale)
    if #gaps > 0 then
        local g = {}
        for j, v in ipairs(gaps) do g[j] = string.format("%.2f", v) end
        say("BALL %s: wake cards apart %s", bp.name, table.concat(g, " "))
    end
    say("BALL %s: its cards alive a tick %s; particle records in use a tick %s; effects left out over the budget %d",
        bp.name, spread(live), spread(cards), (s.fx_skipped or 0) - skipped0)
    say("BALL %s: effects %s", bp.name, table.concat(timeline, " "))
    for kind, want in pairs(bp.expect or {}) do
        local got = n[kind] or 0
        check(string.format("BALL %s: %s %s", bp.name, kind, want == 0 and "none" or ("at least " .. want)),
            (want == 0 and got == 0) or (want > 0 and got >= want), string.format("%d", got))
    end
    if n.ring + n.wake + n.splash > 0 then
        check("BALL " .. bp.name .. ": every effect on the water at the ball", dry == 0 and offSurface < 0.02 and
            offEmitter < 0.02 and offBall < 0.01, string.format("out of the water %d, off the surface %.4f, the "
            .. "emitter's surface off %s, off the centre %.3f", dry, offSurface, tostring(offEmitter), offBall))
    end
    if bp.turn then turnCheck(bp, turned, s) end
    if bp.dry_after then
        check("BALL " .. bp.name .. ": none once it is out of the water", lastWet ~= nil and not s.in_water and
            (lastFx == nil or lastFx <= lastWet), string.format("last in the water at tick %s, last effect at tick "
            .. "%s; ends at (%.2f, %.3f, %.2f) on the ground %s", tostring(lastWet), tostring(lastFx), s.x, s.y, s.z,
            tostring(s.on_ground)))
    end
    if bp.cam then freeCam(false) end
    if bp.trace and not (bp.out or bp.stays) then say("BALL %s: path %s", bp.name, table.concat(path, " ")) end
    if bp.out or bp.stays then
        local share = pondShare(s.x, s.z)
        local walls = (s.walls or 0) - walls0
        say("BALL %s: path %s", bp.name, table.concat(path, " "))
        local detail = string.format("ends at (%.2f, %.3f, %.2f), %.2f of the way to the outline, in water %s, on the "
            .. "ground %s (slope %.1f), speed %.2f; walls met %d; out of the water from tick %s, its lowest point at most "
            .. "%.3f over the ground after", s.x, s.y, s.z, share, tostring(s.in_water), tostring(s.on_ground),
            s.slope or -1, s.speed, walls, tostring(outAt), outLift)
        if bp.out then
            check("BALL " .. bp.name .. ": rolls up the bank and out", not s.in_water and s.on_ground and
                share >= bp.out and walls == 0, detail)
        else
            check("BALL " .. bp.name .. ": the bank turns it back", s.in_water, detail)
        end
    end
    if bp.into then
        local d = math.sqrt((s.x - bp.into[1]) ^ 2 + (s.z - bp.into[2]) ^ 2)
        check("BALL " .. bp.name .. ": floats there", s.in_water and d <= bp.into[3], string.format("ends at (%.2f, "
            .. "%.3f, %.2f), %.2f from the place", s.x, s.y, s.z, d))
    end
end

-- The free camera held on `at` from `cam` for `hold` ticks (from each of `cams` in turn), the player put at `player`
-- ([x, z, yaw]) first, the ball at `ball` ([x, z], floating) and a body of the probe's own (`body`, as a view's, its
-- surface `object` from `group`) added, if given: a still view for a frame capture (the ponds' colour).
local function lookPhase(lk)
    if lk.body then probeBody(lk.body) end
    if lk.player then
        goTo(lk.player[1], lk.player[2], lk.player[3] or 0)
        steadyPlay(30)
        death(true)
    end
    if lk.ball then
        local s = ball.state(BALL)
        if s then
            ball.set(BALL, { x = lk.ball[1], y = POND.y + s.radius - 0.265 * s.radius / 0.6, z = lk.ball[2], vx = 0,
                vy = 0, vz = 0 })
        end
    end
    while tick < (lk.start_at or 0) do coroutine.yield() end
    freeCam(true)
    for k, cam in ipairs(lk.cams or { lk.cam }) do
        local cx, cy, cz, yaw, pitch = aim(lk.at[1], lk.at[2], lk.at[3], cam)
        say("LOOK %s %d from tick %d: the free camera at (%.2f, %.2f, %.2f) yaw %.1f pitch %.1f on (%.2f, %.2f, %.2f)",
            lk.name, k, tick, cx, cy, cz, yaw, pitch, lk.at[1], lk.at[2], lk.at[3])
        for _ = 1, lk.hold do
            aim(lk.at[1], lk.at[2], lk.at[3], cam)
            coroutine.yield()
        end
    end
    freeCam(false)
    say("LOOK %s end tick %d", lk.name, tick)
    if lk.body then
        water.remove(lk.body.name)
        wait(60)
    end
end

-- The game's particle records by user each tick (effect.pool(true)): every emitter up, grouped by its row and what it
-- follows (the player, Agro, another object, or a place). Per user over a phase: the ticks it was up, its records'
-- mean and most, its emitters' most, the first and last tick, and its place (the first emitter's) off the player.
local function playerObj()
    return addr(game.call.SCRGetFirstObj(struct.address(cell.gcGlobalVar, "playerGroup")))
end
local function census()
    return { ticks = 0, inUse = {}, his = {}, users = {}, mismatch = 0 }
end
local function censusStep(c, label)
    local ok, pool = pcall(effect.pool, true)
    if not ok or not pool or not pool.users then return end
    c.ticks = c.ticks + 1
    local used = 800 - pool.free_particles
    c.inUse[#c.inUse + 1] = used
    local pobj = playerObj()
    local a = agro.state()
    local p = pl()
    local sum, his = 0, 0
    local top = {}
    for _, u in ipairs(pool.users) do
        if u.owner == pobj and pobj ~= 0 then his = his + u.records end
        local who = u.owner == 0 and "a place" or (u.owner == pobj and "the player") or
            ((a and u.owner == a.obj) and "Agro") or string.format("object 0x%08x", u.owner)
        local key = string.format("%s on %s (attach %d)", u.name ~= "" and u.name or string.format("row 0x%08x", u.row),
            who, u.attach)
        local s = c.users[key]
        if not s then
            s = { max = 0, sum = 0, ticks = 0, em = 0, first = c.ticks, last = 0,
                off = p and string.format("(%.1f, %.1f, %.1f)", u.x - p.x, u.y - p.y, u.z - p.z) or "?" }
            c.users[key] = s
        end
        s.max = math.max(s.max, u.records)
        s.sum = s.sum + u.records
        s.ticks = s.ticks + 1
        s.em = math.max(s.em, u.emitters)
        s.last = c.ticks
        sum = sum + u.records
        if #top < 6 and u.records > 0 then top[#top + 1] = string.format("%s %d/%d", key, u.records, u.emitters) end
    end
    if sum ~= used then c.mismatch = c.mismatch + 1 end
    c.his[#c.his + 1] = his
    if c.ticks % 30 == 0 then
        say("CENSUS %s %d: %d records in use (%d held by the users counted); the player at (%.2f, %.2f, %.2f) %s; %s",
            label, c.ticks, used, sum, p and p.x or 0, p and p.y or 0, p and p.z or 0, p and p.mode or "?",
            table.concat(top, "; "))
    end
end
local pools = {}
local function censusEnd(c, label)
    say("CENSUS %s: %d ticks, records in use a tick %s, the player's own %s; %d tick(s) where the users' records did "
        .. "not add up to it", label, c.ticks, spread(c.inUse), spread(c.his), c.mismatch)
    local most, hisMost = 0, 0
    for _, v in ipairs(c.inUse) do most = math.max(most, v) end
    for _, v in ipairs(c.his) do hisMost = math.max(hisMost, v) end
    pools[label] = { most = most, his = hisMost, ticks = c.ticks }
    local keys = {}
    for k in pairs(c.users) do keys[#keys + 1] = k end
    table.sort(keys, function(x, y) return c.users[x].sum > c.users[y].sum end)
    for i, k in ipairs(keys) do
        local s = c.users[k]
        if i > 40 then break end
        say("CENSUS %s user %s: up %d ticks (%d..%d), records mean %.1f a tick of the phase, most %d, emitters most "
            .. "%d; first seen %s off the player", label, k, s.ticks, s.first, s.last, s.sum / math.max(1, c.ticks),
            s.max, s.em, s.off)
    end
end

-- A wading place of a game lake: rays every 15 degrees from `center`, 0.5 steps out to `reach` (default 160); on each
-- the depth (surface - ground) at every step. A wading place is a step 0.5 to 1.0 deep from which the ground rises out
-- of the water within 6 with no step between two samples over 0.6 (a slope, not a ledge); the nearest such is kept.
-- -> the place, the edge beyond it (where the ground first stands over the surface) and the ray's direction.
local function findWading(lk)
    local cx, cz, sy = lk.center[1], lk.center[2], lk.surface
    death(false)
    for i = 1, 1800 do
        colossus.place_player(cx, sy + 30, cz, 0)
        coroutine.yield()
        if i >= 60 and placed.ground(cx, cz, sy + 20) then break end
    end
    local best, rays, n = nil, {}, 0
    for k = 0, 23 do
        local ang = math.rad(k * 15)
        local dx, dz = math.sin(ang), math.cos(ang)
        local prof = {}
        local steps = math.floor((lk.reach or 160) / 0.5)
        for st = 1, steps do
            local g = terrain.ground(cx + dx * st * 0.5, cz + dz * st * 0.5, sy + 8)
            prof[st] = g and sy - g or nil
            n = n + 1
            if n % 160 == 0 then
                colossus.place_player(cx, sy + 30, cz, 0)
                coroutine.yield()
            end
        end
        local found, edge
        for st = 1, steps do
            local d = prof[st]
            if d and d >= 0.5 and d <= 1.0 then
                local ok = false
                for e = st + 1, math.min(steps, st + 12) do
                    local de, dp = prof[e], prof[e - 1]
                    if not de or not dp or math.abs(de - dp) > 0.6 then break end
                    if de < 0 then
                        ok, edge = true, e
                        break
                    end
                end
                if ok then
                    found = st
                    break
                end
            end
        end
        local firstDry
        for st = 1, steps do
            if prof[st] and prof[st] < 0 then
                firstDry = st
                break
            end
        end
        rays[#rays + 1] = string.format("%d:%s%s", k * 15, firstDry and string.format("dry from %.1f", firstDry * 0.5)
            or "no dry", found and string.format(", wading %.1f deep at %.1f", prof[found], found * 0.5) or "")
        if found and (not best or found < best.st) then
            best = { st = found, edge = edge, dx = dx, dz = dz, deg = k * 15 }
        end
    end
    say("WADING search from (%.1f, %.1f), surface %.2f: %s", cx, cz, sy, table.concat(rays, " "))
    if not best then return nil end
    local ax, az = cx + best.dx * best.st * 0.5, cz + best.dz * best.st * 0.5
    local ex, ez = cx + best.dx * best.edge * 0.5, cz + best.dz * best.edge * 0.5
    say("WADING found at bearing %d: (%.2f, %.2f), the water's edge at (%.2f, %.2f)", best.deg, ax, az, ex, ez)
    return { at = { ax, az }, from = { ex + best.dx * 4, ez + best.dz * 4 }, to = { ex + best.dx * 6, ez + best.dz * 6 } }
end

-- The player into the shallows and out onto a shore, the pool's users every tick from the phase's first tick.
-- `mode` "teleport": put standing at `at` (place_player held `hold` ticks, default 40, as the ball phases' pusher),
-- then walked toward `to` for `walk` ticks and left standing `stand` ticks. "walk_in": put on dry ground at `from`,
-- walked into the water toward `at` (until within 0.8 or `walk_in` ticks; the stick at `speed_in`, default 1: at 0.5
-- he barely moved), left standing there `stand_in` ticks, then out as above.
-- `out`: he must have swum on the way and end standing beyond the pond's outline. `lake`: the places found by findWading (a game lake's wading place).
local function shorePhase(sh)
    local at, to, from = sh.at, sh.to, sh.from
    local surface = sh.surface or POND.y
    if sh.lake then
        surface = sh.lake.surface
        local w = findWading(sh.lake)
        if not w then
            say("SHORE %s: no wading place found", sh.name)
            if sh.need then check("SHORE " .. sh.name .. ": a wading place found", false) end
            return
        end
        at, to, from = w.at, w.to, w.from
    end
    local mode = sh.mode or "teleport"
    acc, surfQ, kickTicks, viewTick = {}, {}, {}, 0
    local c = census()
    local trace, last = {}, nil
    local swam, outFrom, dryAt = false, nil, nil
    local function step(label)
        viewTick = viewTick + 1
        coroutine.yield()
        local p = pl()
        if p.mode ~= last then
            trace[#trace + 1] = string.format("%d:%s(%.2f,%.2f,%.2f)", viewTick, p.mode, p.x, p.y, p.z)
            last = p.mode
        end
        if p.mode:find("SWIM") then swam = true end
        if outFrom and not dryAt and pondShare(p.x, p.z) > 1 then dryAt = viewTick - outFrom end
        censusStep(c, sh.name)
        if viewTick % 30 == 0 then
            local w = water.state()
            say("water %s %d (%s): in water %s, surface %s, depth %s, body %s", sh.name, viewTick, label,
                tostring(w.in_water), tostring(w.surface), tostring(w.depth), tostring(w.body))
        end
    end
    local function heading(tx, tz)
        local p = pl()
        local dx, dz = tx - p.x, tz - p.z
        local dl = math.max(0.001, math.sqrt(dx * dx + dz * dz))
        return dx / dl, dz / dl, dl
    end
    if mode == "walk_in" then
        local dx, dz = at[1] - from[1], at[2] - from[2]
        goTo(from[1], from[2], math.deg(math.atan(dx, dz)))
        steadyPlay(30)
        death(true)
        acc, surfQ, kickTicks, viewTick = {}, {}, {}, 0
        c = census()
        local p = pl()
        say("SHORE %s from tick %d (walk_in): the player at (%.2f, %.2f, %.2f) %s, walking into the water to (%.2f, %.2f)",
            sh.name, tick, p.x, p.y, p.z, p.mode, at[1], at[2])
        for _ = 1, sh.walk_in or 240 do
            local hx, hz, dl = heading(at[1], at[2])
            if dl < 0.8 then break end
            stickHeading(hx, hz, 2, sh.speed_in or 1.0)
            step("in")
        end
        colossus.sticks { ticks = 1 }
        p = pl()
        local gy = placed.ground(p.x, p.z, p.y + 2)
        say("SHORE %s %d: stands in the water at (%.2f, %.2f, %.2f) %s, %.2f deep", sh.name, viewTick, p.x, p.y, p.z,
            p.mode, surface - (gy or surface))
        for _ = 1, sh.stand_in or 600 do step("standing in") end
    else
        local dx, dz = to[1] - at[1], to[2] - at[2]
        local yaw = math.deg(math.atan(dx, dz))
        death(false)
        local gy
        local hold = sh.hold or 40
        for i = 1, 1800 do
            gy = placed.ground(at[1], at[2], surface + 5)
            colossus.place_player(at[1], (gy or surface) + 0.2, at[2], yaw)
            if i >= hold and gy then break end
            step("placed")
        end
        step("placed")
        for _ = 1, 30 do step("let go") end
        death(true)
        local p = pl()
        say("SHORE %s from tick %d (teleport, held %d ticks): the player at (%.2f, %.2f, %.2f) %s, %.2f deep", sh.name,
            tick, hold, p.x, p.y, p.z, p.mode, surface - (gy or surface))
    end
    local walk, stand = sh.walk or 150, sh.stand or 600
    outFrom = viewTick
    for i = 1, walk do
        local hx, hz = heading(to[1], to[2])
        stickHeading(hx, hz, 2, sh.speed or 1.0)
        step("out")
    end
    colossus.sticks { ticks = 1 }
    local p = pl()
    say("SHORE %s %d: the stick let go; the player at (%.2f, %.2f, %.2f) %s", sh.name, viewTick, p.x, p.y, p.z, p.mode)
    for _ = 1, stand do step("on the shore") end
    say("SHORE %s end tick %d: modes %s", sh.name, tick, table.concat(trace, " "))
    if sh.out then
        p = pl()
        check("SHORE " .. sh.name .. ": he swam and walked out", swam and p.mode == "DEFAULT" and p.hp > 0 and
            p.y > POND.y and pondShare(p.x, p.z) > 1 and dryAt ~= nil, string.format("swam %s; out over the outline %s "
            .. "ticks after the stick went out; ends at (%.2f, %.2f, %.2f) %s hp %.0f", tostring(swam),
            tostring(dryAt), p.x, p.y, p.z, p.mode, p.hp))
    end
    censusEnd(c, sh.name)
    flushFx(sh.name)
end

-- Agro's group of the game's path area table (updatePathInfo, pathAreaTable row 1): its record count, every tick while
-- `pathTrack` is on. The row holds 4 records; a fifth path object overruns the count.
-- Each change is logged with the records' path areas (the path data's +0x1C).
local pathTrack, pathMost, pathLast = false, 0, ""
local function agroPathRecords()
    local ok, info = pcall(mem.cell_info, "pathAreaTable")
    if not ok or not info then return nil end
    local row = info.address + 152
    local n = mem.read_u32(row + 0x90)
    local areas = {}
    for k = 0, math.min(n, 4) - 1 do
        local pd = mem.read_u32(row + k * 36)
        areas[#areas + 1] = pd ~= 0 and tostring(mem.read_u32(pd + 0x1C)) or "-"
    end
    return n, table.concat(areas, ",")
end
-- The area stream's near list as it last diffed it (stageNearAreaStore, ended by its first negative entry, each a
-- packed segment: area >> 5, stage >> 15) and the eye it streams round (gcGlobalVar cameraPos, +0x340).
local function nearAreas()
    local ok, info = pcall(mem.cell_info, "stageNearAreaStore")
    if not ok or not info then return "?" end
    local out = {}
    for k = 0, 7 do
        local v = mem.read_u32(info.address + 4 * k)
        if v >= 0x80000000 then break end
        out[#out + 1] = tostring((v >> 5) & 0x3FF)
    end
    return table.concat(out, ",")
end
local function streamEye()
    local g = mem.cell_info("gcGlobalVar").address + 0x340
    return mem.read_f32(g), mem.read_f32(g + 4), mem.read_f32(g + 8)
end
local nearLast = ""

-- The module objects and the heaps (`plan.heap_log`): the module objects the kernel makes and destroys (_isysCreateObj
-- of type 1, isysModuleObjDestroyCallback), any object it could not make, and before each map file's module object
-- (isysCreateModuleObjExisted) its work size beside the root heap's free and largest block. "all" logs each module
-- object made and destroyed as well.
local modLive, modMade, modGone = 0, 0, 0
local function heapLine()
    local ok, rf, rl, gf, gl = pcall(colossus.memory)
    if not ok then return string.format("module objects %d live (%d made, %d gone); heaps ?", modLive, modMade, modGone) end
    return string.format("module objects %d live (%d made, %d gone); root %.3f free, %.3f largest; garbage %.3f / %.3f MB",
        modLive, modMade, modGone, rf, rl, gf, gl)
end
if plan.heap_log then
    hook.observe("_isysCreateObj", function(cs)
        for i = 1, #cs do
            local c = cs[i]
            if addr(c.ret) == 0 then
                say("HEAP tick %d: _isysCreateObj made nothing: type %d, %d + %d bytes from partition 0x%08x", tick,
                    c.type or -1, c.baseSize or -1, c.dataSize or -1, addr(c.partition))
            elseif c.type == 1 then
                modLive, modMade = modLive + 1, modMade + 1
                if plan.heap_log == "all" then
                    say("HEAP tick %d: module object 0x%08x made, %d bytes", tick, addr(c.ret), (c.baseSize or 0) +
                        (c.dataSize or 0) + 36)
                end
            end
        end
        if (cs.dropped or 0) > 0 then say("HEAP tick %d: %d object creations not observed", tick, cs.dropped) end
    end, 4096)
    hook.observe("isysModuleObjDestroyCallback", function(cs)
        for i = 1, #cs do
            modLive, modGone = modLive - 1, modGone + 1
            if plan.heap_log == "all" then say("HEAP tick %d: module object 0x%08x destroyed", tick, addr(cs[i].obj)) end
        end
    end, 256)
    hook.add("isysCreateModuleObjExisted", function(a)
        say("HEAP tick %d: a map file's module object at 0x%08x, work 0x%x bytes; %s", tick, addr(a.xffData),
            a.workSize or 0, heapLine())
    end)
    hook.add("loadCdSeamlessStageFile", function(a)
        say("HEAP tick %d: map file of stage %d slot %d, %d bytes, mode %d", tick, a.stageIndex or -1, a.fileSlot or -1,
            a.fileSize or -1, a.loadMode or -1)
    end)
end

-- The game's stage references (`plan.stage_log`), in the order they are made: an area's stream (initiateStageLoad,
-- handleStageUnload, packed area/slot/stage) and the stage manager's own (stagemanager_loadstagecore /
-- unloadstagecore, mods' references among them).
if plan.stage_log then
    local function stageOf(packed) return (addr(packed) >> 15) & 0x3FFF end
    local function areaOf(packed) return (addr(packed) >> 5) & 0x3FF end
    hook.add("initiateStageLoad", function(a)
        say("STAGES tick %d: area stream loads stage %d (area %d slot %d)", tick, stageOf(a.packed), areaOf(a.packed),
            addr(a.packed) & 31)
    end)
    hook.add("handleStageUnload", function(a)
        say("STAGES tick %d: area stream unloads stage %d (area %d slot %d)", tick, stageOf(a.packed), areaOf(a.packed),
            addr(a.packed) & 31)
    end)
    hook.add("threadedDispatchCall", function(a)
        say("STAGES tick %d: the near list gains area %d (stage %d)", tick, areaOf(a.param1), stageOf(a.param1))
    end)
    hook.add("setupEntityStageStreaming", function(a)
        say("STAGES tick %d: the near list drops area %d (stage %d)", tick, areaOf(a.segment), stageOf(a.segment))
    end)
    hook.add("stagemanager_loadstagecore", function(a) say("STAGES tick %d: loadstagecore %d", tick, addr(a.param2)) end)
    hook.add("stagemanager_unloadstagecore", function(a) say("STAGES tick %d: unloadstagecore %d", tick, addr(a.param)) end)
end

-- In and out of a rest spot's hold radius without a teleport across the map: the player put `near` (inside the
-- sleep motion stage's hold) and `far` (past its let-go) east of `spot`, `ticks` each, `n` times; the heaps and the
-- module objects logged on each side.
local function cyclePhase(cy)
    local sx, sz = cy.spot[1], cy.spot[2]
    for k = 1, cy.n or 20 do
        for _, side in ipairs({ { "in", cy.near or 40 }, { "out", cy.far or 100 } }) do
            local x = sx + side[2]
            death(false)
            local gy
            for i = 1, cy.ticks or 90 do
                gy = placed.ground(x, sz, 40) or gy
                colossus.place_player(x, (gy or 0) + 0.2, sz, 90)
                coroutine.yield()
            end
            say("CYCLE %d %s (%.0f from the spot): %s", k, side[1], side[2], heapLine())
        end
    end
    death(true)
    say("CYCLES %s: %d done", cy.name, cy.n or 20)
end

-- The teleport across the map with Agro on her way: the player on foot at `player`, Agro put at `agro` and whistled,
-- `call` ticks later the player held over `lake` (place_player, as findWading) until its ground stands, `away` ticks
-- there, then back to the pond; `n` times. With `agro_too` every second hop puts Agro beside him at the lake as well
-- (agro.place). Each hop logs Agro and the player as he leaves, lands and comes back, and the most records Agro's path
-- table held; the phase checks that it never held more than 4.
local function hopPhase(hp)
    local lx, lz, sy = hp.lake.center[1], hp.lake.center[2], hp.lake.surface
    local most, done = 0, 0
    for k = 1, hp.n or 10 do
        pathTrack, pathMost = true, 0
        local yaw = math.deg(math.atan(hp.agro[1] - hp.player[1], hp.agro[2] - hp.player[2]))
        goTo(hp.player[1], hp.player[2], yaw)
        steadyPlay(30)
        local g = placed.ground(hp.agro[1], hp.agro[2], 40)
        agro.place(hp.agro[1], (g or 0) + 0.5, hp.agro[2], yaw + 180)
        wait(30)
        death(true)
        local ok, err = pcall(agro.call)
        if not ok then say("HOP %d: agro.call: %s", k, tostring(err)) end
        wait(hp.call or 90)
        agroLine(string.format("HOP %d %s: leaving", k, hp.name))
        death(false)
        local landed
        for i = 1, 1800 do
            colossus.place_player(lx, sy + 30, lz, 0)
            coroutine.yield()
            if i >= 60 and placed.ground(lx, lz, sy + 20) then
                landed = i
                break
            end
        end
        if hp.agro_too and k % 2 == 0 then
            local ag = placed.ground(lx + 3, lz, sy + 20)
            local okp, errp = pcall(agro.place, lx + 3, (ag or sy) + 0.5, lz, 0)
            say("HOP %d: Agro put beside him at the lake: %s", k, okp and "placed" or tostring(errp))
        end
        agroLine(string.format("HOP %d %s: at the lake after %s ticks", k, hp.name, tostring(landed)))
        wait(hp.away or 300)
        agroLine(string.format("HOP %d %s: before the way back", k, hp.name))
        say("HOP %d %s: Agro's path table held at most %d records; %s", k, hp.name, pathMost, heapLine())
        most = math.max(most, pathMost)
        done = k
    end
    pathTrack = false
    check("HOPS " .. hp.name .. ": Agro's path table holds at most 4 records", done == (hp.n or 10) and most <= 4,
        string.format("%d of %d hops, most %d", done, hp.n or 10, most))
end

-- Rests away from the game's save points, across the map: from the pond the player is put on dry ground by a game
-- lake (from its wading place `from`, along the ray from its middle, the first ground `dry` over its surface, then
-- `beyond` further), a rest spot of the probe's own declared at his feet and the action button pressed; once he lies
-- (SLEEP, player_A_sleep) `hold` ticks, then a stick push gets him up, the spot is removed and he goes back to the
-- pond; `n` times. The game does not stream the sleep motion's stage there, so each rest loads it (the host's
-- "[player-rest] the sleep motion's stage 347 held" after the wait, not "held (N refs)").
local function restPhase(rp)
    local lx, lz, sy = rp.lake.center[1], rp.lake.center[2], rp.lake.surface
    local fx, fz = rp.from[1], rp.from[2]
    local len = math.sqrt((fx - lx) ^ 2 + (fz - lz) ^ 2)
    local dx, dz = (fx - lx) / len, (fz - lz) / len
    local yaw = math.deg(math.atan(-dx, -dz))
    local spot
    local rested, risen = 0, 0
    for k = 1, rp.n or 20 do
        goTo(rp.player[1], rp.player[2], 90)
        steadyPlay(30)
        death(false)
        for i = 1, 1800 do
            colossus.place_player(lx, sy + 30, lz, 0)
            coroutine.yield()
            if i >= 60 and placed.ground(lx, lz, sy + 20) then break end
        end
        if not spot then
            -- the ray through the wading place first, then rays every 30 degrees from the middle: the first place
            -- where the ground stands `dry` over the surface for 2 in a row, then `beyond` further out
            local rays = { { fx, fz, dx, dz } }
            for k = 0, 11 do
                local a = math.rad(k * 30)
                rays[#rays + 1] = { lx, lz, math.sin(a), math.cos(a) }
            end
            for _, r in ipairs(rays) do
                local run, prof = 0, {}
                for st = 0, 400 do
                    local x, z = r[1] + r[3] * st * 0.5, r[2] + r[4] * st * 0.5
                    if st % 40 == 0 then
                        -- the collision streams only round the player: held over the ray every 20 as it goes out
                        for _ = 1, 20 do
                            colossus.place_player(x, sy + 30, z, 0)
                            coroutine.yield()
                        end
                    end
                    local g = terrain.ground(x, z, sy + 40)
                    if st % 20 == 0 then prof[#prof + 1] = g and string.format("%.1f", g - sy) or "-" end
                    run = (g and g > sy + (rp.dry or 0.15)) and run + 1 or 0
                    if run >= 4 then
                        spot = { x + r[3] * (rp.beyond or 3), z + r[4] * (rp.beyond or 3) }
                        break
                    end
                end
                say("RESTS %s: a ray from (%.1f, %.1f) toward (%.2f, %.2f), ground over the surface every 10: %s", rp.name,
                    r[1], r[2], r[3], r[4], table.concat(prof, " "))
                if spot then break end
            end
            say("RESTS %s: dry ground at %s", rp.name, spot and string.format("(%.2f, %.2f)", spot[1], spot[2]) or
                "none found")
            if not spot then break end
        end
        goTo(spot[1], spot[2], yaw)
        death(true)
        local steady = 0
        for _ = 1, 600 do
            local q = pl()
            steady = (q and q.mode == "DEFAULT") and steady + 1 or 0
            if steady >= 20 then break end
            coroutine.yield()
        end
        local p = pl()
        if steady < 20 then say("REST %d %s: not standing at the spot (%s)", k, rp.name, tostring(p and p.mode)) end
        player.rest_spot("probe_far", { x = p.x, y = p.y, z = p.z, yaw = yaw, reach = 1.5 })
        coroutine.yield()
        colossus.press("circle", 2)
        local lying
        for i = 1, rp.lie_within or 420 do
            coroutine.yield()
            local name, phase = player.resting()
            if name == "probe_far" and phase == "lying" and player.get().motion == "player_A_sleep" then
                lying = i
                break
            end
        end
        if lying then
            rested = rested + 1
            wait(rp.hold or 60)
        end
        local up
        for i = 1, 240 do
            colossus.sticks { ly = -1, ticks = 1 }
            coroutine.yield()
            p = pl()
            -- Got up: the wake-up motion plays (the stick held then runs him off), as lounger_probe counts it
            if player.get().motion == "player_A_wakeup" then
                up = i
                break
            end
        end
        colossus.sticks { ticks = 1 }
        if up then risen = risen + 1 end
        player.rest_spot("probe_far", nil)
        say("REST %d %s: lying after %s ticks, up after %s; %s", k, rp.name, tostring(lying), tostring(up), heapLine())
    end
    death(true)
    check("RESTS " .. rp.name .. ": every rest away from the save points lies and gets up", rested == (rp.n or 20) and
        risen == (rp.n or 20), string.format("%d of %d lay down, %d got up", rested, rp.n or 20, risen))
end

local function main()
    -- `placed_watch`: every placed object the game creates and lets go, logged with its layout (placed.watch)
    if plan.placed_watch then placed.watch(true) end
    local p0
    repeat
        steadyPlay(120)
        p0 = pl()
    until ((p0.x + 300) ^ 2 + (p0.z + 278) ^ 2) < 400 ^ 2
    say("STAGE in-play tick=%d", tick)
    goTo(POND.x1 + 4, POND.z, 270)
    for _ = 1, 1800 do
        if ball.state("beach_episode/ball") then break end
        coroutine.yield()
    end
    for _ = 1, 600 do
        if agro.state() then break end
        coroutine.yield()
    end
    wait(120)
    for _, l in ipairs(water.list()) do
        say("water body %s/%s at %.2f", tostring(l.mod), tostring(l.name), l.y or 0)
    end
    buildEdge()
    -- the rides first: the game's first hints (the map, the jump) hold the stick on foot early in play
    -- a list whose name begins "shores" is shores (`lake_shores` last: the teleport across the map to a game lake)
    local run = { rides = ride, whistles = whistle, views = view, balls = ballPhase, looks = lookPhase,
        shores = shorePhase, hops = hopPhase, cycles = cyclePhase, rests = restPhase }
    for _, list in ipairs(plan.order or { "rides", "whistles", "shores", "views", "balls", "looks" }) do
        local fn = run[list] or (list:find("shores$") and shorePhase)
        for _, item in ipairs(plan[list] or {}) do fn(item) end
    end
    -- Agro kept out of the pond as out of the game's pond: no deeper in the mod water than in the game's small pond
    local g, m = results[plan.compare and plan.compare[1] or ""], results[plan.compare and plan.compare[2] or ""]
    if g and m then
        check("Agro ridden at the mod pond goes no deeper than at the game's pond", m.maxDepth <= math.max(g.maxDepth,
            0.05) + 0.05 and m.wetTicks == 0, string.format("game pond deepest %.2f; mod pond deepest %.2f, her root "
            .. "%d ticks over its water", g.maxDepth, m.maxDepth, m.wetTicks))
    end
    -- `reach` (a ride's or a whistle's): she must have come this near the pond's water's edge, or the check has
    -- measured nothing
    local reach = {}
    for _, r in ipairs(plan.rides or {}) do reach[r.name] = r.reach end
    for _, w in ipairs(plan.whistles or {}) do reach[w.name] = w.reach end
    for _, name in ipairs(plan.kept_out or {}) do
        local t = results[name]
        check(name .. ": she stays out of the mod water", t ~= nil and t.wetTicks == 0 and t.maxDepth <= 0.05 and
            t.nearest ~= nil and t.nearest[4] <= (reach[name] or math.huge), t and (trackLine(name, t) ..
            string.format("; she must come within %s of the edge", tostring(reach[name] or "any distance"))) or
            "not run")
    end
    -- `pool_bounded`: shores whose pool must stay under `pool_max` (default 400 of 800) every tick, with the player's
    -- own records under `his_max` (default 200)
    for _, name in ipairs(plan.pool_bounded or {}) do
        local r = pools[name]
        check("SHORE " .. name .. ": the particle pool stays clear of full", r ~= nil and r.most < (plan.pool_max or 400)
            and r.his < (plan.his_max or 200), r and string.format("most in use %d, the player's own most %d, over %d "
            .. "ticks", r.most, r.his, r.ticks) or "not run")
    end
    say("STAGE done tick=%d fails=%d", tick, fails)
end

local co = coroutine.create(main)
mod.on_tick(function()
    tick = tick + 1
    if pathTrack then
        local n, areas = agroPathRecords()
        if n and n > pathMost then pathMost = n end
        if n and n .. ":" .. areas ~= pathLast then
            pathLast = n .. ":" .. areas
            local ex, ey, ez = streamEye()
            say("PATHS tick %d: Agro's path table %d records (areas %s); the stream's near areas %s, its eye (%.1f, "
                .. "%.1f, %.1f)", tick, n, areas, nearAreas(), ex, ey, ez)
        end
        local near = nearAreas()
        if near ~= nearLast then
            nearLast = near
            local ex, ey, ez = streamEye()
            local p = pl()
            say("NEAR tick %d: the stream's near areas %s, its eye (%.1f, %.1f, %.1f), the player at %s", tick, near, ex,
                ey, ez, p and string.format("(%.1f, %.1f, %.1f)", p.x, p.y, p.z) or "?")
        end
    end
    if coroutine.status(co) ~= "suspended" then return end
    local ok, err = coroutine.resume(co)
    if not ok then say("STAGE failed: %s", tostring(err)) end
end)
