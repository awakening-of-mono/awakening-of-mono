-- Headless test of Agro and the mounted bow in a mod arena. From a
-- New Game at the shrine (mode "arena", the default) it whistles and mounts Agro, rides her, then rides her into an
-- arena with `horse = true` and rides on its raised walk and its lower floor (each long ride logs the travel every 30
-- ticks, her control mode, speed band and ground word), spawns DORMIN_P and shoots from the saddle: 4 shots at the
-- body, then 4 at weak point 1, defined round where the first body arrow stuck. After the leave it follows the
-- streamed stages' references for 900 frames. Mode "control" (data/plan.json {"mode": "control"}, with --boss dirge
-- or another Agro fight) mounts, rides and shoots at the game's own colossus; mode "both" does the arena, then waits
-- for a boss jump (AOM_BOSS with AOM_WARP_AFTER past the arena's end) and does the control in the same run. Every arrow hit is the game's SendCharaAttackMsg, observed
-- with the hit node and the target's damage class. Test aids: the player and Agro are placed, buttons pressed; in the
-- control, Agro with the rider is put 16 from the colossus node nearest the arrow's launch height, facing it, before
-- each shot (the arrow itself is never steered). Each stage logs "STAGE <name>".
-- In play, not the title's attract demo (whose player also stands in DEFAULT): the game clock runs, the demo bit is
-- clear.
local function inPlay()
    return mem.read_u32(mem.cell_info("vschedGameTimeExec").address) == 1 and
        mem.read_u32(mem.cell_info("__gameMode").address) & 1 == 0
end
local plan = json.load("plan.json") or {}
local MODE = plan.mode or "arena"
local PLAYER = player
local tick = 0
local phase = MODE == "control" and "control" or "arena"

local function say(fmt, ...)
    log.info(string.format("[agro-probe] " .. fmt, ...))
end
local function stage(name)
    if name ~= "done" and name ~= "failed" and name ~= "start" then name = phase .. "-" .. name end
    say("STAGE %s tick=%d", name, tick)
end
local function wait(n)
    for _ = 1, n do coroutine.yield() end
end
local function player()
    local x, y, z, yaw, hp, grip, mode = colossus.player()
    return { x = x, y = y, z = z, yaw = yaw, mode = mode, hp = hp }
end
local function dist(a, b)
    return math.sqrt((a.x - b.x) ^ 2 + (a.z - b.z) ^ 2)
end
local function cellU32(name)
    local c = mem.cell_info(name)
    return c and mem.read_u32(c.address) or -1
end
local function addr(v)
    if type(v) == "number" then return v end
    if v == nil then return 0 end
    return struct.address(v)
end
local function inArena()
    return arena.state() == "ready"
end
local function agroLine(label)
    local a = agro.state()
    if not a then
        say("%s: Agro not in the world", label)
        return nil
    end
    local p = player()
    local extra = ""
    if inArena() then
        local ap = arena.player()
        local o = arena.info()
        local gy, gp = arena.ground(a.x - o.x, a.z - o.z)
        extra = string.format(" | arena-local Agro (%.2f, %.2f, %.2f) ground %s piece %s, player ground piece %d gap %.2f",
            a.x - o.x, a.y - o.y, a.z - o.z, gy and string.format("%.2f", gy) or "none", tostring(gp), ap.ground, ap.gap)
    end
    say("%s: Agro at %.2f %.2f %.2f yaw %.1f speed %.3f riding %s called %s | player %s at %.2f %.2f %.2f, %.2f away%s",
        label, a.x, a.y, a.z, a.yaw, a.speed, tostring(a.riding), tostring(a.called), a.player_mode, p.x, p.y, p.z,
        dist(a, p), extra)
    return a
end

-- Agro's ground attribute word (her character class's parent collision attribute, +0x690): ACTION is bits 26-30
-- (2-4 ACT_HORSE_SPEED_LOW/MID/HIGH), MATERIAL bits 10-14.
local layoutOf
local ACTIONS = { [0] = "NOTHING", "HORSE_JUMP", "HORSE_SPEED_LOW", "HORSE_SPEED_MID", "HORSE_SPEED_HIGH" }
local function horseCC()
    local a = agro.state()
    if not a then return 0 end
    return addr(game.call.GetCharacterClass(a.obj))
end
-- Her motion play speed (the gait the riding rows ramp, character class +0x1DC).
local function gait()
    local cc = horseCC()
    return cc ~= 0 and mem.read_f32(cc + 0x1DC) or -1
