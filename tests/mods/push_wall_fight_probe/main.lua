-- The push wall fight probe: with
-- the boss jump (--boss N --warp-after 3400, AOM_BOSS_SKIP_INTRO=300) it waits until the player is in play in the
-- arena, then drops the player round the colossus's pelvis node and lets him fall: a ring of body-local angles and
-- radii (model units, scaled by the belly-to-chest node distance), from a height above the walls. Each drop logs a
-- DROP line: collisionSlideExceptionCheck's calls on ACTION 25 records tick by tick (collide / pass), split by the
-- collision's owner, where the first one met him, and where he ended: on the body (the layout's geometry pointer
-- names the colossus) or below. data/plan.json "action" rewrites the colossus's ACTION 25 records before the drops:
-- 27 (collisionSlideExceptionCheck always passes it) or 0 (a plain wall for every motion). The runs are
-- deterministic up to the first contact. Test aids: the drops are placements in the air, and HP is topped up every
-- tick.
local plan = json.load("plan.json") or {}
local PELVIS, CHEST, CHEST_LEN = plan.pelvis or 0, plan.chest or 10, plan.chest_len or 3.0
local HEIGHT = plan.height or 8.5
local RADII = plan.radii or { 3.5, 4.5, 5.5 }
local ANGLES = plan.angles or 16
local TICKS = plan.ticks or 200
local tick = 0

local function say(fmt, ...)
    log.info(string.format("[push-wall] " .. fmt, ...))
end
local function addr(v)
    if type(v) == "number" then return v end
    if v == nil then return 0 end
    return struct.address(v)
end
local function pl()
    local ok, x, y, z, yaw, hp, grip, mode = pcall(colossus.player)
    if not ok then return nil end
    return { x = x, y = y, z = z, mode = mode, hp = hp }
end
local function u32(name) return mem.read_u32(mem.cell_info(name).address) end
local function playing()
    local p = pl()
    return p and u32("vschedGameTimeExec") == 1 and u32("__gameMode") & 1 == 0 and p.hp > 0, p
end
local function bossObj()
    local ok, members = pcall(objects.group, struct.address(cell.gcGlobalVar, "bossGroup"))
    return ok and members[1] or 0
end
local function playerObj()
    local ok, o = pcall(game.call.SCRGetFirstObj, struct.address(cell.gcGlobalVar, "playerGroup"))
    return ok and addr(o) or 0
end
local function lcOf(obj)
    if obj == 0 then return 0 end
    local ok, lc = pcall(game.call.GetLayoutClass, obj)
    return ok and addr(lc) or 0
end
-- The colossus frame: the pelvis node's world place, the root's yaw (the layout quaternion, as mods read it) and the
-- world size of one model unit.
local function frame(obj)
    local lc = lcOf(obj)
    if lc == 0 then return nil end
    local m = mem.read_u32(lc + 0x15C)
    local n = mem.read_u32(lc + 0x1B4) & 0xFFFF
    local q = mem.read_u32(lc + 0x13C)
    if m == 0 or n <= CHEST or q == 0 then return nil end
    local function node(i)
        local b = m + i * 64
        return mem.read_f32(b + 48), mem.read_f32(b + 52), mem.read_f32(b + 56)
    end
    local px, py, pz = node(PELVIS)
    local cx, cy, cz = node(CHEST)
    local hx, hy, hz = node(plan.belly or 9)
    local len = math.sqrt((cx - hx) ^ 2 + (cy - hy) ^ 2 + (cz - hz) ^ 2)
    local yaw = -2 * math.atan(mem.read_f32(q + 4), mem.read_f32(q + 12))
    return { x = px, y = py, z = pz, yaw = yaw, s = len / CHEST_LEN, c = math.cos(yaw), sn = math.sin(yaw) }
end
local function toLocal(f, x, y, z)
    local dx, dy, dz = x - f.x, y - f.y, z - f.z
    return (f.c * dx - f.sn * dz) / f.s, dy / f.s, (f.sn * dx + f.c * dz) / f.s
end
local function toWorld(f, lx, ly, lz)
    lx, ly, lz = lx * f.s, ly * f.s, lz * f.s
    return f.x + f.c * lx + f.sn * lz, f.y + ly, f.z - f.sn * lx + f.c * lz
end

