-- Headless test of a mod water body's reflection, Pelagia's and Avion's lake layers by name and a mod ripple's palette
-- cycle, from a New Game. Run with AOM_DIAG_SURFLOOK=1: every
-- drawn surface's record ([surflook]), the reflection layer's draw records every 120 frames ([water-refl]) and each
-- rotating water texture's palette index every 60 frames ([surfanim]). Each stage logs "STAGE <name>".
--   pelagia:      the player held over Pelagia's lake: its records and the game's own reflection models (layer 12/13).
--   near-pelagia: LAKE_PELAGIA (lake = "pelagia") over that lake, where its area's textures are loaded.
--   avion:       the player held over Avion's lake: its records.
--   far-<spot>:  far from both lakes, on the flattest squares near the spot: lake = true alone (reflecting),
--                LAKE_AVION (lake = "avion"), LAKE_PELAGIA (lake = "pelagia") and RIPPLE_CYCLE (its own ripple, its
--                palette cycling), each seen from a cutscene camera; then every body removed.
--   multi-<spot> (plan.multi, no local groups needed): two reflecting bodies seen together, then one whose plane
--                lies inside its ground's spread (the ground crosses it), seen at its edge.
-- groups/lakepelagia, groups/lakeavion and groups/ripplecycle are built locally (tools/make_arena_gltf.py --water
-- square --style pelagia | avion | cycle, then tools/import_gltf.py --arena on LAKESIDE_WATER_SURF) and never committed.
local tick = 0
local LAKE = { x = -860, z = -1500, y = 11.08 } -- over Pelagia's lake's water entries
local AVION = { x = -1500, z = -300, y = 5.0 } -- over Avion's lake's water entries
local SIZE = 30
local CANDIDATES = { { "north", 600, 1500 }, { "east", 1500, -900 } }
-- data/plan.json: {"spots": ["north"]} runs only those spots, {"pelagia": false} / {"avion": false} skips that lake
local plan = json.load("plan.json") or {}

local function say(fmt, ...)
    log.info(string.format("[water-reflect] " .. fmt, ...))
end
local function stage(name)
    say("STAGE %s tick=%d", name, tick)
end
local function wait(n)
    for _ = 1, n do coroutine.yield() end
end
local function hold(x, y, z, n)
    for _ = 1, n do
        colossus.place_player(x, y, z, 0)
        coroutine.yield()
    end
end
local function goTo(x, z, maxTicks)
    for i = 1, maxTicks or 900 do
        colossus.place_player(x, 400, z, 0)
        coroutine.yield()
        if i >= 30 and colossus.terrain(0, x, z) then
            for _ = 1, 60 do
                colossus.place_player(x, 400, z, 0)
                coroutine.yield()
            end
            return colossus.terrain(0, x, z)
        end
    end
    return nil
end
local function groundSpread(cx, cz)
    local lo, hi = 1e9, -1e9
    for dx = -SIZE / 2, SIZE / 2, 5 do
        for dz = -SIZE / 2, SIZE / 2, 5 do
            local g = colossus.terrain(0, cx + dx, cz + dz)
            if not g then return 1e9, -1e9 end
            lo, hi = math.min(lo, g), math.max(hi, g)
        end
    end
    return lo, hi
