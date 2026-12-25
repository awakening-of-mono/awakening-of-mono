-- The explosive arrow's burst on a colossus and in water,
-- headless. The burst (cell arrowExpHitLws) kicks an LWS whose damage tracks send volume letters of sheet types 10, 4
-- and 9. Two places, picked by the run:
--   fight (--boss 1, Valus; AOM_BOSS_SKIP_INTRO=300): explosive arrows at the ground beside his foot (the burst
--     alone) and at his leg (the strike and the burst). Per shot: every attack message and damage letter on the boss
--     group, his damage class each tick while it holds a sheet, his control mode changes, his life and his weak
--     points' life before and after.
--   water (a New Game, no boss within 4000 ticks of play): a mod water body 0.5 over the stand on the field east of the
--     shrine,
--     the player wading in it, an added RUINS_WALL_C named for arrows (placed.breaks_by) standing in it; a control
--     shot at dry ground outside the body (the host then holds that shooter for a burst), then a shot into the water 2
--     from the wall. Per shot:
--     arrowEnterWater, the arrow's states, the bursts kicked, every damage letter and the wall's, whether it broke.
-- Every shot is aimed by the game's own sight (square held, the left stick steering it), as
-- tests/mods/breakables_arrows_probe does; the arrow is never touched.
-- Test aids: the player is teleported (colossus.place_player) and cannot die (cell playerEnableDeath 0); the
-- explosive arrow is given and equipped (player.give / player.equip); the presses and sticks are the player's own.
local tick = 0
local function say(fmt, ...)
    log.info(string.format("[burst] " .. fmt, ...))
end
local function stage(name)
    say("STAGE %s tick=%d", name, tick)
end
local function wait(n)
    for _ = 1, n do coroutine.yield() end
end
local function addr(v)
    if type(v) == "number" then return v end
    if v == nil then return 0 end
    return struct.address(v)
end
local function me()
    local x, y, z, yaw, hp, grip, mode = colossus.player()
    return { x = x, y = y, z = z, yaw = yaw, hp = hp, grip = grip, mode = mode }
