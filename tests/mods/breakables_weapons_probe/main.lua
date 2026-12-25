-- Probe of placed.breaks_by with the player's weapons, headless, from a New
-- Game straight to Cenobia's arena outside her fight:
--   (a) the game's own pole C2_SUB_COMMON_LAYOUT#8 swung at by the sword from its four sides, first without
--       breaks_by (the control), then with {"sword"};
--   (b) an added RUINS_WALL_C in the line of the bow's aim, shot with the bow: first with breaks_by {"sword"} (the
--       control: the arrow meets it, the opt-in lacks the arrow), then with {"arrow"}.
-- Test aids: the player is teleported (colossus.place_player) and cannot die (cell playerEnableDeath 0, as the
-- breakables probes before it: a falling ruin knocks the player down). The pad presses are the player's own buttons.
-- "STAGE done" ends the run.
local tick = 0
local STAGE = 364 -- C2_SUB_COMMON_LAYOUT: Cenobia's ruins

local function say(fmt, ...)
    log.info(string.format("[breakables-weapons] " .. fmt, ...))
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

local attacks = {}
local function watchAttacks()
    local ok, h = pcall(hook.observe, "SendCharaAttackMsg", function(calls)
        for i = 1, #calls do
            local c = calls[i]
            attacks[#attacks + 1] = string.format("from 0x%08x to 0x%08x kind %s", c.attackObj or 0,
                c.targetObj or 0, tostring(c.param5))
        end
    end)
    return ok and h or nil
