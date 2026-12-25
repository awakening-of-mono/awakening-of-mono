-- The control for agro_arena_probe's weak-point arrow (the mod colossus: point 16.667 to 16.383,
-- life 100 to 99.717): a game arrow from the saddle on one of Dirge's own weak points. Run with --boss dirge
-- (AOM_BOSS_SKIP_INTRO=300). The player mounts Agro where she stands and never moves her while he rides: the bow is
-- held drawn and aimed by the game's own sight (the left stick steering it; the line from the arrow's start,
-- PlayerWork +0x4A0, to the sight's point, +0x30, is the arrow's), which turns the rider in the saddle as the game
-- does; each tick the target is the one the sight is nearest to: a weak-point collision surface of a boss-group object
-- (attribute weak bits 0xC000 << 40, or a trigger value), else one of Dirge's nodes, 6..40 away and above the
-- ground; the arrow is released once the sight holds on it. Logs every attack message on a boss-group object with its
-- surface, and the colossus's and its weak points' life (SCRGetBossWork: +0x44 life, the part records' +0x1C less the
-- save rows) before and after each shot.
-- Test aids: the player cannot die (cell playerEnableDeath 0); he is put beside Agro to mount her (again after a fall,
-- counted); the pad presses and sticks are the player's own. "STAGE done" ends the run.
-- In play, not the title's attract demo (whose player also stands in DEFAULT): the game clock runs, the demo bit is
-- clear.
local function inPlay()
    return mem.read_u32(mem.cell_info("vschedGameTimeExec").address) == 1 and
        mem.read_u32(mem.cell_info("__gameMode").address) & 1 == 0
end
local tick = 0
local function say(fmt, ...)
    log.info(string.format("[dirge-arrow] " .. fmt, ...))
end
local function stage(name)
    say("STAGE %s tick=%d", name, tick)
end
local function wait(n)
    for _ = 1, n do coroutine.yield() end
end
local function player()
    local x, y, z, yaw, hp, grip, mode = colossus.player()
    return { x = x, y = y, z = z, yaw = yaw, mode = mode, hp = hp }
end
local function addr(v)
    if type(v) == "number" then return v end
    if v == nil then return 0 end
    return struct.address(v)
end
local function dist2(a, b)
    return math.sqrt((a.x - b.x) ^ 2 + (a.z - b.z) ^ 2)
end
local function layoutOf(obj)
    local lc = game.call.GetLayoutClass(obj)
    return lc and addr(lc) or 0
end
local function objPos(obj)
    local lc = layoutOf(obj)
    if lc == 0 then return nil end
    local p = mem.read_u32(lc + 0x134)
    if p == 0 then return nil end
    return { x = mem.read_f32(p), y = mem.read_f32(p + 4), z = mem.read_f32(p + 8) }
end
local function bossMembers()
    local ok, members = pcall(objects.group, struct.address(cell.gcGlobalVar, "bossGroup"))
    return ok and members or {}
end
local function playerObj()
    return game.call.SCRGetFirstObj(struct.address(cell.gcGlobalVar, "playerGroup"))
end
local boss = 0
local members = {}