end
local function u32(name) return mem.read_u32(mem.cell_info(name).address) end
local function cstr(a)
    if a == 0 then return "" end
    local t = {}
    for i = 0, 47 do
        local b = mem.read_u8(a + i)
        if b == 0 then break end
        t[#t + 1] = string.char(b)
    end
    return table.concat(t)
end
local function lcOf(obj)
    if obj == 0 then return 0 end
    local ok, lc = pcall(game.call.GetLayoutClass, obj)
    return ok and addr(lc) or 0
end
local function objPos(obj)
    local lc = lcOf(obj)
    local p = lc ~= 0 and mem.read_u32(lc + 0x134) or 0
    if p == 0 then return nil end
    return { x = mem.read_f32(p), y = mem.read_f32(p + 4), z = mem.read_f32(p + 8) }
end
local function bossMembers()
    local ok, members = pcall(objects.group, struct.address(cell.gcGlobalVar, "bossGroup"))
    return ok and members or {}
end
local function playerObj()
    return addr(game.call.SCRGetFirstObj(struct.address(cell.gcGlobalVar, "playerGroup")))
end
local function sheetType(def)
    if not def or def == 0 then return -1 end
    local ok, t = pcall(mem.read_u32, def + 0x10)
    return ok and t or -1
end
local boss, members = 0, {}
local function isMember(o)
    for _, m in ipairs(members) do
        if m == o then return true end
    end
    return false
end

-- ------------------------------------------------------------------ what each shot does
local window = nil
local counts = nil
local function note(fmt_, ...)
    if window then window[#window + 1] = string.format(fmt_, ...) end
end
local function count(k)
    if counts then counts[k] = (counts[k] or 0) + 1 end
end
local burst0 = 0
hook.observe("SendCharaAttackMsg", function(calls)
    for _, c in ipairs(calls) do
        local t = addr(c.targetObj)
        local okA, attr = pcall(function()
            return string.format("0x%x", game.call.nico_GetGeometryPointerAttr(addr(c.param4)))
        end)
        note("attack: from 0x%08x to 0x%08x%s mode %s power %s, surface %s", c.attackObj or 0, t,
            isMember(t) and " (the boss group)" or "", tostring(c.param5), tostring(c.attackParam), okA and attr or "?")
        if isMember(t) then count("attack on the boss group") end
    end
end)
hook.observe("kickLWS", function(calls)
    local burst = mem.read_u32(mem.cell_info("arrowExpHitLws").address)
    for _, c in ipairs(calls) do
        if addr(c.gp) == burst then count("LWS kicked by the burst") end
    end
end)
hook.observe("arrowEnterWater", function(calls)
    for _ = 1, #calls do count("arrowEnterWater") end
end)
-- per window: the sheet types each letter owner sent, and the letters the boss group took by owner
local ownerSent, bossFrom = nil, nil
hook.observe("SendDamageLetter", function(calls)
    for _, c in ipairs(calls) do
        local o, t = addr(c.ownerObj), sheetType(c.damageDef)
        count("SendDamageLetter type " .. t)
        if ownerSent then
            ownerSent[o] = ownerSent[o] or {}
            ownerSent[o][t] = (ownerSent[o][t] or 0) + 1
        end
    end
end)
-- the letters a boss-group object or a breakable (an lws orient object, type 22: the added wall) takes
hook.observe("CheckDamageLetter", function(calls)
    for _, c in ipairs(calls) do
        local o = addr(c.obj)
        local okT, objType = pcall(mem.read_u8, o + 8)
        if isMember(o) or (okT and objType == 22) then
            local l = addr(c.letterData)
            local ok, kind, sheet = pcall(function() return mem.read_u32(l), mem.read_u32(l + 20) end)
            if ok then
                local who = isMember(o) and "boss group" or "breakable"
                local owner = mem.read_u32(l + 16)
                note("CheckDamageLetter: %s obj 0x%08x (type %d) %s letter, sheet type %d", who, o, mem.read_u8(o + 8),
                    kind == 1 and "direct" or (kind == 0 and "volume" or tostring(kind)), sheetType(sheet))
                count(string.format("letter on the %s, type %d", who, sheetType(sheet)))
                if bossFrom and kind == 0 then
                    bossFrom[owner] = bossFrom[owner] or {}
                    local k = who .. " " .. sheetType(sheet)
                    bossFrom[owner][k] = (bossFrom[owner][k] or 0) + 1
                end
            end
        end
    end
end)
hook.observe("SCRConditionDamagedColType", function(calls)
    for _, c in ipairs(calls) do
        if isMember(addr(c.charaObj)) then count("SCRConditionDamagedColType on the boss group") end
    end
end, 4096)
local function openWindow()
    window, counts, ownerSent, bossFrom = {}, {}, {}, {}
end
-- an owner whose letters were all of sheet types 4, 9 and 10 (the burst's kicked LWS sends those three alone)
local function burstLike(sent)
    for t in pairs(sent) do
        if t ~= 4 and t ~= 9 and t ~= 10 then return false end
    end
    return true
end
local function ownerLines(what)
    local os_, bf = ownerSent or {}, bossFrom or {}
    for o, sent in pairs(os_) do
        local ts, took = {}, {}
        for t, n in pairs(sent) do ts[#ts + 1] = string.format("%d x%d", t, n) end
        table.sort(ts)
        for k, n in pairs(bf[o] or {}) do took[#took + 1] = string.format("%s x%d", k, n) end
        table.sort(took)
        say("%s: owner 0x%08x (type %d)%s sent %s; taken: %s", what, o, mem.read_u8(o + 8),
            burstLike(sent) and " [the burst's: 4/9/10 only]" or "", table.concat(ts, ", "),
            #took > 0 and table.concat(took, ", ") or "none")
    end
    ownerSent, bossFrom = nil, nil
end
local function closeWindow(what)
    local w, c = window or {}, counts or {}
    window, counts = nil, nil
    local seen, order = {}, {}
    for _, line in ipairs(w) do
        if not seen[line] then
            seen[line] = 0
            order[#order + 1] = line
        end
        seen[line] = seen[line] + 1
    end
    local cs = {}
    for k, v in pairs(c) do cs[#cs + 1] = string.format("%s x%d", k, v) end
    table.sort(cs)
    say("%s: %s", what, #cs > 0 and table.concat(cs, "; ") or "nothing counted")
    for i = 1, math.min(#order, 14) do say("%s:   %s (x%d)", what, order[i], seen[order[i]]) end
    ownerLines(what)
end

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
local function newArrow(before)
    for _, a in ipairs(player.arrows()) do
        if a.state == 0 and a.age < 0.5 then
            local old = false
            for _, b in ipairs(before) do
                if math.abs(a.x - b.x) < 0.01 and math.abs(a.z - b.z) < 0.01 then old = true end
            end
            if not old then return a end
        end
    end
end
local function aimShot(label, target, tol, min)
    local before = player.arrows()
    colossus.press("square", 900)
    local s
    for _ = 1, 150 do
        coroutine.yield()
        s = sight()
        if s then break end
    end
    if not s then
        colossus.press("square", 0)
        say("%s: the sight never came on (weapon %d, mode %s)", label, game.call.getSelectWeapon(), me().mode)
        return nil
    end
    local function push(lx, ly)
        for _ = 1, 8 do
            colossus.sticks { lx = lx, ly = ly, ticks = 2 }
            coroutine.yield()
        end
        wait(6)
    end
    local s0 = sight()
    push(0.7, 0)
    local s1 = sight()
    push(0, 0.7)
    local s2 = sight()
    local dYaw = (s0 and s1) and wrap(s1.yaw - s0.yaw) or 0
    local dPitch = (s1 and s2) and (s2.pitch - s1.pitch) or 0
    local sx, sy = dYaw < 0 and -1 or 1, dPitch < 0 and -1 or 1
    local ey, ep, dist, steady, i = 999, 999, 0, 0, 0
    local hist = {}
    local function mag(e)
        local a = math.abs(e)
        if a < tol * 0.4 then return 0 end
        return math.min(1.0, 0.36 + 0.025 * a)
    end
    for k = 1, 360 do
        i = k
        s = sight()
        local t = target()
        if not s or not t then break end
        local ty, tp
        ty, tp, dist = toward(s.o, t)
        ey, ep = wrap(ty - s.yaw), tp - s.pitch
        hist[k] = { ey, ep }
        local h = hist[k - 12]
        if h then
            if math.abs(ey) > tol and math.abs(ey) > math.abs(h[1]) + 1.5 then
                sx = -sx
                hist = {}
            elseif math.abs(ep) > tol and math.abs(ep) > math.abs(h[2]) + 1.5 then
                sy = -sy
                hist = {}
            end
        end
        colossus.sticks { lx = (ey >= 0 and 1 or -1) * sx * mag(ey), ly = (ep >= 0 and 1 or -1) * sy * mag(ep), ticks = 2 }
        steady = (math.abs(ey) < tol and math.abs(ep) < tol) and steady + 1 or 0
        if steady >= 4 and k >= (min or 20) then break end
        coroutine.yield()
    end
    colossus.press("square", 0)
    say("%s: released after %d aim ticks: yaw error %.2f, pitch error %.2f, target %.2f out", label, i, ey, ep, dist)
    local arrow
    for _ = 1, 60 do
        coroutine.yield()
        arrow = newArrow(before)
        if arrow then break end
    end
    if not arrow then
        say("%s: no arrow (weapon %d, mode %s)", label, game.call.getSelectWeapon(), me().mode)
        return nil
    end
    local start, last, states, wet = arrow, arrow, { tostring(arrow.state) }, false
    for _ = 1, 300 do
        coroutine.yield()
        local found
        for _, a in ipairs(player.arrows()) do
            if math.abs(a.x - last.x) < 8 and math.abs(a.z - last.z) < 8 and math.abs(a.y - last.y) < 8 and a.kind == start.kind then
                found = a
            end
        end
        if not found then break end
        if tostring(found.state) ~= states[#states] then states[#states + 1] = tostring(found.state) end
        wet = wet or found.in_water
        last = found
        if found.state ~= 0 and found.state ~= 6 and found.state ~= 8 then break end
    end
    say("%s: %s from (%.2f, %.2f, %.2f); last seen at (%.2f, %.2f, %.2f), states %s, in water %s, age %.2f", label,
        start.kind, start.x, start.y, start.z, last.x, last.y, last.z, table.concat(states, ">"), tostring(wet), last.age)
    return start, last
end
local function selectWeapon(w)
    for _ = 1, 8 do
        if game.call.getSelectWeapon() == w then break end
        colossus.press("right", 2)
        wait(60)
    end
    say("weapon in hand %d (wanted %d)", game.call.getSelectWeapon(), w)
    return game.call.getSelectWeapon() == w
end
local function explosive()
    local okG, eG = pcall(player.give, "explosive_arrow")
    local okE, eE = pcall(player.equip, "explosive_arrow")
    say("explosive arrow: give %s %s, equip %s %s", tostring(okG), tostring(eG), tostring(okE), tostring(eE))
    return selectWeapon(7)
end

-- ------------------------------------------------------------------ the fight
local function bossWork()
    local ai = addr(game.call.GetSCRCharaAIWorkPtr(boss))
    return ai ~= 0 and mem.read_u32(ai) or 0
end
local function lifeLine()
    local w = bossWork()
    if w == 0 then return "no boss work" end
    local parts, n = mem.read_u32(w + 0x10), mem.read_u32(w + 0x54)
    local out = {}
    for i = 0, math.min(n, 8) - 1 do out[#out + 1] = string.format("%.3f", mem.read_f32(parts + i * 0x58 + 0x1C)) end
    return string.format("life %.3f of %.3f, weak points %s", mem.read_f32(w + 0x44), mem.read_f32(w + 0x40),
        table.concat(out, " "))
end
local function modeOf(obj)
    local cc = addr(game.call.GetCharacterClass(obj))
    if cc == 0 then return "-" end
    local rec = mem.read_u32(struct.address(struct.CharacterClass(cc), "controlMode"))
    if rec == 0 then return "-" end
    local ok, name = pcall(cstr, mem.read_u32(rec + 8))
    if ok and #name > 0 and not name:find("[^%w_]") then return name end
    return string.format("0x%08x", rec)
end
local function damageOf(obj)
    local cc = addr(game.call.GetCharacterClass(obj))
    if cc == 0 then return nil end
    local d = struct.CharacterClass(cc).damage
    return d.damageType, d.damageDef, d.damageAmount, d.damageLock
end
local function nodes()
    local out = {}
    local lc, root = lcOf(boss), objPos(boss)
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
-- The tick-by-tick watch over one shot: the boss group's damage classes while they hold a sheet, his control modes.
local function lifeNow()
    local w = bossWork()
    return w ~= 0 and mem.read_f32(w + 0x44) or -1
end
local function watch(label, n)
    local modes, last, dmg, lifes = {}, nil, {}, {}
    local life0, t0 = lifeNow(), tick
    for _ = 1, n do
        coroutine.yield()
        local l = lifeNow()
        if l ~= life0 then
            lifes[#lifes + 1] = string.format("%.3f -> %.3f at +%d", life0, l, tick - t0)
            life0 = l
        end
        local m = modeOf(boss)
        if m ~= last then
            modes[#modes + 1] = string.format("%s@%d", m, tick)
            last = m
        end
        for _, o in ipairs(members) do
            local t, def, amount, lock = damageOf(o)
            if t and t ~= 0 then
                local k = string.format("obj 0x%08x damage type %d sheet type %d amount %.2f lock %d at +%d", o, t,
                    sheetType(def), amount, lock, tick - t0)
                dmg[k] = (dmg[k] or 0) + 1
            end
        end
    end
    local ds = {}
    for k, v in pairs(dmg) do ds[#ds + 1] = string.format("%s (%d ticks)", k, v) end
    table.sort(ds)
    say("%s: his control modes %s; his life %s", label, table.concat(modes, " > "),
        #lifes > 0 and table.concat(lifes, ", ") or "unchanged")
    say("%s: the boss group's damage classes holding a sheet: %s", label, #ds > 0 and table.concat(ds, "; ") or "none")
end
local function fight()
    members = bossMembers()
    boss = members[1] or 0
    local bp = objPos(boss) or { x = 0, y = 0, z = 0 }
    say("fight: boss 0x%08x at (%.2f, %.2f, %.2f), %d boss-group object(s), mode %s; %s", boss, bp.x, bp.y, bp.z,
        #members, modeOf(boss), lifeLine())
    if not explosive() then return end
    -- the control: a window with no shot, the player put as for one
    do
        local ns, root = nodes(), objPos(boss)
        local foot
        for _, n in ipairs(ns) do
            if not foot or n.y < foot.y then foot = n end
        end
        if foot and root then
            local dx, dz = foot.x - root.x, foot.z - root.z
            local l = math.max(0.5, math.sqrt(dx * dx + dz * dz))
            local sx, sz = foot.x + dx / l * 14, foot.z + dz / l * 14
            colossus.place_player(sx, (placed.ground(sx, sz, foot.y + 40) or foot.y) + 1.5, sz, 0)
        end
        wait(45)
        openWindow()
        watch("no shot", 150)
        closeWindow("no shot")
    end
    local shots = {
        { "the ground beside his foot", "ground" }, { "the ground beside his foot again", "ground" },
        { "his leg", "leg" }, { "his leg again", "leg" },
    }
    for _, s in ipairs(shots) do
        members = bossMembers()
        local ns = nodes()
        local root = objPos(boss)
        -- the foot: his lowest node; the stand 14 out from it, on the side away from his root
        local foot
        for _, n in ipairs(ns) do
            if not foot or n.y < foot.y then foot = n end
        end
        if not foot or not root then
            say("%s: no nodes for him (%d), skipped", s[1], #ns)
        else
        local dx, dz = foot.x - root.x, foot.z - root.z
        local l = math.sqrt(dx * dx + dz * dz)
        if l < 0.5 then dx, dz, l = 1, 0, 1 end
        dx, dz = dx / l, dz / l
        local sx, sz = foot.x + dx * 14, foot.z + dz * 14
        local gy = placed.ground(sx, sz, foot.y + 40) or foot.y
        colossus.place_player(sx, gy + 1.5, sz, math.deg(math.atan(-dx, -dz)))
        wait(45)
        local target
        if s[2] == "ground" then
            target = function()
                local f = nil
                for _, n in ipairs(nodes()) do
                    if n.i == foot.i then f = n end
                end
                f = f or foot
                local tx, tz = f.x + dx * 2.0, f.z + dz * 2.0
                return { x = tx, y = placed.ground(tx, tz, f.y + 10) or f.y, z = tz }
            end
        else
            -- the node of his nearest leg about 3 above the foot
            local best, bd
            for _, n in ipairs(ns) do
                local d = math.abs(n.y - (foot.y + 3)) + 0.3 * math.sqrt((n.x - foot.x) ^ 2 + (n.z - foot.z) ^ 2)
                if not bd or d < bd then best, bd = n, d end
            end
            target = function()
                for _, n in ipairs(nodes()) do
                    if n.i == best.i then return n end
                end
                return best
            end
        end
        local before = lifeLine()
        say("%s: foot node %d at (%.2f, %.2f, %.2f), the player at (%.2f, %.2f), %s", s[1], foot.i, foot.x, foot.y, foot.z,
            sx, sz, before)
        openWindow()
        aimShot(s[1], target, 1.5, 40)
        watch(s[1], 150)
        closeWindow(s[1])
        say("%s: before %s; after %s", s[1], before, lifeLine())
        end
    end
end

-- ------------------------------------------------------------------ the water
-- A mod water body over the flattest 30 x 30 square of the field east of the shrine, the player wading in it so the
-- arrow enters the water from above (the arrow's water test, arrow_water_main, asks GetWaterSurfacePositionY, which
-- answers a mod body as it answers the game's lakes).
local function inWater()
    if not explosive() then return end
    local FX, FZ = 150, -294
    for i = 1, 2400 do
        colossus.place_player(FX, 400, FZ, 0)
        coroutine.yield()
        if i > 60 and colossus.terrain(0, FX, FZ) then break end
    end
    local best
    for cx = FX - 30, FX + 60, 15 do
        for cz = FZ - 45, FZ + 45, 15 do
            local lo, hi, ok = 1e9, -1e9, true
            for dx = -15, 15, 5 do
                for dz = -25, 15, 5 do
                    local g = colossus.terrain(0, cx + dx, cz + dz)
                    if g then lo, hi = math.min(lo, g), math.max(hi, g) else ok = false end
                end
            end
            if ok and (not best or hi - lo < best.hi - best.lo) then best = { x = cx, z = cz, lo = lo, hi = hi } end
        end
    end
    if not best then
        say("water: no ground at the field: FAIL")
        return
    end
    local X, Z = best.x, best.z
    -- the surface 0.5 over the stand's ground, so he wades (run 33 put it 0.7 over the square's highest point and he
    -- swam, 1.4 deep); the shot's point the first along the line 0.3 or more under it
    local P = { x = X, z = Z - 5 }
    P.y = colossus.terrain(0, P.x, P.z) or best.lo
    local surface = P.y + 0.5
    local W
    for dz = 8, 14 do
        local y = colossus.terrain(0, X, Z + dz)
        if y and y < surface - 0.3 then
            W = { x = X, y = y, z = Z + dz }
            break
        end
    end
    if not W then
        say("water: no ground 0.3 under the surface along the line from the stand at %.2f: FAIL", P.y)
        return
    end
    water.add("burst_pond", { x = X, z = Z, w = 30, d = 30, y = surface })
    say("water: square (%.1f, %.1f) ground %.2f..%.2f, body 30 x 30 surface %.2f (water.at %s); the stand (%.2f, %.2f, %.2f), the shot's point (%.2f, %.2f, %.2f), %.2f under the surface",
        X, Z, best.lo, best.hi, surface, tostring(water.at(W.x, W.z)), P.x, P.y, P.z, W.x, W.y, W.z, surface - W.y)
    -- the wall's foot 2 across the shot's line from its point; unturned it runs about 8 along +x, away from the line
    local wx, wz = W.x + 2, W.z
    local wy = colossus.terrain(0, wx, wz) or W.y
    local id = placed.add { object = "RUINS_WALL_C", stage = 364, x = wx, y = wy, z = wz, rot = { 0, 0, 0 } }
    local a
    for _ = 1, 1800 do
        for _, x in ipairs(placed.added()) do
            if x.id == id then a = x end
        end
        if a and a.placed then break end
        colossus.place_player(P.x, P.y + 1.5, P.z, 0)
        coroutine.yield()
    end
    placed.breaks_by(id, { "arrow" })
    say("water: wall %s placed %s at (%.2f, %.2f, %.2f), its top %s, breaks_by {arrow}", id, tostring(a and a.placed),
        wx, wy, wz, tostring(placed.ground(wx + 1, wz, wy + 20)))
    local function broken()
        for _, x in ipairs(placed.added()) do
            if x.id == id then return x.broken end
        end
    end
    local yawTo = function(t) return math.deg(math.atan(t.x - P.x, t.z - P.z)) end
    local shots = {
        { "control: dry ground outside the body, 33 from the wall, out of the water",
            function() return { x = X - 12, y = colossus.terrain(0, X - 12, Z - 22) or P.y, z = Z - 22 } end },
        { "the water, 2 from the wall", function() return W end },
    }
    for _, s in ipairs(shots) do
        colossus.place_player(P.x, P.y + 1.5, P.z, yawTo(s[2]()))
        wait(60)
        openWindow()
        aimShot(s[1], s[2], 1.2, 40)
        wait(150)
        closeWindow(s[1])
        say("%s: the wall broken %s", s[1], tostring(broken()))
    end
    placed.restore()
    water.remove("burst_pond")
end

local function waitPlay(n)
    local steady = 0
    for _ = 1, n do
        local ok, p = pcall(me)
        local playing = u32("vschedGameTimeExec") == 1 and u32("__gameMode") & 1 == 0
        steady = (ok and playing and p.mode == "DEFAULT" and p.hp > 0) and steady + 1 or 0
        if steady >= 300 then return true end
        coroutine.yield()
    end
    return false
end

local function main()
    stage("start")
    waitPlay(30000)
    stage("in-play")
    -- a boss jump (--boss N --warp-after 3400) puts the player in the arena some ticks after the New Game's first play
    for _ = 1, 4000 do
        members = bossMembers()
        if #members > 0 then break end
        coroutine.yield()
    end
    local deathCell = mem.cell_info("playerEnableDeath").address
    local deathOn = mem.read_u32(deathCell)
    if #members > 0 then
        waitPlay(20000)
        mem.write_u32(deathCell, 0)
        fight()
        stage("fight")
    else
        mem.write_u32(deathCell, 0)
        inWater()
        stage("water")
    end
    say("player.reset %d", player.reset())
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