-- An owner counts as the colossus's when it is the boss object, names it as its owner or alias, or sits within 40
-- of the pelvis; any other is the static ground's.
local BOSS, PELVIS_AT = 0, nil
local REWRITE = {}
local wallAddrs, wallList, owners = {}, {}, {}
-- plan.action: every ACTION 25 record in an owner's attribute table (collision data +0x20 -> header; +0x30 the
-- count, +0x34 the table, 0x10 a record) rewritten to that ACTION. The tables move while the game streams, so an
-- owner's table is rewritten again whenever an ACTION 25 record of it is met.
local function rewriteTable(owner, why)
    local lc = lcOf(owner)
    local cd = lc ~= 0 and mem.read_u32(lc + 0x184) or 0
    local hdr = cd ~= 0 and mem.read_u32(cd + 0x20) or 0
    if hdr == 0 then return 0 end
    local n, base, done = mem.read_u32(hdr + 0x30), mem.read_u32(hdr + 0x34), 0
    for i = 0, math.min(n, 4096) - 1 do
        local a = base + i * 16
        local w = mem.read_u32(a)
        if (w >> 26) & 31 == 25 then
            mem.write_u32(a, (w & 0x83FFFFFF) | (plan.action << 26))
            REWRITE[a] = true
            done = done + 1
        end
    end
    say("rewrote %d of %d records of owner 0x%08x (table 0x%08x) to ACTION %d (%s)", done, n, owner, base,
        plan.action, why)
    return done