end
-- The flattest squares near (x, z), every 35 units over 210 x 210, at most n and none overlapping.
local function flatSquares(x, z, n)
    local cands = {}
    for dx = -105, 105, 35 do
        for dz = -105, 105, 35 do
            local lo, hi = groundSpread(x + dx, z + dz)
            if lo < 1e8 then cands[#cands + 1] = { x = x + dx, z = z + dz, lo = lo, hi = hi } end
        end
    end
    table.sort(cands, function(a, b) return a.hi - a.lo < b.hi - b.lo end)
    local out = {}
    for _, c in ipairs(cands) do
        local free = true
        for _, o in ipairs(out) do
            if math.abs(o.x - c.x) < SIZE + 5 and math.abs(o.z - c.z) < SIZE + 5 then free = false end
        end
        if free then out[#out + 1] = c end
        if #out == n then break end
    end
    return out
end
local function listBodies(label)
    for _, b in ipairs(water.list()) do
        say("%s: list %s/%s %s y %.3f surface %s", label, b.mod, b.name, b.kind, b.y, tostring(b.surface))
    end
end
-- One cutscene, a camera 45 above and 55 behind each point in turn, `each` ticks each.
local function views(points, each)
    local steps = { name = "water-reflect", letterbox = false, end_blend = 0 }
    for _, p in ipairs(points) do
        steps[#steps + 1] = { camera = { at = { p[1], p[2] + 45, p[3] - 55 }, look = p }, time = each / 30 }
    end
    cutscene.play(steps)
    wait(each * #points + 60)
end
local function add(name, body)
    local ok, err = pcall(water.add, name, body)
    say("add %s: %s", name, ok and "ok" or tostring(err))
end

local function pelagia()
    stage("pelagia")
    hold(LAKE.x, LAKE.y + 30, LAKE.z, 400)
    views({ { LAKE.x, LAKE.y, LAKE.z } }, 200)
    stage("near-pelagia")
    add("pelagia_set", { x = LAKE.x, z = LAKE.z, w = SIZE, d = SIZE, y = LAKE.y + 1, underwater = false,
        surface = { object = "LAKE_PELAGIA", group = "lakepelagia", lake = "pelagia" } })
    wait(240)
    listBodies("near-pelagia")
    views({ { LAKE.x, LAKE.y + 1, LAKE.z } }, 200)
    say("near-pelagia: removed %d bodies", water.clear())
    wait(120)
end

local function avion()
    stage("avion")
    if not goTo(AVION.x, AVION.z, 1800) then say("avion: no ground") end
    hold(AVION.x, AVION.y + 30, AVION.z, 300)
    views({ { AVION.x, AVION.y, AVION.z } }, 200)
end

local function spot(label, x, z)
    stage("spot-" .. label)
    if not goTo(x, z, 1800) then
        say("%s: no ground at %d,%d", label, x, z)
        return
    end
    local sq = flatSquares(x, z, 4)
    if #sq < 4 then
        say("%s: fewer than four squares with ground", label)
        return
    end
    for i, q in ipairs(sq) do
        say("%s: square %d at %d,%d, ground %.2f..%.2f (spread %.2f)", label, i, q.x, q.z, q.lo, q.hi, q.hi - q.lo)
    end
    hold(x, sq[1].hi + 40, z, 120)
    stage("before-" .. label)
    views({ { sq[1].x, sq[1].hi + 1, sq[1].z } }, 150)
    stage("far-" .. label)
    local function body(q, surface)
        return { x = q.x, z = q.z, w = SIZE, d = SIZE, y = q.hi + 1, underwater = false, surface = surface }
    end
    add("lake_object", body(sq[1], { lake = true }))
    add("lake_avion", body(sq[2], { object = "LAKE_AVION", group = "lakeavion", lake = "avion" }))
    add("lake_pelagia", body(sq[3], { object = "LAKE_PELAGIA", group = "lakepelagia", lake = "pelagia" }))
    add("ripple_cycle", body(sq[4], { object = "RIPPLE_CYCLE", group = "ripplecycle" }))
    wait(300)
    listBodies(label)
    local pts = {}
    for i = 1, 4 do pts[i] = { sq[i].x, sq[i].hi + 1, sq[i].z } end
    views(pts, 150)
    stage("remove-" .. label)
    say("%s: removed %d bodies", label, water.clear())
    wait(240)
    say("%s: after remove, %d bodies", label, #water.list())
end

-- plan.multi: two reflecting bodies (lake = true) on two flat squares, seen together from one camera, then one
-- body whose plane is set between its ground's lowest and highest points (the ground crosses it), seen at its edge.
local function multi(label, x, z)
    stage("multi-" .. label)
    if not goTo(x, z, 1800) then
        say("%s: no ground at %d,%d", label, x, z)
        return
    end
    local sq = flatSquares(x, z, 2)
    if #sq < 2 then
        say("%s: fewer than two squares with ground", label)
        return
    end
    for i, q in ipairs(sq) do
        say("%s: square %d at %d,%d, ground %.2f..%.2f (spread %.2f)", label, i, q.x, q.z, q.lo, q.hi, q.hi - q.lo)
    end
    hold(x, sq[1].hi + 40, z, 120)
    -- each camera is in place before its bodies are added, so AOM_WATER_REFL_SHOT's before/after pair (from the
    -- add) sees one view
    local mx, mz = (sq[1].x + sq[2].x) / 2, (sq[1].z + sq[2].z) / 2
    local my = math.max(sq[1].hi, sq[2].hi) + 1
    local span = math.sqrt((sq[1].x - sq[2].x) ^ 2 + (sq[1].z - sq[2].z) ^ 2)
    stage("pair-view")
    cutscene.play({ name = "water-reflect-pair", letterbox = false, end_blend = 0,
        { camera = { at = { mx, my + 30 + span * 0.6, mz - 40 - span }, look = { mx, my, mz } }, time = 660 / 30 } })
    wait(60)
    add("pair_a", { x = sq[1].x, z = sq[1].z, w = SIZE, d = SIZE, y = sq[1].hi + 1, underwater = false,
        surface = { lake = true } })
    add("pair_b", { x = sq[2].x, z = sq[2].z, w = SIZE, d = SIZE, y = sq[2].hi + 1, underwater = false,
        surface = { lake = true } })
    wait(540)
    listBodies("pair")
    say("pair: removed %d bodies", water.clear())
    wait(120)
    local q = sq[1]
    local mid = (q.lo + q.hi) / 2
    stage("edge-view")
    if cutscene.active() then cutscene.skip() end
    wait(30)
    cutscene.play({ name = "water-reflect-edge", letterbox = false, end_blend = 0,
        { camera = { at = { q.x + SIZE * 0.5, mid + 25, q.z - SIZE * 1.6 }, look = { q.x + SIZE * 0.5, mid, q.z } },
          time = 660 / 30 } })
    wait(60)
    add("edge", { x = q.x, z = q.z, w = SIZE, d = SIZE, y = mid, underwater = false, surface = { lake = true } })
    wait(540)
    listBodies("edge")
    say("edge: removed %d bodies", water.clear())
    wait(120)
end

local started = false
mod.on_state_loaded(function() started = true end)

local function main()
    stage("start")
    while not started do coroutine.yield() end
    stage("new-game")
    local steady = 0
    while steady < 300 do
        local ok, x, y, z, yaw, hp, grip, mode = pcall(colossus.player)
        steady = (ok and mode == "DEFAULT" and hp and hp > 0) and steady + 1 or 0
        coroutine.yield()
    end
    stage("in-play")
    if plan.pelagia ~= false then pelagia() end
    if plan.avion ~= false then avion() end
    for _, c in ipairs(CANDIDATES) do
        local want = not plan.spots
        for _, n in ipairs(plan.spots or {}) do want = want or n == c[1] end
        if want then
            if plan.multi then multi(c[1], c[2], c[3]) else spot(c[1], c[2], c[3]) end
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
