-- Probe of breakables, headless. Run 1 (a New Game, with a shrine save
-- later in the run): adds Cenobia's RUINS_WALL_C in the shrine hall, probes its collision by rays and by walking the
-- player at it, breaks it with placed.destruct and keeps "broken" in the mod's saved state; after the save it goes to
-- Cenobia's arena and breaks the game's own pole and wall (animated), then a colossus's blows break pole #10. Run 2
-- (the save loaded from the title): adds the wall again from the loaded state, broken, and probes it the same way.
-- "STAGE done" ends each run.
local tick = 0
local plan = json.load("plan.json") or {}
local STAGE = plan.stage or 364 -- C2_SUB_COMMON_LAYOUT (disc group 250): Cenobia's ruins and their damage sheet
local WALL = plan.wall or "RUINS_WALL_C"

local function say(fmt, ...)
    log.info(string.format("[breakables-probe] " .. fmt, ...))
end
local function stage(name)
    say("STAGE %s tick=%d", name, tick)
end
local function wait(n)
    for _ = 1, n do
        coroutine.yield()
    end
end
local function player()
    local x, y, z, yaw, hp, grip, mode = colossus.player()
    return { x = x, y = y, z = z, yaw = yaw, hp = hp, grip = grip, mode = mode }
end

local began, loaded = false, nil
mod.on_state_loaded(function()
    loaded = mod.load_state()
    began = true
    say("on_state_loaded at tick %d: %s", tick, loaded and string.format("wall at (%.2f, %.2f, %.2f) broken=%s",
        loaded.x, loaded.y, loaded.z, tostring(loaded.broken)) or "nil")
end)

-- Rays across a spot at several heights above its foot, along x (from +x) and along z (from +z).
local function rays(x, y, z, what)
    local out = {}
    for _, h in ipairs(plan.heights or { 1, 3, 6, 10, 15 }) do
        local hx = placed.ray(x + 12, y + h, z, x - 12, y + h, z)
        local _, _, kz = placed.ray(x, y + h, z + 12, x, y + h, z - 12)
        out[#out + 1] = string.format("h%g x:%s z:%s", h, hx and string.format("%.2f", hx) or "-",
            kz and string.format("%.2f", kz) or "-")
    end
    say("%s: rays at (%.2f, %.2f, %.2f): %s", what, x, y, z, table.concat(out, "  "))
end

-- The stick is camera-relative: two pushes in the open give the stick for world -x.
local sx, sy = 0, -1
local function push(x, y, z, lx, ly, n)
    colossus.place_player(x, y + 0.6, z)
    wait(60)
    local a = player()
    colossus.sticks { lx = lx, ly = ly, ticks = n }
    wait(n + 20)
    return a, player()
end
local function calibrate(x, y, z)
    local a1, b1 = push(x, y, z, 0, -1, 40)
    local a2, b2 = push(x, y, z, 1, 0, 40)
    local v1 = { b1.x - a1.x, b1.z - a1.z }
    local v2 = { b2.x - a2.x, b2.z - a2.z }
    local det = v2[1] * (-v1[2]) - (-v1[1]) * v2[2]
    if math.abs(det) > 1e-3 then
        sx = (-1 * (-v1[2])) / det
        sy = (-v2[2] * -1) / det
        local m = math.max(math.abs(sx), math.abs(sy))
        sx, sy = sx / m, sy / m
    end
end
-- The player put 6 on the spot's +x side and walked toward -x for 150 ticks (cal: where the stick is calibrated).
local function walk(x, y, z, what, cal, n)
    if cal then
        calibrate(cal[1], cal[2], cal[3])
    else
        calibrate(x + 9, y, z + 14)
    end
    local a, b = push(x + 6, y, z, sx, sy, n or 150)
    say("%s: player walked from (%.2f, %.2f, %.2f) to (%.2f, %.2f, %.2f) mode %s: %s", what, a.x, a.y, a.z, b.x, b.y,
        b.z, b.mode, b.x < x - 1 and "passed the spot" or (b.x < x + 1 and "reached the spot" or "stopped before it"))
end