end
local function fresh() return { r1 = 0, r0 = 0, o1 = 0, o0 = 0, first = nil } end
local acc = fresh()
local function cstr(a)
    if a == 0 then return "" end
    local t = {}
    for i = 0, 31 do
        local b = mem.read_u8(a + i)
        if b == 0 then break end
        t[#t + 1] = string.char(b)
    end
    return table.concat(t)
end
local function ownerKind(owner)
    local k = owners[owner]
    if k ~= nil then return k end
    local lc = lcOf(owner)
    local mine = false
    if lc ~= 0 then
        local name = cstr(mem.read_u32(lc + 0x130))
        local pp, d = mem.read_u32(lc + 0x134), -1
        local link1, link2 = mem.read_u32(lc + 0x1A4), mem.read_u32(lc + 0x194)
        if pp ~= 0 and PELVIS_AT then
            d = math.sqrt((mem.read_f32(pp) - PELVIS_AT.x) ^ 2 + (mem.read_f32(pp + 4) - PELVIS_AT.y) ^ 2 +
                (mem.read_f32(pp + 8) - PELVIS_AT.z) ^ 2)
        end
        mine = owner == BOSS or link1 == BOSS or link2 == BOSS or (d >= 0 and d < 40)
        say("ACTION 25 owner 0x%08x '%s' %.2f from the pelvis, owner 0x%08x alias 0x%08x nodes %d: %s", owner, name, d,
            link1, link2, mem.read_u32(lc + 0x1B4) & 0xFFFF, mine and "the colossus's" or "other")
    end
    owners[owner] = mine
    return mine
end
local ok, err = pcall(hook.observe, "collisionSlideExceptionCheck", function(calls)
    if BOSS == 0 then return end
    for i = 1, #calls do
        local c = calls[i]
        local okA, adr = pcall(game.call.GetCollisionDBAttributeAdr, c.collResult)
        adr = okA and addr(adr) or 0
        if adr ~= 0 then
            local w = mem.read_u32(adr)
            local action = (w >> 26) & 31
            if action == 25 or REWRITE[adr] then
                local owner = mem.read_u32(c.collResult)
                local group = (mem.read_u32(c.collResult + 4) >> 24) & 0x7F
                if ownerKind(owner) then
                    if plan.action and action == 25 then rewriteTable(owner, "met") end
                    if not wallAddrs[adr] then
                        wallAddrs[adr] = w
                        wallList[#wallList + 1] = adr
                        say("colossus wall record 0x%08x word 0x%08x_%08x group %d", adr, mem.read_u32(adr + 4), w,
                            group)
                    end
                    if c.ret ~= 0 then acc.r1 = acc.r1 + 1 else acc.r0 = acc.r0 + 1 end
                    if not acc.first and c.ret ~= 0 then
                        local okP, plane = pcall(game.call.GetCollisionDBPlane, c.collResult)
                        plane = okP and addr(plane) or 0
                        acc.first = { 0, 0, 0, 0, action, group }
                        if plane ~= 0 then
                            for k = 1, 4 do acc.first[k] = mem.read_f32(plane + (k - 1) * 4) end
                        end
                    end
                else
                    if c.ret ~= 0 then acc.o1 = acc.o1 + 1 else acc.o0 = acc.o0 + 1 end
                end
            end
        end
    end
end, 4096)
if not ok then say("cannot observe collisionSlideExceptionCheck: %s", tostring(err)) end
local function take()
    local a = acc
    acc = fresh()
    return a
end

local function topUp()
    pcall(function() game.call.setPlayerHp(game.call.getPlayerMaxHp()) end)
end
local function step()
    topUp()
    coroutine.yield()
end
local function onBody(boss)
    local lc = lcOf(playerObj())
    return lc ~= 0 and mem.read_u32(lc + 0x124) ~= 0 and mem.read_u32(lc + 0xC0) == boss
end
local function falling(mode)
    return mode:find("FALL") or mode:find("JUMP") or mode:find("FLY")
end

local function drop(phase, boss, ang, r)
    local a = math.rad(ang)
    local f
    for _ = 1, 4 do
        f = frame(boss)
        if not f then return say("DROP %s: no colossus frame", phase) end
        local x, y, z = toWorld(f, r * math.sin(a), HEIGHT, r * math.cos(a))
        colossus.place_player(x, y, z, 0)
        step()
    end
    take()
    local hits, passes, oh, op, first, modes, last, trace = 0, 0, 0, 0, nil, {}, nil, {}
    local t = 0
    while t < TICKS do
        step()
        t = t + 1
        local p = pl()
        f = frame(boss)
        if not p or not f then break end
        local lx, ly, lz = toLocal(f, p.x, p.y, p.z)
        local rr = math.sqrt(lx * lx + lz * lz)
        local w = take()
        hits, passes, oh, op = hits + w.r1, passes + w.r0, oh + w.o1, op + w.o0
        if w.r1 > 0 and not first then
            local n = w.first
            local nx = (f.c * n[1] - f.sn * n[3])
            local nz = (f.sn * n[1] + f.c * n[3])
            first = string.format("t %d at r %.2f h %.2f angle %.0f, plane local (%.2f, %.2f, %.2f, %.2f) action %d " ..
                "group %d", t, rr, ly, math.deg(math.atan(lx, lz)), nx, n[2], nz, n[4], n[5], n[6])
        end
        if w.r1 + w.r0 > 0 or t % 5 == 0 or t < 12 then
            trace[#trace + 1] = string.format("%d:%s r%.2f h%.2f a%.0f w%d/%d", t, p.mode, rr, ly,
                math.deg(math.atan(lx, lz)), w.r1, w.r0)
        end
        if p.mode ~= last then modes[#modes + 1] = p.mode .. "@" .. t end
        last = p.mode
        if t > 8 and not falling(p.mode) then break end
    end
    for _ = 1, 10 do step() end
    local p, fe = pl(), frame(boss)
    local lx, ly, lz = toLocal(fe, p.x, p.y, p.z)
    local where = onBody(boss) and "ON BODY" or "off body"
    say("DROP %s angle %d r %.1f: collide %d pass %d (other owners %d/%d); first %s; end t %d mode %s r %.2f h %.2f " ..
        "(%s); modes %s", phase, ang, r, hits, passes, oh, op, first or "none", t, p.mode,
        math.sqrt(lx * lx + lz * lz), ly, where, table.concat(modes, " "))
    if hits + passes > 0 or plan.trace_all then
        say("TRACE %s %d %.1f: %s", phase, ang, r, table.concat(trace, " "))
    end
    return hits, where
end

local function main()
    local steady = 0
    while steady < 300 do
        local okP, p = playing()
        local away = p and ((p.x + 300) ^ 2 + (p.z + 278) ^ 2) > 300 ^ 2
        steady = (okP and away) and steady + 1 or 0
        coroutine.yield()
    end
    local boss = bossObj()
    local f = boss ~= 0 and frame(boss)
    if not f then return say("STAGE failed: no colossus in the boss group (0x%08x)", boss) end
    BOSS, PELVIS_AT = boss, f
    local phase = "game"
    if plan.action then
        phase = "action" .. tostring(plan.action)
        -- the colossus's other objects: those whose layout names the boss object as its alias
        for _, g in ipairs(objects.groups()) do
            local okG, members = pcall(objects.group, g.key)
            for _, o in ipairs(okG and members or {}) do
                local lc = lcOf(o)
                if lc ~= 0 and mem.read_u32(lc + 0x194) == boss and mem.read_u32(lc + 0x184) ~= 0 then
                    rewriteTable(o, "before the drops")
                end
            end
        end
    end
    say("STAGE arena tick=%d boss 0x%08x pelvis (%.2f, %.2f, %.2f) yaw %.1f scale %.3f; phase %s", tick, boss, f.x, f.y,
        f.z, math.deg(f.yaw), f.s, phase)
    local total, landed = 0, 0
    for _, r in ipairs(RADII) do
        for k = 0, ANGLES - 1 do
            local h, where = drop(phase, boss, k * 360 // ANGLES, r)
            total = total + (h or 0)
            if where == "ON BODY" then landed = landed + 1 end
        end
    end
    say("PHASE %s done: %d collide calls on the colossus's walls, %d of %d drops ended on the body", phase, total,
        landed, #RADII * ANGLES)
    local list = {}
    for _, adr in ipairs(wallList) do list[#list + 1] = string.format("%d", adr) end
    say("RECORDS [%s]", table.concat(list, ", "))
    say("STAGE done tick=%d wall records %d", tick, #wallList)
end

local co = coroutine.create(main)
mod.on_tick(function()
    tick = tick + 1
    if coroutine.status(co) ~= "suspended" then return end
    local okR, e = coroutine.resume(co)
    if not okR then say("STAGE failed: %s", tostring(e)) end
end)