-- ------------------------------------------------------------------ life (SCRGetBossWork: the aiWork's first word)
local function bossWork()
    local ai = addr(game.call.GetSCRCharaAIWorkPtr(boss))
    return ai ~= 0 and mem.read_u32(ai) or 0
end
local function lifeLine()
    local w = bossWork()
    if w == 0 then return "no boss work", {}, -1 end
    local parts, n, save = mem.read_u32(w + 0x10), mem.read_u32(w + 0x54), mem.read_u32(w + 0xE8)
    local out, vals = {}, {}
    for i = 0, math.min(n, 8) - 1 do
        local p = parts + i * 0x58
        local life = mem.read_f32(p + 0x1C)
        local d0, d1 = 0, 0
        if save ~= 0 then d0, d1 = mem.read_f32(save + 0x24 + i * 8), mem.read_f32(save + 0x28 + i * 8) end
        vals[#vals + 1] = { life, d0, d1 }
        out[#out + 1] = string.format("part %d life %.3f, save rows %.3f %.3f", i, life, d0, d1)
    end
    return string.format("colossus life %.3f of %.3f; %s", mem.read_f32(w + 0x44), mem.read_f32(w + 0x40),
        table.concat(out, "; ")), vals, mem.read_f32(w + 0x44)
end
local function partsLine()
    local w = bossWork()
    if w == 0 then return end
    local parts, n = mem.read_u32(w + 0x10), mem.read_u32(w + 0x54)
    say("boss work 0x%08x: %d part record(s) at 0x%08x", w, n, parts)
    for i = 0, math.min(n, 8) - 1 do
        local p = parts + i * 0x58
        say("  part %d: id word 0x%08x, weight %.3f, life %.3f, weak attr 0x%08x%08x", i, mem.read_u32(p),
            mem.read_f32(p + 0x14), mem.read_f32(p + 0x1C), mem.read_u32(p + 0x2C), mem.read_u32(p + 0x28))
    end
end

-- ------------------------------------------------------------------ nodes and weak surfaces
local function nodes()
    local out = {}
    local lc, root = layoutOf(boss), objPos(boss)
    local m = lc ~= 0 and mem.read_u32(lc + 0x158) or 0
    if m == 0 or not root then return out end
    for i = 0, 79 do
        local x, y, z = mem.read_f32(m + i * 64 + 48), mem.read_f32(m + i * 64 + 52), mem.read_f32(m + i * 64 + 56)
        if x == x and math.abs(x - root.x) < 150 and math.abs(y - root.y) < 150 and math.abs(z - root.z) < 150 then
            out[#out + 1] = { i = i, x = x, y = y, z = z }
        end
    end
    return out
end
-- The surfaces of a boss-group object whose attribute has weak bits or a trigger value (bossWeakPointHitDetection),
-- walked as coop_sigils::forEachTri does; its whole attribute table is logged once.
local surfaces = {}
local function scanObj(obj)
    local lc = layoutOf(obj)
    local cd = lc ~= 0 and mem.read_u32(lc + 0x184) or 0
    if cd == 0 then
        say("obj 0x%08x: no collision data", obj)
        return
    end
    local ci = mem.read_u32(cd + 0x20)
    local groups, gbase = mem.read_u32(ci + 4), mem.read_u32(ci + 8)
    local attrs, nAttr, corners = mem.read_u32(ci + 0x34), mem.read_u32(ci + 0x30), mem.read_u32(ci + 0x18)
    local list = {}
    for a = 0, math.min(nAttr, 64) - 1 do
        list[#list + 1] = string.format("%d:%08x%08x", a, mem.read_u32(attrs + a * 16 + 4), mem.read_u32(attrs + a * 16))
    end
    say("obj 0x%08x (type %d): attributes %s", obj, mem.read_u8(obj + 8), table.concat(list, " "))
    local total, found = 0, 0
    local function test(gi, s, full, idx, slot)
        total = total + 1
        if idx >= nAttr then return end
        local lo, hi = mem.read_u32(attrs + idx * 16), mem.read_u32(attrs + idx * 16 + 4)
        local trig = ((hi & 0xF) << 1) | (lo >> 31)
        if (hi & 0x00C00000) ~= 0 or trig >= 0x1B then
            found = found + 1
            surfaces[#surfaces + 1] = { obj = obj, gi = gi, s = s, full = full, lo = lo, hi = hi, slot = slot }
        end
    end
    for gi = 0, groups - 1 do
        local g = gbase + gi * 0x90
        if mem.read_u32(g + 4) ~= 0 then
            local u16 = mem.read_u8(g + 8) ~= 0
            local surf, n = mem.read_u32(g + 0x14), mem.read_u32(g + 0x10)
            for s = 0, n - 1 do
                test(gi, s, false, u16 and mem.read_u16(surf + s * 0x14) or mem.read_u32(surf + s * 0x34 + 0x30))
            end
            local nf, tbl = mem.read_u32(g + 0x50), mem.read_u32(g + 0x54)
            for s = 0, nf - 1 do
                local slot = mem.read_u32(tbl + 4 * s)
                test(gi, s, true, mem.read_u32(corners + slot * 0x40 + 0x3C), slot)
            end
        end
    end
    say("obj 0x%08x: %d groups, %d surfaces, %d weak or trigger", obj, groups, total, found)
end
-- A surface's centre now: a compact one by getLayoutClassCollisionIndepSurfBoundary (built for this frame on call);
-- a full one from the multi-dependency boundary cache (collision work +0x70) when this frame has built it.
local function centre(sf)
    local lc = layoutOf(sf.obj)
    if lc == 0 then return nil end
    if not sf.full then
        local ok, p = pcall(function() return addr(game.call.getLayoutClassCollisionIndepSurfBoundary(lc, sf.gi, sf.s)) end)
        if not ok or p == 0 then return nil end
        return { x = mem.read_f32(p), y = mem.read_f32(p + 4), z = mem.read_f32(p + 8) }
    end
    local cw = mem.read_u32(lc + 0x174)
    if cw == 0 then return nil end
    local flags, elems = mem.read_u32(cw + 0x70 + 8), mem.read_u32(cw + 0x70 + 0x14)
    if mem.read_u8(flags + sf.slot) == 0 then return nil end
    local p = elems + sf.slot * 16
    return { x = mem.read_f32(p), y = mem.read_f32(p + 4), z = mem.read_f32(p + 8) }
end

-- ------------------------------------------------------------------ hits
local hits = {}
local function isMember(obj)
    for _, m in ipairs(members) do
        if m == obj then return true end
    end
    return false
end
hook.observe("SendCharaAttackMsg", function(calls)
    for _, c in ipairs(calls) do
        if boss ~= 0 and isMember(c.targetObj) then
            local okA, attr = pcall(function()
                return string.format("0x%x", game.call.nico_GetGeometryPointerAttr(addr(c.param4)))
            end)
            local geo = addr(c.param4)
            hits[#hits + 1] = string.format("to 0x%08x mode %s power %s surface %s node %d", c.targetObj,
                tostring(c.param5), tostring(c.attackParam), okA and attr or "?",
                geo ~= 0 and (mem.read_u32(geo + 4) & 0xFFFF) or -1)
        end
    end
end)

-- ------------------------------------------------------------------ the sight's own aim
local function vec(a)
    return { x = mem.read_f32(a), y = mem.read_f32(a + 4), z = mem.read_f32(a + 8) }
end
local function wrap(a)
    while a > 180 do a = a - 360 end
    while a < -180 do a = a + 360 end
    return a
end
local function toward(o, t)
    local dx, dy, dz = t.x - o.x, t.y - o.y, t.z - o.z
    local h = math.sqrt(dx * dx + dz * dz)
    return math.deg(math.atan(dx, dz)), math.deg(math.atan(dy, h)), math.sqrt(h * h + dy * dy)
end
local function sight()
    local w = addr(game.call.GetSCRCharaAIWorkPtr(playerObj()))
    if w == 0 then return nil end
    local m, o = vec(w + 0x30), vec(w + 0x4A0)
    if m.x == 0 and m.y == 0 and m.z == 0 then return nil end
    local yaw, pitch = toward(o, m)
    return { yaw = yaw, pitch = pitch, o = o, m = m }
end
-- The target the sight is nearest to now: a weak surface's centre, else a node, 6..40 from the arrow's start and
-- 0.5 above the ground.
local function pickTarget(s)
    local best, bc
    local function consider(t, what)
        local g = colossus.terrain(0, t.x, t.z)
        if not g or t.y - g < 0.5 then return end
        local ty, tp, d = toward(s.o, t)
        if d < 6 or d > 40 then return end
        local cost = math.abs(wrap(ty - s.yaw)) + math.abs(tp - s.pitch)
        if not bc or cost < bc then best, bc = { t = t, what = what, d = d }, cost end
    end
    for k, sf in ipairs(surfaces) do
        local c = centre(sf)
        if c then consider(c, "weak surface " .. k) end
    end
    if not best then
        for _, n in ipairs(nodes()) do consider(n, "node " .. n.i) end
    end
    return best
end
local sense = { x = 1, y = -1 } -- run 2: the stick right turned the sight +1.99 deg, down -1.73 deg
local function riding()
    local a = agro.state()
    return a and a.riding
end
-- One draw: held until the sight holds on a target for 2 ticks (after the full draw) or `limit` ticks pass.
local function drawAndShoot(label, limit)
    colossus.press("square", limit + 200)
    local s
    for _ = 1, 150 do
        coroutine.yield()
        s = sight()
        if s then break end
    end
    if not s then
        colossus.press("square", 0)
        return nil, "the sight never came on"
    end
    local steady, cur, ey, ep, pick = 0, nil, 999, 999, nil
    local function mag(e)
        local a = math.abs(e)
        if a < 0.4 then return 0 end
        return math.min(1.0, 0.4 + 0.03 * a)
    end
    for k = 1, limit do
        if not riding() then
            colossus.press("square", 0)
            return nil, "unseated while drawn"
        end
        s = sight()
        if not s then break end
        pick = pickTarget(s)
        if pick then
            if cur ~= pick.what then steady, cur = 0, pick.what end
            local ty, tp = toward(s.o, pick.t)
            ey, ep = wrap(ty - s.yaw), tp - s.pitch
            colossus.sticks { lx = (ey >= 0 and 1 or -1) * sense.x * mag(ey),
                ly = (ep >= 0 and 1 or -1) * sense.y * mag(ep), ticks = 2 }
            steady = (math.abs(ey) < 1.0 and math.abs(ep) < 1.0) and steady + 1 or 0
            if steady >= 2 and k >= 45 then
                colossus.press("square", 0)
                say("%s: released at %s, %.2f out, after %d ticks drawn, riding %s: yaw error %.2f, pitch error %.2f",
                    label, pick.what, pick.d, k, tostring(riding()), ey, ep)
                return pick
            end
        else
            steady, cur = 0, nil
        end
        coroutine.yield()
    end
    colossus.press("square", 0)
    return nil, string.format("no hold in %d ticks (last %s, errors %.1f %.1f)", limit, tostring(cur), ey, ep)
end

-- ------------------------------------------------------------------ Agro
local function agroLine(label)
    local a = agro.state()
    if not a then
        say("%s: Agro not in the world", label)
        return nil
    end
    local p = player()
    say("%s: Agro at %.2f %.2f %.2f yaw %.1f riding %s | player %s at %.2f %.2f %.2f", label, a.x, a.y, a.z, a.yaw,
        tostring(a.riding), a.player_mode, p.x, p.y, p.z)
    return a
end
local mounts = 0
local function mount()
    for _, side in ipairs({ -1.1, 1.1 }) do
        local a = agro.state()
        if not a then return false end
        local yaw = math.rad(a.yaw)
        local rx, rz = math.cos(yaw), -math.sin(yaw)
        local px, pz = a.x + side * rx, a.z + side * rz
        colossus.place_player(px, player().y + 0.5, pz, math.deg(math.atan(a.x - px, a.z - pz)))
        wait(20)
        colossus.press("triangle", 4)
        for _ = 1, 8 do
            wait(30)
            local s = agro.state()
            if s and s.riding then
                mounts = mounts + 1
                agroLine("mounted from side " .. side)
                return true
            end
        end
    end
    return false
end
local function selectWeapon(w)
    for _ = 1, 8 do
        if game.call.getSelectWeapon() == w then break end
        colossus.press("right", 2)
        wait(60)
    end
    return game.call.getSelectWeapon() == w
end

-- ------------------------------------------------------------------ steps
local function waitPlay()
    local steady = 0
    for _ = 1, 60000 do
        local ok, p = pcall(player)
        steady = (ok and p.mode == "DEFAULT" and p.hp > 0 and inPlay()) and steady + 1 or 0
        if steady >= 300 then return true end
        coroutine.yield()
    end
    return false
end

local function main()
    stage("start")
    local home
    for _ = 1, 20000 do
        coroutine.yield()
        local ok, p = pcall(player)
        if ok and not home and p.mode == "DEFAULT" then home = p end
        members = bossMembers()
        boss = members[1] or 0
        if boss ~= 0 and ok and home and dist2(p, home) > 200 then break end
    end
    if boss == 0 or not waitPlay() then
        say("FAIL: no fight")
        stage("failed")
        return
    end
    members = bossMembers()
    boss = members[1] or 0
    local bp = objPos(boss)
    say("Dirge: obj 0x%08x at %.2f %.2f %.2f, %d boss-group object(s); %s", boss, bp and bp.x or 0, bp and bp.y or 0,
        bp and bp.z or 0, #members, lifeLine())
    partsLine()
    stage("in-play")
    local deathCell = mem.cell_info("playerEnableDeath").address
    local deathOn = mem.read_u32(deathCell)
    mem.write_u32(deathCell, 0)
    for _, m in ipairs(members) do scanObj(m) end
    for k, sf in ipairs(surfaces) do
        if k <= 16 then
            local c = centre(sf)
            say("surface %d: obj 0x%08x group %d %s %d attribute 0x%08x%08x centre %s", k, sf.obj, sf.gi,
                sf.full and "full" or "compact", sf.s, sf.hi, sf.lo,
                c and string.format("(%.2f, %.2f, %.2f)", c.x, c.y, c.z) or "not built this frame")
        end
    end
    agroLine("Agro at the fight")
    if not mount() then
        say("FAIL: not mounted")
        stage("failed")
        mem.write_u32(deathCell, deathOn)
        return
    end
    say("bow: %s", tostring(selectWeapon(4)))
    stage("mounted")

    local shots, onBoss, draws, t0 = 0, 0, 0, tick
    while shots < 10 and tick - t0 < 14000 do
        if not riding() then
            say("unseated at tick %d (player %s)", tick, player().mode)
            if mounts >= 8 or not mount() then break end
            selectWeapon(4)
        end
        draws = draws + 1
        local _, before, life0 = lifeLine()
        hits = {}
        local pick, why = drawAndShoot(string.format("draw %d", draws), 900)
        if pick then
            shots = shots + 1
            wait(90)
            local _, after, life1 = lifeLine()
            say("shot %d at %s: %d hit message(s) on the boss group: %s", shots, pick.what, #hits,
                table.concat(hits, " | "))
            if #hits > 0 then onBoss = onBoss + 1 end
            local changed = {}
            for i = 1, #after do
                if before[i] and (after[i][2] ~= before[i][2] or after[i][3] ~= before[i][3]) then
                    changed[#changed + 1] = string.format("part %d save rows %.3f %.3f -> %.3f %.3f (of %.3f)", i - 1,
                        before[i][2], before[i][3], after[i][2], after[i][3], after[i][1])
                end
            end
            say("shot %d: colossus life %.3f -> %.3f; %s", shots, life0 or -1, life1 or -1,
                #changed > 0 and table.concat(changed, "; ") or "no weak point changed")
        else
            local p, q = player(), objPos(boss)
            say("draw %d: %s; Dirge root %s, %.1f away", draws, tostring(why),
                q and string.format("%.1f %.1f %.1f", q.x, q.y, q.z) or "?", q and dist2(p, q) or -1)
            wait(30)
        end
    end
    say("set: %d shots in %d draws, %d with a hit on the boss group, %d mounts; %s", shots, draws, onBoss, mounts,
        lifeLine())
    mem.write_u32(deathCell, deathOn)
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