-- The first collision straight below the spot and 3 to each side, from 40 above its foot: a whole ruin's top, or the
-- rubble and the ground once it is down.
local function tops(x, y, z, what)
    local out = {}
    for _, d in ipairs({ { 0, 0 }, { 3, 0 }, { -3, 0 }, { 0, 3 }, { 0, -3 } }) do
        local g = placed.ground(x + d[1], z + d[2], y + 40)
        out[#out + 1] = g and string.format("%.2f", g) or "-"
    end
    say("%s: tops at (%.2f, %.2f, %.2f) centre +x -x +z -z: %s", what, x, y, z, table.concat(out, " "))
end

-- The arena wall (#24, turned -90) runs from its foot toward +z, 4.8 high; pole #13 stands before it on +x and a
-- taller ruin's collision is above its foot, so its own top is read along +z from the foot (1 to 6) and across it
-- along x at z + 2 and z + 4 (heights 1 and 3).
local function wallSpan(x, y, z, what)
    local out = {}
    for _, d in ipairs(plan.wall_span or { 1, 2, 3, 4, 5, 6 }) do
        local g = placed.ground(x, z + d, y + 12)
        out[#out + 1] = g and string.format("%.2f", g) or "-"
    end
    local across = {}
    for _, dz in ipairs({ 2, 4 }) do
        for _, h in ipairs({ 1, 3 }) do
            local hx = placed.ray(x + 6, y + h, z + dz, x - 6, y + h, z + dz)
            across[#across + 1] = string.format("z+%d h%d:%s", dz, h, hx and string.format("%.2f", hx) or "-")
        end
    end
    say("%s: wall tops along +z at (%.2f, %.2f, %.2f) +1..+6: %s; across %s", what, x, y, z, table.concat(out, " "),
        table.concat(across, " "))
end

local function waitPlaced(id)
    for _ = 1, 1800 do
        for _, a in ipairs(placed.added()) do
            if a.id == id and (a.placed or a.state == "failed") then
                say("added: %s area %s placed %s state %s breakable %s broken %s %s", a.id, a.area, tostring(a.placed),
                    a.state, tostring(a.breakable), tostring(a.broken), a.error)
                return a.placed
            end
        end
        coroutine.yield()
    end
    say("added: %s never placed", id)
    return false
end
local function addedState(id)
    for _, a in ipairs(placed.added()) do
        if a.id == id then
            return a
        end
    end
end

local function main()
    stage("start")
    while not began do
        coroutine.yield()
    end
    local steady = 0
    while steady < 300 do
        local ok, p = pcall(player)
        steady = (ok and p.mode == "DEFAULT" and p.hp > 0) and steady + 1 or 0
        coroutine.yield()
    end
    stage("in-play")
    wait(plan.delay or 0) -- another probe's turn first, in a run that enables both
    local deathCell = mem.cell_info("playerEnableDeath").address
    local deathOn = mem.read_u32(deathCell)
    mem.write_u32(deathCell, 0)
    say("death cell %d; off for the teleports", deathOn)

    if loaded and loaded.broken then
        -- Run 2: the loaded save's state brings the wall back broken.
        local x, y, z = loaded.x, loaded.y, loaded.z
        rays(x, y, z, "loaded, before the add")
        local id = placed.add { object = WALL, stage = STAGE, x = x, y = y, z = z, broken = true }
        waitPlaced(id)
        wait(plan.settle or 120)
        rays(x, y, z, "loaded, added broken")
        walk(x, y, z, "loaded, added broken")
        stage("loaded")
        mem.write_u32(deathCell, deathOn)
        stage("done")
        return
    end

    -- Run 1, in the shrine hall (plan.arena_only: straight to the arena, the mod loading no stage).
    if not plan.arena_only then
        local s = plan.spot or { -300, -306.25 }
        local x, z = s[1], s[2]
        local y = placed.ground(x, z, (plan.top or 30))
        say("spot (%.2f, %.2f): floor %s", x, z, y and string.format("%.2f", y) or "nil")
        y = y or 9.62
        rays(x, y, z, "hall, before the add")
        walk(x, y, z, "hall, before the add")
        local id = placed.add { object = WALL, stage = STAGE, x = x, y = y, z = z }
        say("added %s", id)
        waitPlaced(id)
        wait(30)
        rays(x, y, z, "hall, added whole")
        walk(x, y, z, "hall, added whole")
        stage("whole")
        say("destruct %s: %s", id, tostring(placed.destruct(id)))
        mod.save_state { x = x, y = y, z = z, broken = true }
        for i = 1, plan.break_ticks or 600 do
            if i % 60 == 0 then
                rays(x, y, z, string.format("hall, %d ticks after the destruct", i))
            end
            coroutine.yield()
        end
        local a = addedState(id)
        say("after the destruct: breakable %s broken %s placed %s", tostring(a and a.breakable), tostring(a and a.broken),
            tostring(a and a.placed))
        rays(x, y, z, "hall, broken")
        walk(x, y, z, "hall, broken")
        stage("broken")

        -- The shrine save runs here (the runner's pad script); the player stays put.
        while tick < (plan.after_save or 5600) do
            coroutine.yield()
        end
        stage("after-save")
        rays(x, y, z, "hall, after the save")
        -- What a load does with the saved state: the wall taken away, then added again from mod.load_state(), broken.
        say("restore %s: %d", id, placed.restore(id))
        wait(60)
        rays(x, y, z, "hall, taken away")
        local st = mod.load_state()
        say("state: wall at (%.2f, %.2f, %.2f) broken=%s", st.x, st.y, st.z, tostring(st.broken))
        local id2 = placed.add { object = WALL, stage = STAGE, x = st.x, y = st.y, z = st.z, broken = st.broken }
        waitPlaced(id2)
        wait(plan.settle or 120)
        rays(x, y, z, "hall, added again from the state")
        stage("re-added")
    end

    -- Cenobia's arena: the game's own breakables.
    -- The player is held above the spot until its ground has streamed in, then put on it: a player who falls below
    -- the world leaves the ruins out of reach of the game's character updates (the arena wall then takes no blow).
    local c = plan.arena or { 1515, -1500 }
    local gy
    if plan.fight then
        -- Her own fight (--boss cenobia): the boss jump puts the player in the arena; wait for it and for the wall.
        local steadyFight = 0
        while steadyFight < 300 do
            local ok, p = pcall(player)
            local near = ok and math.abs(p.x - 1515) < 200 and math.abs(p.z + 1500) < 200
            local wallUp = false
            for _, o in ipairs(placed.near(1523.59, -1530.02, 3)) do
                wallUp = wallUp or o.object == "RUINS_WALL_C1"
            end
            steadyFight = (near and wallUp and p.mode == "DEFAULT") and steadyFight + 1 or 0
            coroutine.yield()
        end
        local p = player()
        say("fight: player at (%.2f, %.2f, %.2f) tick %d", p.x, p.y, p.z, tick)
        gy = colossus.terrain(0, c[1], c[2])
    end
    for i = 1, plan.fight and 0 or 1800 do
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
    if not plan.fight then
        colossus.place_player(c[1], (gy or 30) + 1.5, c[2], 0)
        wait(plan.arena_ticks or 900)
    end
    local p = player()
    say("arena: player at (%.2f, %.2f, %.2f), ground %s", p.x, p.y, p.z, gy and string.format("%.2f", gy) or "nil")
    local list = placed.near(1523.59, -1530.02, 3)
    for _, o in ipairs(placed.near(1500, -1477, 3)) do
        list[#list + 1] = o
    end
    local wallId, poleId, wallAt, poleAt
    for _, o in ipairs(list) do
        if o.breakable then
            say("arena: %s %s [%s] %s at (%.2f, %.2f, %.2f)", o.id, o.object, o.kind, o.def, o.x, o.y, o.z)
        end
        if o.object == "RUINS_WALL_C1" then
            wallId, wallAt = o.id, o
        elseif o.object == "RUINS_POLE_B1" then
            poleId, poleAt = o.id, o
        end
    end
    say("arena: %d objects near, wall %s pole %s", #list, tostring(wallId), tostring(poleId))
    -- plan.wall_walk: wall #24 walked at mid-wall (foot + 4 along z) whole, hidden, and after an animated break; the
    -- point straight above it from 60 up (the stage's own wall tops out at 48.24, #24's at 46.87).
    if plan.wall_walk and wallId then
        local x, y, z = wallAt.x, wallAt.y, wallAt.z + 4
        local cal = plan.calibrate or { x + 6, y, z }
        local function look(what)
            wallSpan(wallAt.x, wallAt.y, wallAt.z, what)
            local g = placed.ground(x, z - 1, y + 30)
            say("%s: first collision below (%.2f, %.2f) from %.2f: %s", what, x, z - 1, y + 30,
                g and string.format("%.2f", g) or "-")
            walk(x, y, z, what, cal, plan.walk_ticks or 200)
        end
        look("wall walk, whole")
        placed.hide(wallId)
        wait(120)
        look("wall walk, #24 hidden")
        say("restore %s: %d", wallId, placed.restore(wallId))
        wait(120)
        local ok, note = placed.destruct(wallId)
        say("destruct %s: %s %s", wallId, tostring(ok), tostring(note))
        wait(plan.break_ticks or 600)
        look("wall walk, after the animated break")
        say("restore %d", placed.restore())
        mem.write_u32(deathCell, deathOn)
        stage("done")
        return
    end
    -- Each break animated (the fall), the pole first (plan.wall_first: the wall first): a fault in the fall shows which
    -- ruin made it.
    local function breakPole()
        if not poleId then return end
        rays(poleAt.x, poleAt.y, poleAt.z, "arena pole, whole")
        tops(poleAt.x, poleAt.y, poleAt.z, "arena pole, whole")
        local ok, note = placed.destruct(poleId)
        say("destruct %s: %s %s", poleId, tostring(ok), tostring(note))
        for i = 1, plan.break_ticks or 600 do
            if i % 150 == 0 then
                tops(poleAt.x, poleAt.y, poleAt.z, string.format("arena pole, %d ticks after the destruct", i))
            end
            coroutine.yield()
        end
        rays(poleAt.x, poleAt.y, poleAt.z, "arena pole, broken")
    end
    local function breakWall(id, at, what)
        id, at, what = id or wallId, at or wallAt, what or "arena wall"
        if not id then return end
        rays(at.x, at.y, at.z, what .. ", whole")
        wallSpan(at.x, at.y, at.z, what .. ", whole")
        tops(at.x, at.y, at.z, what .. ", whole")
        -- which objects take a damage letter in the 120 ticks after the blow
        local takers = {}
        local okObs, obs = pcall(hook.observe, "CheckDamageLetter", function(calls)
            for i = 1, #calls do
                takers[#takers + 1] = string.format("0x%08x", calls[i].obj)
            end
        end)
        local ok, note = placed.destruct(id)
        say("destruct %s: %s %s", id, tostring(ok), tostring(note))
        -- plan.trace_ticks: the taker's motion and damage state each tick (every tick for 60, then every 5). Its
        -- CharacterClass is at +0x90 (ScriptCharObj): animation +0x1C0, damage +0x200, latestMotion +0x578,
        -- controlMode +0x750, the script control status words +0x920 / +0x928, the character's own dt +0xCE0; the
        -- motion's event tables (+0x48 / +0x4C) and entry code word (+0x94), the frame table's next events (+0x1F4 / +0x1FC).
        local traced = 0
        for i = 1, plan.trace_ticks or 0 do
            coroutine.yield()
            local o = takers[1] and tonumber(takers[1])
            if o and (i <= 60 or i % 5 == 0) then
                local function u(off) return mem.read_u32(o + off) end
                local function f(off) return mem.read_f32(o + off) end
                local cur = u(0x250)
                local function m(off) return cur ~= 0 and mem.read_u32(cur + off) or 0 end
                say("%s trace %d: obj 0x%08x ctrl %d<-%d anim 0x%08x (motion word 0x%08x ev 0x%08x/0x%08x entry 0x%08x) "
                    .. "last %d frame %.3f past %.3f play %d speed %.3f end %d stopped %d next ev %d/%d latest %d dmg %d "
                    .. "sheet 0x%08x lock %d scr 0x%08x out 0x%08x dt %.5f", what, i, o, u(0x7E0), u(0x7E4), cur, m(0x50),
                    m(0x48), m(0x4C), m(0x94), u(0x254), f(0x258), f(0x25C), u(0x268), f(0x26C), u(0x270), u(0x274),
                    u(0x284), u(0x28C), u(0x608), u(0x290), u(0x2E0), u(0x2E4), u(0x9B0), u(0x9B8), f(0xD70))
                traced = traced + 1
            end
        end
        if (plan.trace_ticks or 0) > 0 then
            say("%s trace: %d samples", what, traced)
        end
        wait(math.max(0, 120 - (plan.trace_ticks or 0)))
        if okObs then hook.remove(obs) end
        say("%s: damage letters taken by %d calls, first %s", what, #takers, tostring(takers[1]))
        for i = 1, plan.break_ticks or 600 do
            if i % 150 == 0 then
                wallSpan(at.x, at.y, at.z, string.format("%s, %d ticks after the destruct", what, i))
                tops(at.x, at.y, at.z, string.format("%s, %d ticks after the destruct", what, i))
            end
            coroutine.yield()
        end
        rays(at.x, at.y, at.z, what .. ", broken")
    end
    -- plan.arena_add: a RUINS_WALL_C added at that spot in the arena and broken first, traced as the game's wall is.
    if plan.arena_add then
        local s = plan.arena_add
        local aid = placed.add { object = WALL, stage = STAGE, x = s[1], y = s[2], z = s[3] }
        if waitPlaced(aid) then
            wait(30)
            breakWall(aid, { x = s[1], y = s[2], z = s[3] }, "added wall")
        end
    end
    -- plan.hide_probe: whose collision the wall's rays read: the wall hidden, then restored, then broken at once.
    if plan.hide_probe and wallId then
        local function look(what)
            wallSpan(wallAt.x, wallAt.y, wallAt.z, what)
            tops(wallAt.x, wallAt.y, wallAt.z, what)
        end
        look("arena wall, before the hide")
        placed.hide(wallId)
        wait(120)
        look("arena wall, hidden")
        say("restore %s: %d", wallId, placed.restore(wallId))
        wait(120)
        look("arena wall, restored")
        local ok, note = placed.destruct(wallId, { instant = true })
        say("destruct %s instant: %s %s", wallId, tostring(ok), tostring(note))
        wait(300)
        look("arena wall, 300 ticks after the instant break")
        say("restore %s: %d", wallId, placed.restore(wallId))
        wait(120)
        look("arena wall, restored again")
    end
    if plan.wall_only then
        breakWall()
    elseif plan.wall_first then
        breakWall()
        breakPole()
    else
        breakPole()
        breakWall()
    end
    -- A colossus's blow: a table brain whose blows have breaks = true, standing beside pole #10 (RUINS_POLE_B3).
    if not plan.wall_only then
        local bp = plan.blow_pole or { 1539.23, 30, -1486.46 }
        local bc = plan.blow_at or { bp[1] + 14, bp[3] }
        rays(bp[1], bp[2], bp[3], "arena pole #10, before the colossus")
        tops(bp[1], bp[2], bp[3], "arena pole #10, before the colossus")
        local okSpawn, h = pcall(colossus.spawn, { stage = 221, object = "DORMIN_P", x = bc[1], z = bc[2], scale = 3,
            feet = { 2, 4, 6, 8 } })
        if okSpawn and h then
            local st, why
            for _ = 1, 1800 do
                coroutine.yield()
                st, why = colossus.state(h)
                if st == "ready" or st == "failed" then
                    break
                end
            end
            say("colossus %s: %s %s", tostring(h), tostring(st), tostring(why))
            if st == "ready" then
                colossus.place_player(bp[1] - 6, bp[2] + 2, bp[3])
                local okBrain, err = pcall(colossus.brain, h, {
                    start = "stand",
                    motions = { swing = { anim = "walk", rate = 0.3, speed = 0, blows = { at = { 0.25, 0.75 },
                        nodes = plan.blow_nodes or { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12 }, damage = 0, radius = 8,
                        breaks = true } } },
                    modes = { stand = { motion = "swing", look = false } },
                })
                say("brain set: %s %s", tostring(okBrain), tostring(err))
                wait(plan.blow_ticks or 600)
                local cx, cy, cz = colossus.position(h)
                say("colossus at (%.2f, %.2f, %.2f)", cx or 0, cy or 0, cz or 0)
                rays(bp[1], bp[2], bp[3], "arena pole #10, after the colossus's blows")
                tops(bp[1], bp[2], bp[3], "arena pole #10, after the colossus's blows")
                pcall(colossus.brain, h, nil)
                colossus.despawn(h)
            end
        else
            say("colossus spawn refused: %s", tostring(h))
        end
    end
    for _, o in ipairs(placed.near(c[1], c[2], 80)) do
        if o.broken then
            say("arena: near lists %s broken", o.id)
        end
    end
    say("restore %d", placed.restore())
    wait(120)
    if wallId then
        rays(wallAt.x, wallAt.y, wallAt.z, "arena wall, restored")
        wallSpan(wallAt.x, wallAt.y, wallAt.z, "arena wall, restored")
    end
    if poleId then
        rays(poleAt.x, poleAt.y, poleAt.z, "arena pole, restored")
    end
    stage("arena")
    mem.write_u32(deathCell, deathOn)
    stage("done")
end

local co = coroutine.create(main)
mod.on_tick(function()
    tick = tick + 1
    if coroutine.status(co) ~= "suspended" then
        return
    end
    local ok, err = coroutine.resume(co)
    if not ok then
        say("FAILED: %s", tostring(err))
        stage("failed")
    end
end)
