-- Probe of terrain.place, run headless from a New Game at the shrine.
-- The group `set` is a 200 x 200 stone floor with a 60 x 60 plinth 0.4 high in its middle, about its own origin
-- (tools/make_arena_gltf.py --set 200,200 --plinth 60,0.4 --cell 10; tools/import_gltf.py --arena --name TERRAIN_SET
-- --nico NICO.DAT), built by tools/run_mod_probes.py from probe.json's "build"; git ignores groups/.
-- It is set at (-100, 1, 100) replacing chips 30..31 x 28..29 (X -200..0, Z 0..200, flat ground east of the shrine).
-- The player goes far away and back (the set streams out and in), walks across its chip borders (each tick near a
-- border logs the ground under the player and what it is), goes away again, the set is removed and the player comes
-- back to the game's own chips; last, a set past the 60 x 60 grid. The player's death is off for every teleport (a
-- teleport can land before the far ground's collision streams in) and on for the walks. "STAGE done" ends it.
local tick = 0
local SET = { name = "field", group = "set", object = "TERRAIN_SET", x = -100, y = 1, z = 100, mode = "replace" }
local FAR = { x = 1500, z = -300 }
local PAST = { name = "past", group = "set", object = "TERRAIN_SET", x = -3350, y = 1, z = 150, mode = "add" }

local function say(fmt, ...)
    log.info(string.format("[set-probe] " .. fmt, ...))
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
local function ground(p)
    local y, src = terrain.ground(p.x, p.z, p.y + 3)
    return y, src or "none"
end
local function showPlayer(what)
    local p = player()
    local cx, cz = terrain.chip_at(p.x, p.z)
    local g, src = ground(p)
    say("%s: player (%.2f, %.2f, %.2f) mode %s, chip %d,%d, ground %s from %s", what, p.x, p.y, p.z, p.mode, cx, cz,
        g and string.format("%.2f", g) or "nil", src)
    return p
end
local function showSets(what)
    for _, s in ipairs(terrain.sets()) do
        say("%s: set %s %s, chips %d,%d..%d,%d, standing %s, placements %d, removals %d, loads %d, unloads %d, hidden %d, carved %d, resident cells %d, reach %.0f%s",
            what, s.name, s.state, s.chips[1], s.chips[2], s.chips[3], s.chips[4], tostring(s.standing), s.placements,
            s.removals, s.loads, s.unloads, s.hidden, s.carved, s.resident, s.reach, s.error and (", " .. s.error) or "")
    end
end
local function setNamed(name)
    for _, s in ipairs(terrain.sets()) do
        if s.name == name then
            return s
        end
    end
end

local deathCell, deathOn
local function death(on)
    mem.write_u32(deathCell, on and deathOn or 0)
end
-- Held at a place until `ready` answers: put back every 20 ticks so the player does not fall while the ground there
-- streams in (a fall out of the world ends in the death sequence, which stops the stream).
local function hold(x, y, z, ready, ticks, what)
    death(false)
    for t = 1, ticks do
        if t % 20 == 1 then
            local ok, gy = ready()
            if ok then
                colossus.place_player(x, gy + 2, z)
                break
            end
            colossus.place_player(x, y, z)
        end
        coroutine.yield()
    end
    wait(60)
    showPlayer(what)
    showSets(what)
end
local function far(what)
    hold(FAR.x, 200, FAR.z, function()
        local gy = placed.ground(FAR.x, FAR.z)
        return gy ~= nil, gy
    end, 900, what)
    wait(400)
    showSets(what .. ", later")
end
local function onSet(x, z, name, what)
    hold(x, SET.y + 3, z, function()
        local gy, src = terrain.ground(x, z)
        return gy ~= nil and src == "set " .. name, gy
    end, 900, what)
end

-- Steering by the player's own travel (the stick is in the camera's frame): the stick's angle turned by the error
-- between the heading walked and the target's, after one calibration of the turn's sign. Every tick within 4 of a
-- chip border logs the ground; a change of chip logs the crossing. Returns the walk's figures.
local function heading(a, b)
    return math.atan(b.x - a.x, b.z - a.z)
end
local function wrap(a)
    while a > math.pi do a = a - 2 * math.pi end
    while a < -math.pi do a = a + 2 * math.pi end
    return a
