-- Probe of placed.breaks_by with every kind of arrow, headless, from a New
-- Game straight to Cenobia's arena outside her fight:
--   (a) the game's own pole C2_SUB_COMMON_LAYOUT#8 shot with the bow: with no breaks_by, with {"sword"} (the arrow
--       meets it, the opt-in lacks the arrow), then with {"arrow"};
--   (b) the harpoon, the whistling arrow and the explosive arrow, each given and put in the weapon cycle by
--       player.give / player.equip (the game's item path) and shot at an added RUINS_WALL_C with {"arrow"}; the
--       explosive arrow first at the ground before the wall (its burst, not the arrow, reaching the wall) with
--       {"sword"} (the control), then with {"arrow"}.
-- Every shot is aimed by the game's own sight: square held, the left stick steering the sight until the line from the
-- arrow's start (PlayerWork +0x4A0) to the sight's point (+0x30) heads for the target; the arrow itself is never
-- touched. Every attack message and damage letter of each shot is logged.
-- Test aids: the player is teleported (colossus.place_player) and cannot die (cell playerEnableDeath 0); the weapons
-- are given and equipped (player.give / player.equip); the pad presses and sticks are the player's own. "STAGE done"
-- ends the run.
local tick = 0
local STAGE = 364 -- C2_SUB_COMMON_LAYOUT: Cenobia's ruins

local function say(fmt, ...)
    log.info(string.format("[breakables-arrows] " .. fmt, ...))
end
local function stage(name)
    say("STAGE %s tick=%d", name, tick)
end
local function wait(n)
    for _ = 1, n do
        coroutine.yield()
    end
end
local function me()
    local x, y, z, yaw, hp, grip, mode = colossus.player()
    return { x = x, y = y, z = z, yaw = yaw, hp = hp, grip = grip, mode = mode }
end
local function fmt(v)
    return v and string.format("%.2f", v) or "-"
end
local function addr(v)
    if type(v) == "number" then return v end
    if v == nil then return 0 end
    return struct.address(v)
end
local function tops(x, y, z, what)
    local out = {}
    for _, d in ipairs({ { 0, 0 }, { 2, 0 }, { -2, 0 }, { 0, 2 }, { 0, -2 } }) do
        out[#out + 1] = fmt(placed.ground(x + d[1], z + d[2], y + 60))
    end
    say("%s: tops at (%.2f, %.2f) centre +x -x +z -z: %s", what, x, z, table.concat(out, " "))
end
local began = false
mod.on_state_loaded(function()
    began = true
end)

-- ------------------------------------------------------------------ attack messages and damage letters
local window = nil
local function note(fmt_, ...)
    if window then window[#window + 1] = string.format(fmt_, ...) end
end
local function sheetType(def)
    if not def or def == 0 then return -1 end
    local ok, t = pcall(mem.read_u32, def + 0x10)
    return ok and t or -1
end
hook.observe("SendCharaAttackMsg", function(calls)
    for _, c in ipairs(calls) do
        local okA, attr = pcall(function()
            return string.format("0x%x", game.call.nico_GetGeometryPointerAttr(addr(c.param4)))
        end)
        note("attack: from 0x%08x to 0x%08x mode %s power %s, surface %s", c.attackObj or 0, c.targetObj or 0,
            tostring(c.param5), tostring(c.attackParam), okA and attr or "?")
    end
end)
-- A letter's owner against the explosive arrow's burst, the arrow manager's one LWS (cell arrowExpHitLws): the same
-- object, an LWS of the same animation def (ScriptAnimationClass +0x328), or one of its entries' objects (+0x338).
local function ownerNote(owner)
    if not owner or owner == 0 then return "" end
    local ok, txt = pcall(function()
        local burst = mem.read_u32(mem.cell_info("arrowExpHitLws").address)
        local function defOf(o)
            local c = addr(game.call.GetScriptAnimationClass(o))
            return c ~= 0 and mem.read_u32(c + 0x328) or 0, c
        end
        local bd, bc = defOf(burst)
        local od = (mem.read_u8(owner + 8) == 13) and defOf(owner) or 0
        local child = false
        local ents = bc ~= 0 and mem.read_u32(bc + 0x338) or 0
        for k = 0, 15 do
            if ents ~= 0 and mem.read_u32(ents + k * 8) == owner then child = true end
        end
        return string.format(" [owner type %d; burst 0x%08x def 0x%08x; owner def 0x%08x; an entry of the burst %s]",
            mem.read_u8(owner + 8), burst, bd, od, tostring(child))
    end)
    return ok and txt or " [owner ?]"
end
for _, name in ipairs({ "SendDamageLetter", "SendDamageCylinderLetter", "SendDamageBoxLetter" }) do
    hook.observe(name, function(calls)
        for _, c in ipairs(calls) do
            note("%s: owner 0x%08x group 0x%08x sheet 0x%08x type %d%s", name, c.ownerObj or 0, c.targetObj or 0,
                c.damageDef or 0, sheetType(c.damageDef), name == "SendDamageLetter" and ownerNote(c.ownerObj) or "")
        end
    end)
end
hook.observe("CheckDamageLetter", function(calls)
    for _, c in ipairs(calls) do
        local l = addr(c.letterData)
        -- the letters a breakable (an lws orient object, type 22) takes: a direct one (1) or a volume's (0)
        local ok, kind, sheet, owner, objType = pcall(function()
            return mem.read_u32(l), mem.read_u32(l + 20), mem.read_u32(l + 16), mem.read_u8(c.obj + 8)
        end)
        if ok and (kind == 0 or kind == 1) and objType == 22 then
            note("CheckDamageLetter: obj 0x%08x %s letter, owner 0x%08x sheet 0x%08x type %d", c.obj,
                kind == 1 and "direct" or "volume", owner, sheet, sheetType(sheet))
        end
    end
end)
local function openWindow()
    window = {}
end
local function closeWindow(what)
    local w = window or {}
    window = nil
    local seen, n = {}, 0
    for _, line in ipairs(w) do
        if not seen[line] then
            seen[line] = 0
            n = n + 1
        end
        seen[line] = seen[line] + 1
    end
    say("%s: %d attack message(s) / damage letter(s), %d distinct", what, #w, n)
    local shown = 0
    for _, line in ipairs(w) do
        if seen[line] > 0 and shown < 16 then
            say("%s:   %s (x%d)", what, line, seen[line])
            seen[line] = 0
            shown = shown + 1
        end
    end
end

-- ------------------------------------------------------------------ the sight's own aim
local function playerObj()
    return game.call.SCRGetFirstObj(struct.address(cell.gcGlobalVar, "playerGroup"))
end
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
-- The line the arrow will take: from attentionPos (+0x4A0) to the sight's point weaponMarkerPos (+0x30), as
-- setupArrowLWSWithDirection builds it at the release; nil while the sight is off (the point is the zero point).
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

-- One shot: square held, the sight steered by the left stick until it heads for target() within tol degrees (at
-- least `min` ticks after the press, for the full draw), then released; the arrow followed to where it stops.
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
    say("%s: sight on; the stick right turns it %.2f deg, down %.2f deg", label, dYaw, dPitch)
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
        -- a sense read wrongly (the error growing under the push for 12 ticks) is turned round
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
    local s3 = sight()
    colossus.press("square", 0)
    say("%s: released after %d aim ticks: yaw error %.2f, pitch error %.2f, target %.2f out; the sight's line from (%.2f, %.2f, %.2f) yaw %.1f pitch %.1f",
        label, i, ey, ep, dist, s3 and s3.o.x or 0, s3 and s3.o.y or 0, s3 and s3.o.z or 0, s3 and s3.yaw or 0,
        s3 and s3.pitch or 0)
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
    local start, last = arrow, arrow
    for _ = 1, 300 do
        coroutine.yield()
        local found
        for _, a in ipairs(player.arrows()) do
            if math.abs(a.x - last.x) < 8 and math.abs(a.z - last.z) < 8 and math.abs(a.y - last.y) < 8 and a.kind == start.kind then
                found = a
            end
        end
        if not found then break end
        last = found
        if found.state ~= 0 then break end
    end
    local hs = math.sqrt(start.vx ^ 2 + start.vz ^ 2)
    say("%s: %s from (%.2f, %.2f, %.2f) yaw %.1f pitch %.1f speed %.1f; stopped at (%.2f, %.2f, %.2f) state %d age %.2f",
        label, start.kind, start.x, start.y, start.z, math.deg(math.atan(start.vx, start.vz)),
        math.deg(math.atan(start.vy, hs)), math.sqrt(hs ^ 2 + start.vy ^ 2), last.x, last.y, last.z, last.state,
        last.age)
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
local function nearRow(x, z, id)
    for _, o in ipairs(placed.near(x, z, 30)) do
        if o.id == id then return o end
    end
end
local function addedState(id)
    for _, a in ipairs(placed.added()) do
        if a.id == id then return a end
    end
end

-- ------------------------------------------------------------------ (a) the game's pole and the bow
local function poleShots(pole)
    -- a stand 9 out on a side whose line to the pole meets the pole first
    local stand, face
    for _, s in ipairs({ { 0, -1, 0 }, { -1, 0, 90 }, { 1, 0, 270 }, { 0, 1, 180 } }) do
        local x, z = pole.x + 9 * s[1], pole.z + 9 * s[2]
        local gy = colossus.terrain(0, x, z) or placed.ground(x, z, pole.y + 20) or pole.y
        local hx, hy, hz = placed.ray(x, gy + 1.5, z, pole.x, pole.y + 2.5, pole.z)
        local d = hx and math.sqrt((hx - x) ^ 2 + (hz - z) ^ 2) or -1
        say("pole stand (%.2f, %.2f, %.2f): the line to the pole meets collision %.2f out", x, gy, z, d)
        if d > 7 and d < 9 then
            stand, face = { x = x, y = gy, z = z }, s[3]
            break
        end
    end
    if not stand then
        say("pole: no stand with a clear line: FAIL")
        return
    end
    local aimAt = function() return { x = pole.x, y = pole.y + 2.5, z = pole.z } end
    local function one(label, kinds)
        placed.breaks_by(pole.id, kinds)
        colossus.place_player(stand.x, stand.y + 1.5, stand.z, face)
        wait(90)
        openWindow()
        aimShot(label, aimAt, 1.2, 50)
        wait(60)
        closeWindow(label)
        for i = 1, 300 do
            coroutine.yield()
            if i % 150 == 0 then tops(pole.x, pole.y, pole.z, string.format("%s, %d ticks after", label, i)) end
        end
        local o = nearRow(pole.x, pole.z, pole.id)
        say("%s: %s broken %s", label, pole.id, tostring(o and o.broken))
        return o and o.broken
    end
    tops(pole.x, pole.y, pole.z, "pole whole")
    one("bow at the pole, no breaks_by", nil)
    one("bow at the pole, breaks_by {sword}", { "sword" })
    if one("bow at the pole, breaks_by {arrow}", { "arrow" }) == false then
        wait(300)
        local o = nearRow(pole.x, pole.z, pole.id)
        say("bow at the pole, breaks_by {arrow}: %s broken %s 300 ticks later", pole.id, tostring(o and o.broken))
    end
    for i = 1, 600 do
        coroutine.yield()
        if i % 300 == 0 then tops(pole.x, pole.y, pole.z, string.format("pole %d ticks later", 300 + i)) end
    end
end

-- ------------------------------------------------------------------ (b) the other arrows at an added wall
local P = { x = 1470, z = -1490 }
local function addWall(label)
    local py = colossus.terrain(0, P.x, P.z) or 30
    local cx, cz = P.x, P.z + 5
    local wy = placed.ground(cx, cz, py + 20) or py
    -- RUINS_WALL_C runs about 8 along its +x from its foot: unturned it lies across a shot toward +z.
    local id = placed.add { object = "RUINS_WALL_C", stage = STAGE, x = cx - 4, y = wy, z = cz, rot = { 0, 0, 0 } }
    for _ = 1, 1800 do
        local a = addedState(id)
        if a and a.placed then break end
        coroutine.yield()
    end
    wait(60)
    local hx, _, hz = placed.ray(P.x, py + 1.5, P.z, cx, wy + 2, cz + 4)
    say("%s: wall %s across (%.2f, %.2f, %.2f); the line from the stand meets collision %s out", label, id, cx, wy, cz,
        hx and string.format("%.2f", math.sqrt((hx - P.x) ^ 2 + (hz - P.z) ^ 2)) or "nothing")
    -- its tops are read 0.3 into the wall from where that line meets it
    return id, { x = cx, y = wy, z = cz, tz = (hz or cz) + 0.3 }, py
end
local function wallShot(label, id, w, py, aimAt, kinds)
    placed.breaks_by(id, kinds or { "arrow" })
    colossus.place_player(P.x, py + 1.5, P.z, 0)
    wait(90)
    tops(w.x, w.y, w.tz, label .. ", the wall before")
    openWindow()
    aimShot(label, aimAt, 1.5, 50)
    wait(60)
    closeWindow(label)
    for i = 1, 450 do
        coroutine.yield()
        if i % 150 == 0 then tops(w.x, w.y, w.tz, string.format("%s, %d ticks after", label, i)) end
    end
    local a = addedState(id)
    say("%s: %s broken %s", label, id, tostring(a and a.broken))
    return a and a.broken
end

local KINDS = {
    { item = "harpoon", weapon = 5 },
    { item = "whistling_arrow", weapon = 6 },
    { item = "explosive_arrow", weapon = 7, blast = true },
}

local function main()
    stage("start")
    while not began do coroutine.yield() end
    local steady = 0
    while steady < 300 do
        local ok, p = pcall(me)
        steady = (ok and p.mode == "DEFAULT" and p.hp > 0) and steady + 1 or 0
        coroutine.yield()
    end
    stage("in-play")
    local deathCell = mem.cell_info("playerEnableDeath").address
    local deathOn = mem.read_u32(deathCell)
    mem.write_u32(deathCell, 0)

    local c = { 1515, -1500 }
    local gy
    for i = 1, 1800 do
        colossus.place_player(c[1], 400, c[2], 0)
        coroutine.yield()
        gy = i >= 30 and colossus.terrain(0, c[1], c[2]) or nil
        if gy then
            for _ = 1, 60 do
                colossus.place_player(c[1], 400, c[2], 0)
                coroutine.yield()
            end
            gy = colossus.terrain(0, c[1], c[2]) or gy
            break
        end
    end
    colossus.place_player(c[1], (gy or 30) + 1.5, c[2], 0)
    wait(900)
    say("arena: weapon in hand %d", game.call.getSelectWeapon())

    -- (a)
    local pole
    for _, o in ipairs(placed.near(c[1], c[2], 120)) do
        if o.object == "RUINS_POLE_B1" then pole = o end
    end
    if not selectWeapon(4) then
        say("no bow: FAIL")
    elseif not pole then
        say("no RUINS_POLE_B1 near the arena: FAIL")
    else
        say("pole %s %s [%s] at (%.2f, %.2f, %.2f) breakable %s broken %s", pole.id, pole.object, pole.kind, pole.x,
            pole.y, pole.z, tostring(pole.breakable), tostring(pole.broken))
        poleShots(pole)
    end
    stage("pole")

    -- (b)
    for _, k in ipairs(KINDS) do
        local okG, eG = pcall(player.give, k.item)
        local okE, eE = pcall(player.equip, k.item)
        say("%s: give %s %s, equip %s %s", k.item, tostring(okG), tostring(eG), tostring(okE), tostring(eE))
        colossus.place_player(P.x, (colossus.terrain(0, P.x, P.z) or 30) + 1.5, P.z, 0)
        wait(60)
        if not selectWeapon(k.weapon) then
            say("%s: not in hand: FAIL", k.item)
        else
            local id, w, py = addWall(k.item)
            if k.blast then
                -- the ground about 1.5 before the wall's face: the burst, not the arrow, reaches the wall; first with
                -- breaks_by {"sword"} (the control), then with {"arrow"}. Each on a wall of its own: the burst's
                -- sheets lock a damage class for a while, and a locked one refuses the break's blow.
                local ground = function()
                    return { x = w.x + 1.0, y = (placed.ground(w.x + 1.0, w.z - 2.0, w.y + 10) or w.y), z = w.z - 2.0 }
                end
                wallShot(k.item .. " at the ground before the wall, breaks_by {sword}", id, w, py, ground, { "sword" })
                placed.restore(id)
                wait(60)
                id, w, py = addWall(k.item .. " for the burst")
                wallShot(k.item .. " at the ground before the wall, breaks_by {arrow}", id, w, py, ground)
                placed.restore(id)
                wait(60)
                id, w, py = addWall(k.item .. " again")
            end
            wallShot(k.item .. " at the wall", id, w, py, function() return { x = w.x + 1.0, y = w.y + 2.0, z = w.z } end)
            placed.restore(id)
            wait(60)
        end
        stage(k.item)
    end

    say("restore %d", placed.restore())
    say("player.reset %d", player.reset())
    wait(120)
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