end
local function attrLine(label)
    local cc = horseCC()
    if cc == 0 then return end
    local lo, hi = mem.read_u32(cc + 0x690), mem.read_u32(cc + 0x694)
    local act = (lo >> 26) & 31
    local lc = layoutOf(agro.state().obj)
    say("%s: Agro's ground attribute 0x%08x%08x, ACTION %d %s, MATERIAL %d, on ground %d, gait %.3f", label, hi, lo,
        act, ACTIONS[act] or "?", (lo >> 10) & 31, lc ~= 0 and mem.read_u32(lc + 0x124) or -1, gait())
end
-- Her character class's update state: control mode, the motion's speed band and play rate, the ground's slope, the
-- area flag, and the view-interval clip (the step the game's update gives her by her size on screen).
local function stateLine(label)
    local cc = horseCC()
    if cc == 0 then return end
    local a = agro.state()
    local c = struct.address(cell.gcGlobalVar, "cameraPos")
    local cx, cy, cz = mem.read_f32(c), mem.read_f32(c + 4), mem.read_f32(c + 8)
    say("%s: Agro control mode 0x%x, motion speed %.3f (min %.3f max %.3f, scale %.3f, rate %.3f), slope %.1f avg %.1f "
        .. "up %.1f, area %d check %d, water %d, lost parent %d, hcol %d, view clip %.4f (accum %.4f), camera %.1f away",
        label, mem.read_u32(cc + 0x750), gait(), mem.read_f32(cc + 0x5C8), mem.read_f32(cc + 0x5C4),
        mem.read_f32(cc + 0x374), mem.read_f32(cc + 0x5E4), mem.read_f32(cc + 0x6B4), mem.read_f32(cc + 0x6B8),
        mem.read_f32(cc + 0x6C0), mem.read_u8(cc + 0x539), mem.read_u8(cc + 0x1170), mem.read_u8(cc + 0x362),
        mem.read_u8(cc + 0x531), mem.read_u32(cc + 0xFBC), mem.read_f32(cc + 0x116C), mem.read_f32(cc + 0x1164),
        math.sqrt((a.x - cx) ^ 2 + (a.y - cy) ^ 2 + (a.z - cz) ^ 2))
end
-- The objects in the horse's path list (12, horsePathColiGroup) and her ground list (2, horseColiGroup).
local function pathLine(label)
    local function count(field)
        local ok, list = pcall(objects.group, struct.address(cell.gcGlobalVar, field))
        return ok and #list or -1
    end
    say("%s: horse path list %d objects, horse ground list %d objects", label, count("horsePathColiGroup"),
        count("horseColiGroup"))
end
-- The rider's kicks reaching her (setHorseForceKeyIfRiding sends her SCRHorseKicked).
local kicks = 0
hook.observe("setHorseForceKeyIfRiding", function(calls)
    kicks = kicks + #calls
end)
-- Streamed stages' references (stage data +0x10) and the camera: the leave's follow-up.
local REF_STAGES = { 220, 221, 347, 376, 378 }
local function refsLine(label)
    local parts = {}
    for _, st in ipairs(REF_STAGES) do
        local sd = addr(game.call.gcGetStageData(st))
        parts[#parts + 1] = string.format("%d:%d", st, sd ~= 0 and mem.read_u16(sd + 0x10) or -1)
    end
    local c = struct.address(cell.gcGlobalVar, "cameraPos")
    local p = player()
    say("%s: stage refs %s | camera %.2f %.2f %.2f | player %s at %.2f %.2f %.2f", label, table.concat(parts, " "),
        mem.read_f32(c), mem.read_f32(c + 4), mem.read_f32(c + 8), p.mode, p.x, p.y, p.z)
end

-- ------------------------------------------------ the colossus: a mod handle or the game's boss object
local target = { h = nil, obj = 0 }
function layoutOf(obj)
    local lc = game.call.GetLayoutClass(obj)
    if lc == nil then return 0 end
    return addr(lc)
end
local function objPos(obj)
    local lc = layoutOf(obj)
    if lc == 0 then return nil end
    local p = mem.read_u32(lc + 0x134)
    if p == 0 then return nil end
    return { x = mem.read_f32(p), y = mem.read_f32(p + 4), z = mem.read_f32(p + 8) }
end
local function bossObj()
    local g = cell.gcGlobalVar
    local ok, members = pcall(objects.group, struct.address(g, "bossGroup"))
    return ok and members[1] or 0
end
-- The colossus's nodes in the world: colossus.node for a mod one, the node matrices for the game's.
local function nodes()
    local out = {}
    if target.h then
        for i = 0, 78 do
            local ok, x, y, z = pcall(colossus.node, target.h, i)
            if ok and x then out[#out + 1] = { i = i, x = x, y = y, z = z } end
        end
    elseif target.obj ~= 0 then
        local lc = layoutOf(target.obj)
        local root = objPos(target.obj)
        local m = lc ~= 0 and mem.read_u32(lc + 0x158) or 0
        if m ~= 0 and root then
            for i = 0, 63 do
                local ok, x, y, z = pcall(function()
                    return mem.read_f32(m + i * 64 + 48), mem.read_f32(m + i * 64 + 52), mem.read_f32(m + i * 64 + 56)
                end)
                if not ok then break end
                if x == x and math.abs(x - root.x) < 120 and math.abs(y - root.y) < 120 and math.abs(z - root.z) < 120 then
                    out[#out + 1] = { i = i, x = x, y = y, z = z }
                end
            end
        end
    end
    return out
end
local function targetPos()
    if target.h then
        local x, y, z = colossus.position(target.h)
        return x and { x = x, y = y, z = z } or nil
    end
    return target.obj ~= 0 and objPos(target.obj) or nil
end
local function motionOf(obj)
    local an = game.call.GetAnimationClass(obj)
    an = addr(an)
    return an ~= 0 and mem.read_u32(an) or 0
end

-- ------------------------------------------------ arrows and hits
local hits, shots = {}, 0
local pending = {}
hook.observe("SendCharaAttackMsg", function(calls)
    for _, c in ipairs(calls) do
        local geo = addr(c.param4)
        local raw = geo ~= 0 and mem.read_u32(geo + 4) or 0
        local node = raw & 0xFFFF
        local h = { tick = tick, from = c.attackObj, target = c.targetObj, mode = c.param5, power = c.attackParam,
            node = node }
        hits[#hits + 1] = h
        pending[#pending + 1] = { h = h, left = 4 }
        if c.param5 == 1 or c.targetObj == target.obj then
            say("attack message: from 0x%08x to 0x%08x (colossus 0x%08x) mode %d param %.2f, hit node %d (word 0x%08x)",
                c.attackObj, c.targetObj, target.obj, c.param5, c.attackParam, node, raw)
        end
    end
end)
hook.observe("SCRSetupArrow1ByPlayer2", function(calls)
    for _, c in ipairs(calls) do
        shots = shots + 1
        say("arrow set up: weapon kind %d (shot %d)", c.weaponType, shots)
    end
end)
local function damageLine(obj, label)
    local d = addr(game.call.GetDamageClass(obj))
    if d == 0 then return end
    local kind = mem.read_u32(d)
    if kind ~= 0 then
        local node = mem.read_u32(d + 0x14) & 0xFFFF
        say("%s: damage class kind %d, weapon %d, node %d, damage %.3f", label, kind, mem.read_u32(d + 0x60), node,
            mem.read_f32(d + 0x64))
    end
    return kind
end

local function arrowsLine(label)
    local list = PLAYER.arrows()
    local parts = {}
    for _, a in ipairs(list) do
        parts[#parts + 1] = string.format("%s state %d at (%.1f %.1f %.1f) age %.2f", a.kind, a.state, a.x, a.y, a.z,
            a.age)
    end
    say("%s: %d arrows | %s", label, #list, table.concat(parts, "; "))
end

-- ------------------------------------------------ steps
local function waitPlay()
    local steady = 0
    for _ = 1, 60000 do
        local ok, p = pcall(player)
        steady = (ok and p.mode == "DEFAULT" and p.hp > 0 and inPlay() and cellU32("vschedGameTimeExec") == 1) and steady + 1 or 0
        if steady >= 300 then return true end
        if tick % 900 == 0 then say("waiting: mode %s", ok and p.mode or "?") end
        coroutine.yield()
    end
    return false
end

-- A direction from (x0, z0) with ground the game answers (colossus.terrain) within `tol` of the start's for `len`.
local function flatDirection(x0, z0, y0, len, tol)
    for k = 0, 15 do
        local ang = k * math.pi / 8
        local ok = true
        local worst = 0
        for s = 4, len, 4 do
            local y = colossus.terrain(0, x0 + s * math.sin(ang), z0 + s * math.cos(ang))
            if not y or math.abs(y - y0) > tol then
                ok = false
                break
            end
            worst = math.max(worst, math.abs(y - y0))
        end
        if ok then return ang, worst end
    end
end

local function whistle()
    local a = agroLine("agro before the whistle")
    if not a then return false end
    local p = player()
    local y0 = colossus.terrain(0, p.x, p.z) or p.y
    local ang, worst = flatDirection(p.x, p.z, y0, 40, 0.6)
    say("flat direction from the player: %s (ground within %.2f of %.2f for 40, colossus.terrain)",
        ang and string.format("%.1f deg", math.deg(ang)) or "none", worst or -1, y0)
    if not ang then ang = 0 end
    local ax, az = p.x + 30 * math.sin(ang), p.z + 30 * math.cos(ang)
    local ay = colossus.terrain(0, ax, az) or y0
    local gy = inArena() and arena.ground(ax - arena.info().x, az - arena.info().z)
    say("agro spot (%.2f %.2f %.2f): colossus.terrain %.2f, arena.ground %s", ax, ay, az, ay,
        gy and string.format("%.2f", gy + arena.info().y) or "-")
    agro.place(ax, ay + 1, az, math.deg(ang))
    wait(90)
    agroLine("agro placed 30 away")
    local ok, err = pcall(agro.call)
    say("whistle: %s", ok and "pressed" or ("refused: " .. tostring(err)))
    local closest, calledSeen, callMode = 1e9, false, false
    for i = 1, 30 do
        wait(30)
        local s = agroLine("whistled +" .. i * 30)
        if s then
            closest = math.min(closest, dist(s, player()))
            calledSeen = calledSeen or s.called
            callMode = callMode or s.player_mode == "HORSE_CALL"
        end
    end
    say("whistle result: came to within %.2f, called flag seen %s, HORSE_CALL seen %s", closest, tostring(calledSeen),
        tostring(callMode))
    stage("whistle")
    return ang
end

local function mount()
    for _, side in ipairs({ -1.1, 1.1 }) do
        local a = agro.state()
        local yaw = math.rad(a.yaw)
        local rx, rz = math.cos(yaw), -math.sin(yaw)
        local px, pz = a.x + side * rx, a.z + side * rz
        local face = math.deg(math.atan(a.x - px, a.z - pz))
        colossus.place_player(px, player().y + 0.5, pz, face)
        wait(20)
        colossus.press("triangle", 4)
        for _ = 1, 8 do
            wait(30)
            local s = agroLine("mount side " .. side)
            if s and s.riding then
                say("mounted from side %.1f", side)
                stage("mount")
                return true
            end
        end
    end
    say("FAIL: not mounted")
    stage("mount")
    return false
end

local function ride(ang, label)
    label = label or "ride"
    if inArena() then
        -- arena.place_player while riding moves Agro with him.
        local ap = arena.player()
        arena.place_player(ap.x, ap.y + 0.5, ap.z, math.deg(ang))
        wait(30)
        agroLine("placed riding")
    end
    local a0 = agro.state()
    local k0 = kicks
    attrLine(label .. " start")
    colossus.sticks { ly = -1, ticks = 150 }
    local far, top = 0, 0
    for i = 1, 10 do
        if i % 2 == 1 then colossus.press("cross", 4) end
        wait(15)
        local s = agroLine(label .. ", stick forward +" .. i * 15)
        if s then
            far = math.max(far, dist(s, a0))
            top = math.max(top, s.speed)
        end
        if i % 2 == 0 then attrLine(label .. " +" .. i * 15) end
    end
    wait(60)
    local s = agroLine(label .. ", stopped")
    say("%s: moved up to %.2f, top speed %.3f, riding %s, %d kicks reached her", label, far, top,
        tostring(s and s.riding), kicks - k0)
    stage(label)
end

-- A long ride: stick forward and a kick every 30 ticks for `ticks`, the travel of each 30 ticks logged.
local function longRide(ang, label, ticks)
    if inArena() then
        local ap = arena.player()
        arena.place_player(ap.x, ap.y + 0.5, ap.z, math.deg(ang))
        wait(30)
    end
    local k0 = kicks
    local a0 = agro.state()
    local prev = a0
    local legs, top = {}, 0
    colossus.sticks { ly = -1, ticks = ticks }
    for i = 1, ticks // 30 do
        colossus.press("cross", 4)
        wait(30)
        local a = agro.state()
        local leg = dist(a, prev)
        legs[#legs + 1] = string.format("%.2f", leg)
        top = math.max(top, leg)
        prev = a
        if i % 3 == 1 then stateLine(label .. " +" .. i * 30) end
        if i == 1 then pathLine(label) end
        if i % 3 == 0 then
            local extra = ""
            if inArena() then
                local ap = arena.player()
                extra = string.format(", arena-local (%.1f, %.1f, %.1f) gap %.2f", ap.x, ap.y, ap.z, ap.gap)
            end
            say("%s +%d: travel %.2f in 30 ticks, gait %.3f, riding %s%s", label, i * 30, leg, gait(),
                tostring(a.riding), extra)
        end
    end
    wait(60)
    local a = agro.state()
    say("%s: %d ticks, %.2f from the start, best 30 ticks %.2f, legs %s, %d kicks reached her", label, ticks,
        dist(a, a0), top, table.concat(legs, " "), kicks - k0)
    attrLine(label .. " end")
    stage(label)
end

-- The arena's lower floor: the longest straight run (8-unit steps) over points whose top surface is the lowest
-- found, from a grid of arena-local points.
local function lowFloorRun()
    local low
    local pts = {}
    for x = -112, 112, 16 do
        coroutine.yield()
        for z = -112, 112, 16 do
            local g = arena.ground(x, z)
            if g then
                pts[#pts + 1] = { x = x, z = z, g = g }
                if not low or g < low then low = g end
            end
        end
    end
    local best
    for _, q in ipairs(pts) do
        if math.abs(q.g - low) < 0.3 then
            coroutine.yield()
            for k = 0, 7 do
                local ang = k * math.pi / 4
                local n = 0
                for st = 8, 160, 8 do
                    local g = arena.ground(q.x + st * math.sin(ang), q.z + st * math.cos(ang))
                    if not g or math.abs(g - low) > 0.3 then break end
                    n = st
                end
                if not best or n > best.n then best = { x = q.x, z = q.z, ang = ang, n = n } end
            end
        end
    end
    if best then
        say("lower floor at %.2f: %d grid points; longest run %d from (%.0f, %.0f) at %.0f deg", low, #pts, best.n,
            best.x, best.z, math.deg(best.ang))
    end
    return best, low
end

local function findColossus(ang)
    if phase == "control" then
        for _ = 1, 600 do
            target.obj = bossObj()
            if target.obj ~= 0 then break end
            coroutine.yield()
        end
        local p = targetPos()
        say("game colossus: obj 0x%08x at %s (terrain %s), %d nodes", target.obj,
            p and string.format("%.2f %.2f %.2f", p.x, p.y, p.z) or "?",
            p and tostring(colossus.terrain(0, p.x, p.z)) or "?", #nodes())
        return target.obj ~= 0
    end
    local a = agro.state()
    local yaw = ang
    local o = arena.info()
    local floor = arena.ground(a.x - o.x, a.z - o.z)
    local cx, cz
    for d = 40, 15, -5 do
        cx, cz = a.x + d * math.sin(yaw), a.z + d * math.cos(yaw)
        local g = arena.ground(cx - o.x, cz - o.z)
        if g and floor and math.abs(g - floor) < 0.5 then
            say("colossus %d ahead, on the floor", d)
            break
        end
    end
    say("colossus spot %.2f %.2f: colossus.terrain %s, arena.ground %s", cx, cz, tostring(colossus.terrain(0, cx, cz)),
        tostring(arena.ground(cx - o.x, cz - o.z)))
    local ok, h = pcall(colossus.spawn, { stage = 221, object = "DORMIN_P", x = cx, z = cz, scale = 3,
        yaw = math.deg(yaw) + 180, feet = { 2, 4, 6, 8 } })
    target.yaw = math.deg(yaw) + 180
    say("colossus spawn: %s %s", tostring(ok), tostring(h))
    if not ok or not h then return false end
    local st, why
    for _ = 1, 1200 do
        coroutine.yield()
        st, why = colossus.state(h)
        if st == "ready" or st == "failed" then break end
    end
    say("colossus %d: %s %s", h, tostring(st), tostring(why))
    if st ~= "ready" then return false end
    target.h = h
    for _ = 1, 30 do
        coroutine.yield()
        local ok2, list = pcall(objects.group, struct.address(cell.gcGlobalVar, "bossGroup"))
        if ok2 then
            for _, obj in ipairs(list) do
                local p, q = objPos(obj), targetPos()
                if p and q and math.abs(p.x - q.x) < 0.5 and math.abs(p.z - q.z) < 0.5 then target.obj = obj end
            end
        end
        if target.obj ~= 0 then break end
    end
    say("mod colossus %d: obj 0x%08x, life %s, %d nodes", h, target.obj, tostring(colossus.life(h)), #nodes())
    colossus.brain(h, {
        start = "watch",
        motions = { stand = { anim = "stand" }, roar = { anim = "whistle" } },
        modes = {
            watch = { motion = "stand", look = false, go = { { to = "struck", when = { { "Attacked" } } } } },
            struck = { motion = "roar", look = false,
                go = { { to = "watch", after = 3, when = { { "Attacked", expect = false } } } } },
        },
    })
    return true
end

-- One shot from the saddle: square held 45 ticks (full draw), then 90 ticks of watching its hits. `before` runs on
-- the draw's last ticks (the control's re-placement). Returns the bow hit messages and their nodes.
local function shotOnce(label, before)
    local first = #hits
    local shots0 = shots
    local life0 = target.h and colossus.life(target.h)
    local m0 = target.obj ~= 0 and motionOf(target.obj) or 0
    colossus.press("square", 45)
    for i = 1, 45 do
        if i == 44 and before then before() end
        coroutine.yield()
    end
    for _ = 1, 90 do
        coroutine.yield()
        for k = #pending, 1, -1 do
            local e = pending[k]
            local kind = damageLine(e.h.target, "  hit +" .. (tick - e.h.tick))
            e.left = e.left - 1
            if e.left <= 0 or (kind and kind ~= 0) then table.remove(pending, k) end
        end
    end
    arrowsLine(label)
    local bow, nodesHit = 0, {}
    for k = first + 1, #hits do
        if hits[k].mode == 1 then
            bow = bow + 1
            nodesHit[#nodesHit + 1] = hits[k].node
        end
    end
    local life1 = target.h and colossus.life(target.h)
    local m1 = target.obj ~= 0 and motionOf(target.obj) or 0
    say("%s: %d arrow(s) set up, %d bow hit message(s) (nodes %s), colossus motion 0x%08x -> 0x%08x%s%s", label,
        shots - shots0, bow, table.concat(nodesHit, " "), m0, m1,
        life0 and string.format(", life %.3f -> %.3f", life0, life1) or "",
        target.h and (", brain " .. tostring(colossus.brain_state(target.h))) or "")
    wait(30)
    return bow, nodesHit
end

local function bowOut()
    local w0 = game.call.getSelectWeapon()
    colossus.press("right", 4)
    wait(40)
    say("weapon %d -> %d", w0, game.call.getSelectWeapon())
end

local function faceTarget()
    local p, q = player(), targetPos()
    if not q then return end
    local face = math.deg(math.atan(q.x - p.x, q.z - p.z))
    local ap = arena.player()
    arena.place_player(ap.x, ap.y + 0.5, ap.z, face)
    say("facing the colossus: yaw %.1f, %.2f away", face, dist(p, q))
    wait(30)
end

-- The mod colossus: 4 unsteered shots at the body, then weak point 1 defined on the collision groups those hits
-- named (a node's group), opened, and 4 more unsteered shots from the same place.
local function shootArena()
    faceTarget()
    bowOut()
    local hitNodes, body = {}, 0
    for shot = 1, 4 do
        local n, ns = shotOnce("body shot " .. shot)
        body = body + n
        for _, x in ipairs(ns) do hitNodes[x] = true end
    end
    say("set body: 4 shots, %d bow hit messages", body)
    stage("shoot-body")
    local stuck
    for _, ar in ipairs(PLAYER.arrows()) do
        if ar.state == 2 then stuck = ar break end
    end
    if body == 0 or not stuck then
        say("no body hit: no weak point to define")
        stage("shoot-weak")
        return
    end
    -- The stuck arrow's place, body-local: unrotated by the spawn yaw, divided by the scale (tried undivided when
    -- the triangles' centre lands far from it).
    local rx, ry, rz = colossus.position(target.h)
    local yaw = math.rad(target.yaw or 0)
    local dx, dy, dz = stuck.x - rx, stuck.y - ry, stuck.z - rz
    local lx = dx * math.cos(yaw) - dz * math.sin(yaw)
    local lz = dx * math.sin(yaw) + dz * math.cos(yaw)
    local tris, wx, wy, wz, r0, l0, open0
    for _, div in ipairs({ 3, 1 }) do
        tris = colossus.weak_define(target.h, 1, { near = { lx / div, dy / div, lz / div }, radius = 6 / div })
        colossus.weak_open(target.h, { 1 })
        r0, l0, open0, wx, wy, wz = colossus.weak_state(target.h, 1)
        local off = wx and math.sqrt((wx - stuck.x) ^ 2 + (wy - stuck.y) ^ 2 + (wz - stuck.z) ^ 2) or -1
        say("weak point 1 near the stuck arrow (%.2f %.2f %.2f), body-local / %d: %d triangles, life %.3f of %.3f, "
            .. "open %s, centre %s, %.2f from the arrow", stuck.x, stuck.y, stuck.z, div, tris, r0, l0, tostring(open0),
            wx and string.format("%.2f %.2f %.2f", wx, wy, wz) or "-", off)
        if tris > 0 and off >= 0 and off < 4 then break end
    end
    local weak = 0
    for shot = 1, 4 do
        local life0 = colossus.life(target.h)
        local wr0 = colossus.weak_state(target.h, 1)
        local n = shotOnce("weak shot " .. shot)
        weak = weak + n
        local wr1, wl = colossus.weak_state(target.h, 1)
        say("weak shot %d: point %.3f -> %.3f (of %.3f), colossus life %.3f -> %.3f", shot, wr0, wr1, wl, life0,
            colossus.life(target.h))
    end
    say("set weak: 4 shots, %d bow hit messages", weak)
    stage("shoot-weak")
end

-- The game's colossus: before each shot, Agro (with the rider on her) put `range` from the colossus node whose height
-- over the ground is nearest the arrow's launch height, facing it; again on the draw's last ticks.
local function placeRidden(x, z, yawDeg)
    local a = agro.state()
    local lc = layoutOf(a.obj)
    local pp, qp = mem.read_u32(lc + 0x134), mem.read_u32(lc + 0x138)
    local y = colossus.terrain(0, x, z) or a.y
    mem.write_f32(pp, x)
    mem.write_f32(pp + 4, y + 0.3)
    mem.write_f32(pp + 8, z)
    mem.write_f32(pp + 12, 1)
    local h = math.rad(yawDeg) / 2
    mem.write_f32(qp, 0)
    mem.write_f32(qp + 4, math.sin(h))
    mem.write_f32(qp + 8, 0)
    mem.write_f32(qp + 12, math.cos(h))
    -- LayoutClass +0x40 the root position, +0x30 the velocity, as DebugSetObjectGeometry writes them.
    for k = 0, 2 do
        mem.write_f32(lc + 0x40 + 4 * k, mem.read_f32(pp + 4 * k))
        mem.write_f32(lc + 0x30 + 4 * k, 0)
    end
    return true
end
local function aimNode(lift)
    local best, bd
    for _, q in ipairs(nodes()) do
        local g = colossus.terrain(0, q.x, q.z)
        if g then
            local above = q.y - g
            if above > 0.5 and math.abs(above - lift) < 2.0 then
                local d = math.abs(above - lift)
                if not bd or d < bd then best, bd = q, d end
            end
        end
    end
    return best
end
local function shootControl()
    bowOut()
    local lift, range = 2.8, 16
    local got = 0
    for shot = 1, 8 do
        local q
        for _ = 1, 3000 do
            q = aimNode(lift)
            if q then break end
            coroutine.yield()
        end
        if not q then
            say("control shot %d: no node of the colossus within 2 of the arrow's height in 3000 ticks", shot)
            break
        end
        local function put()
            local n = aimNode(lift) or q
            local a = agro.state()
            local ang = math.atan(a.x - n.x, a.z - n.z)
            local x, z = n.x + range * math.sin(ang), n.z + range * math.cos(ang)
            local ok, err = placeRidden(x, z, math.deg(math.atan(n.x - x, n.z - z)))
            say("control shot %d: rider put %.1f from node %d (%.2f over the ground), placed %s %s, riding %s", shot,
                range, n.i, n.y - (colossus.terrain(0, n.x, n.z) or 0), tostring(ok), tostring(err),
                tostring(agro.state().riding))
        end
        put()
        wait(10)
        local n = shotOnce("control shot " .. shot, put)
        got = got + n
        for _, ar in ipairs(PLAYER.arrows()) do
            if ar.age < 0.5 then
                local g = colossus.terrain(0, ar.x, ar.z)
                if g then lift = math.max(1.0, math.min(5.0, ar.y - g)) end
            end
        end
        if got > 0 then break end
    end
    say("set control: %d bow hit messages", got)
    stage("shoot")
end

local function despawnTarget()
    if not target.h then return end
    colossus.despawn(target.h)
    for _ = 1, 600 do
        coroutine.yield()
        if colossus.state(target.h) == "gone" then break end
    end
end

-- Whistle, then mount; a failed mount is tried again once with the weapon the play started with.
local startWeapon = nil
local function callAndMount()
    local ang = whistle()
    if not ang then return nil end
    if mount() then return ang end
    local w = game.call.getSelectWeapon()
    say("weapon %d at the failed mount (%d at the start of play)", w, startWeapon or -1)
    for _ = 1, 6 do
        if startWeapon == nil or game.call.getSelectWeapon() == startWeapon then break end
        colossus.press("left", 4)
        wait(30)
    end
    say("weapon now %d", game.call.getSelectWeapon())
    if mount() then return ang end
    return nil
end

local function main()
    stage("start")
    if not waitPlay() then
        say("FAIL: never in play")
        stage("failed")
        return
    end
    stage("in-play")
    startWeapon = game.call.getSelectWeapon()
    say("weapon at the start of play: %d", startWeapon)
    agroLine("agro at start")
    if MODE ~= "control" then
        -- The world's control: a ride on the shrine's ground, then into the arena riding her.
        local ang = callAndMount()
        if not ang then
            stage("failed")
            return
        end
        ride(ang, "world-ride")
        refsLine("before the enter")
        pathLine("the shrine, before the enter")
        local ok, err = arena.enter {
            stages = { 221 },
            pieces = { { object = "END_HOME_PLAYABLE1", part = "end_home_playable1" } },
            start = { x = 0, z = 0, yaw = 0 },
            horse = true,
        }
        say("arena.enter: %s %s", tostring(ok), tostring(err))
        for _ = 1, 1200 do
            coroutine.yield()
            local st = arena.state()
            if st == "ready" or st == "failed" then break end
        end
        say("arena: %s", tostring(arena.state()))
        if arena.state() ~= "ready" then
            stage("failed")
            return
        end
        wait(60)
        agroLine("agro in the arena")
        stage("arena")
        local p = player()
        local arenaAng = flatDirection(p.x, p.z, colossus.terrain(0, p.x, p.z) or p.y, 40, 0.6) or 0
        say("arena: flat direction %.1f deg", math.deg(arenaAng))
        ride(arenaAng, "ride")
        longRide(arenaAng, "walk-long-ride", 300)
        local run, low = lowFloorRun()
        if run and run.n >= 40 then
            arena.place_player(run.x, low + 0.5, run.z, math.deg(run.ang))
            wait(60)
            agroLine("on the lower floor")
            longRide(run.ang, "floor-long-ride", 300)
            -- back the other way to shoot along the floor
            local ap = arena.player()
            arena.place_player(ap.x, low + 0.5, ap.z, math.deg(run.ang + math.pi))
            wait(30)
            if findColossus(run.ang + math.pi) then shootArena() end
        end
        despawnTarget()
        local wasRiding = agro.state() and agro.state().riding
        arena.leave()
        for _ = 1, 900 do
            coroutine.yield()
            if arena.state() == "off" then break end
        end
        say("left the arena riding %s: arena %s", tostring(wasRiding), arena.state())
        agroLine("agro after leaving")
        refsLine("left")
        for i = 1, 6 do
            wait(150)
            refsLine("left +" .. i * 150)
        end
        stage("left")
    end
    if MODE == "both" then
        -- The boss jump (AOM_BOSS, AOM_WARP_AFTER) takes the player and Agro to the game's fight.
        phase = "control"
        target = { h = nil, obj = 0 }
        hits, shots = {}, 0
        local got = false
        local home = player()
        for _ = 1, 12000 do
            coroutine.yield()
            local okp, now = pcall(player)
            if bossObj() ~= 0 and okp and dist(now, home) > 200 then
                got = true
                break
            end
        end
        say("boss jump: %s", got and "a colossus is up" or "FAIL no colossus")
        if not got or not waitPlay() then
            stage("failed")
            return
        end
        stage("in-play")
        say("weapon at the fight: %d", game.call.getSelectWeapon())
        agroLine("agro at the fight")
    end
    if MODE ~= "arena" then
        local ang = callAndMount()
        if ang then
            ride(ang, "ride")
            longRide(ang, "long-ride", 300)
            if findColossus(ang) then shootControl() end
        end
    end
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