end
local function walk(tag, tx, tz, limit)
    local st = { ticks = 0, onSet = 0, other = 0, crossings = 0, lo = math.huge, hi = -math.huge, gapTicks = 0 }
    local last = player()
    local lcx, lcz = terrain.chip_at(last.x, last.z)
    local function sample(p)
        local cx, cz, sq = terrain.chip_at(p.x, p.z)
        local g, src = ground(p)
        st.ticks = st.ticks + 1
        if src == "set " .. SET.name then st.onSet = st.onSet + 1 else st.other = st.other + 1 end
        if g then
            st.lo = math.min(st.lo, p.y - g)
            st.hi = math.max(st.hi, p.y - g)
        end
        if not g or p.y - g > 1.5 then st.gapTicks = st.gapTicks + 1 end
        local near = math.min(math.abs(p.x - sq[1]), math.abs(p.x - sq[2]), math.abs(p.z - sq[3]), math.abs(p.z - sq[4]))
        if cx ~= lcx or cz ~= lcz then
            st.crossings = st.crossings + 1
            say("%s BORDER tick %d: chip %d,%d -> %d,%d at (%.2f, %.2f, %.2f), ground %s from %s", tag, tick, lcx, lcz,
                cx, cz, p.x, p.y, p.z, g and string.format("%.2f", g) or "nil", src)
            lcx, lcz = cx, cz
        end
        if near < 4 then
            say("%s tick %d: (%.2f, %.2f, %.2f) %s chip %d,%d, ground %s from %s", tag, tick, p.x, p.y, p.z, p.mode, cx,
                cz, g and string.format("%.2f", g) or "nil", src)
        end
    end
    local theta, sign = 0, 1
    local function push(th, n)
        colossus.sticks { lx = math.sin(th), ly = -math.cos(th), ticks = n }
        local a = player()
        for _ = 1, n do
            coroutine.yield()
            sample(player())
        end
        return a, player()
    end
    local a0, a1 = push(0, 20)
    local h0 = heading(a0, a1)
    local b0, b1 = push(0.6, 20)
    sign = wrap(heading(b0, b1) - h0) >= 0 and 1 or -1
    theta = 0.6
    local cur = b1
    for _ = 1, limit, 8 do
        local want = math.atan(tx - cur.x, tz - cur.z)
        if math.sqrt((tx - cur.x) ^ 2 + (tz - cur.z) ^ 2) < 3 then
            break
        end
        local p0, p1 = push(theta, 8)
        cur = p1
        if math.sqrt((p1.x - p0.x) ^ 2 + (p1.z - p0.z) ^ 2) > 0.05 then
            theta = theta + sign * wrap(want - heading(p0, p1)) * 0.7
        end
    end
    local p = showPlayer(tag .. " end")
    say("%s: %d ticks, %d crossings, ground from set %s on %d ticks, from elsewhere %d, player above the ground %.2f..%.2f, %d ticks with no ground within 1.5, ended %.1f from the target",
        tag, st.ticks, st.crossings, SET.name, st.onSet, st.other, st.lo, st.hi, st.gapTicks,
        math.sqrt((tx - p.x) ^ 2 + (tz - p.z) ^ 2))
end

local newGame = false
mod.on_state_loaded(function() newGame = true end)

local function main()
    stage("start")
    while not newGame do
        coroutine.yield()
    end
    local steady = 0
    while steady < 300 do
        local ok, p = pcall(player)
        steady = (ok and p.mode == "DEFAULT" and p.hp > 0) and steady + 1 or 0
        coroutine.yield()
    end
    stage("in-play")
    showPlayer("start")
    deathCell = mem.cell_info("playerEnableDeath").address
    deathOn = mem.read_u32(deathCell)
    say("death cell %d", deathOn)
    local chips, inGrid = terrain.place(SET)
    say("placed %s: chips %d,%d..%d,%d, in the grid %s", SET.name, chips[1], chips[2], chips[3], chips[4],
        tostring(inGrid))
    for _ = 1, 600 do
        local s = setNamed(SET.name)
        if s and s.state ~= "loading" then break end
        coroutine.yield()
    end
    showSets("ready")
    stage("ready")
    far("away 1")
    stage("away1")
    onSet(-130, 150, SET.name, "back 1")
    showPlayer("on the set")
    showSets("on the set")
    stage("back1")
    -- Each walk 60 units across one of the set's inner chip borders, 30 either side (the player covers about 0.06
    -- a tick); C crosses both at the set's middle, on the plinth.
    local walks = {
        { "walk A (x border, row 28)", -130, 150, -70, 150 },
        { "walk B (x border, row 29)", -130, 50, -70, 50 },
        { "walk C (z border, column 30)", -50, 130, -50, 70 },
        { "walk D (z border, column 31)", -150, 130, -150, 70 },
        { "walk E (both, over the plinth)", -122, 122, -78, 78 },
    }
    for _, w in ipairs(walks) do
        onSet(w[2], w[3], SET.name, "start of " .. w[1])
        death(true)
        walk(w[1], w[4], w[5], 1300)
        local pa = player()
        say("after %s: mode %s, hp %s", w[1], pa.mode, tostring(pa.hp))
    end
    showSets("walked")
    stage("walked")
    far("away 2")
    stage("away2")
    local n = terrain.remove(SET.name)
    say("removed %d", n)
    wait(60)
    showSets("removed")
    terrain.watch(true) -- every chip the game loads, by name: the hidden ones come back as the game's
    hold(-150, 6, 150, function()
        local gy, src = terrain.ground(-150, 150)
        return gy ~= nil and src == "game", gy
    end, 900, "back 2, the game's chips")
    -- The collision pieces answer before the chips' models: the stream reaches the set's cells some hundred ticks
    -- after the teleport.
    wait(1200)
    showPlayer("back 2, later")
    for _, pt in ipairs({ { -150, 150 }, { -50, 150 }, { -150, 50 }, { -50, 50 } }) do
        local g, src = terrain.ground(pt[1], pt[2])
        say("after the removal: ground at (%d, %d) %s from %s", pt[1], pt[2], g and string.format("%.2f", g) or "nil",
            src or "none")
    end
    terrain.watch(false)
    stage("restored")
    -- Past the grid: no cell streams it; it stands while the camera is near.
    chips, inGrid = terrain.place(PAST)
    say("placed %s: chips %d,%d..%d,%d, in the grid %s", PAST.name, chips[1], chips[2], chips[3], chips[4],
        tostring(inGrid))
    wait(120)
    showSets("past, from afar")
    onSet(PAST.x, PAST.z, PAST.name, "past the grid")
    wait(200)
    showPlayer("past the grid, later")
    stage("past")
    terrain.remove()
    death(true)
    wait(30)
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