end
local function endWatch(h, what)
    if h then hook.remove(h) end
    say("%s: %d attack letter(s) sent", what, #attacks)
    for i = 1, math.min(#attacks, 8) do
        say("%s: attack %s", what, attacks[i])
    end
    attacks = {}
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

local function selectWeapon(w)
    for _ = 1, 8 do
        if game.call.getSelectWeapon() == w then break end
        colossus.press("right", 2)
        wait(60)
    end
    say("weapon in hand %d", game.call.getSelectWeapon())
end

-- (a) The sword at the pole, from its four sides at 2.2 and 3 away (yaw 0 faces +z, 90 faces +x).
local function swingAt(pole, what, stopWhenBroken)
    local h = watchAttacks()
    local sides = {}
    for _, d in ipairs({ 2.2, 3 }) do
        for _, s in ipairs({ { 0, -1, 0 }, { -1, 0, 90 }, { 0, 1, 180 }, { 1, 0, 270 } }) do
            sides[#sides + 1] = { s[1] * d, s[2] * d, s[3] }
        end
    end
    for _, s in ipairs(sides) do
        colossus.place_player(pole.x + s[1], pole.y + 1, pole.z + s[2], s[3])
        wait(40)
        colossus.press("square", 6) -- draws the sword
        wait(60)
        for _ = 1, 3 do
            colossus.press("square", 6)
            wait(70)
        end
        local o = nearRow(pole.x, pole.z, pole.id)
        local q = me()
        say("%s, yaw %d: player at (%.2f, %.2f, %.2f) mode %s; %s broken %s", what, s[3], q.x, q.y, q.z, q.mode,
            pole.id, tostring(o and o.broken))
        if stopWhenBroken and o and o.broken then break end
    end
    endWatch(h, what)
end

-- (b) One shot of the bow, followed to where it stops.
local function shoot(label)
    wait(30)
    local before = {}
    for _, a in ipairs(player.arrows()) do before[#before + 1] = a end
    colossus.press("square", 60)
    local arrow
    for _ = 1, 120 do
        coroutine.yield()
        for _, a in ipairs(player.arrows()) do
            if a.state == 0 and a.age < 0.5 then arrow = a end
        end
        if arrow then break end
    end
    if not arrow then
        say("%s: no arrow (weapon %d)", label, game.call.getSelectWeapon())
        return nil
    end
    local start, last = arrow, arrow
    for _ = 1, 300 do
        coroutine.yield()
        local found
        for _, a in ipairs(player.arrows()) do
            if math.abs(a.x - last.x) < 8 and math.abs(a.z - last.z) < 8 and math.abs(a.y - last.y) < 8 then found = a end
        end
        if not found then break end
        last = found
        if found.state ~= 0 then break end
    end
    local hs = math.sqrt(start.vx ^ 2 + start.vz ^ 2)
    local yaw = math.deg(math.atan(start.vx, start.vz))
    local pitch = math.deg(math.atan(start.vy, hs))
    say("%s: %s from (%.2f, %.2f, %.2f) yaw %.1f pitch %.1f speed %.1f; stopped at (%.2f, %.2f, %.2f) state %d age %.2f",
        label, start.kind, start.x, start.y, start.z, yaw, pitch, math.sqrt(hs ^ 2 + start.vy ^ 2), last.x, last.y,
        last.z, last.state, last.age)
    wait(60)
    return { x = start.x, y = start.y, z = start.z, yaw = yaw, pitch = pitch, last = last }
end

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
    local sword = game.call.getSelectWeapon()
    say("arena: weapon in hand %d", sword)

    -- (a) The game's own pole and the sword.
    local pole
    for _, o in ipairs(placed.near(c[1], c[2], 120)) do
        if o.object == "RUINS_POLE_B1" then pole = o end
    end
    if not pole then
        say("no RUINS_POLE_B1 near the arena: FAIL")
    else
        say("pole %s %s [%s] at (%.2f, %.2f, %.2f) breakable %s broken %s", pole.id, pole.object, pole.kind, pole.x,
            pole.y, pole.z, tostring(pole.breakable), tostring(pole.broken))
        tops(pole.x, pole.y, pole.z, "pole whole")
        swingAt(pole, "sword control (no breaks_by)", false)
        tops(pole.x, pole.y, pole.z, "pole after the control swings")
        placed.breaks_by(pole.id, { "sword" })
        swingAt(pole, "sword with breaks_by {sword}", true)
        for i = 1, 600 do
            coroutine.yield()
            if i % 150 == 0 then tops(pole.x, pole.y, pole.z, string.format("pole %d ticks after the swings", i)) end
        end
        local o = nearRow(pole.x, pole.z, pole.id)
        say("sword: %s broken %s", pole.id, tostring(o and o.broken))
    end

    -- (b) The bow: an aiming shot on open ground, then a wall added across that line.
    local P = { 1470, -1490 }
    local py = colossus.terrain(0, P[1], P[2]) or 30
    colossus.place_player(P[1], py + 1.5, P[2], 0)
    wait(120)
    selectWeapon(4)
    wait(60)
    local aim = shoot("aiming shot (no wall)")
    if not aim then
        say("no aiming shot: FAIL")
    else
        local D = 4
        local r = math.rad(aim.yaw)
        local dx, dz = math.sin(r), math.cos(r)
        local cx, cz = aim.x + D * dx, aim.z + D * dz
        local wy = placed.ground(cx, cz, py + 20) or py
        -- RUINS_WALL_C runs about 8 along its +x from its foot; turned by the shot's yaw it lies across the shot.
        local fx, fz = cx - 4 * math.cos(r), cz + 4 * math.sin(r)
        -- The turn's sign is checked by a ray along the shot's line; the other sign is tried when it meets nothing.
        local id
        local mx, mz = cx, cz -- where the tops are read: half a unit into the wall where the shot's line meets it
        for _, turn in ipairs({ aim.yaw, -aim.yaw }) do
            id = placed.add { object = "RUINS_WALL_C", stage = STAGE, x = fx, y = wy, z = fz, rot = { 0, turn, 0 } }
            for _ = 1, 1800 do
                local a = addedState(id)
                if a and a.placed then break end
                coroutine.yield()
            end
            wait(60)
            local hx, hy, hz = placed.ray(aim.x, aim.y, aim.z, aim.x + 2 * D * dx, aim.y, aim.z + 2 * D * dz)
            say("wall %s foot (%.2f, %.2f, %.2f) turned %.1f; the shot's line meets collision at %s", id, fx, wy, fz,
                turn, hx and string.format("(%.2f, %.2f, %.2f), %.2f out", hx, hy, hz,
                    math.sqrt((hx - aim.x) ^ 2 + (hz - aim.z) ^ 2)) or "nothing")
            if hx then
                mx, mz = hx + 0.5 * dx, hz + 0.5 * dz
                break
            end
            placed.restore(id)
            wait(30)
        end
        tops(mx, wy, mz, "added wall whole")

        placed.breaks_by(id, { "sword" })
        local h = watchAttacks()
        shoot("arrow control (breaks_by {sword})")
        endWatch(h, "arrow control")
        wait(300)
        say("arrow control: %s broken %s", id, tostring(addedState(id) and addedState(id).broken))
        tops(mx, wy, mz, "added wall after the control shot")

        placed.breaks_by(id, { "arrow" })
        h = watchAttacks()
        shoot("arrow with breaks_by {arrow}")
        endWatch(h, "arrow with breaks_by")
        for i = 1, 600 do
            coroutine.yield()
            if i % 150 == 0 then tops(mx, wy, mz, string.format("added wall %d ticks after the shot", i)) end
        end
        say("arrow: %s broken %s", id, tostring(addedState(id) and addedState(id).broken))
    end

    say("restore %d", placed.restore())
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
