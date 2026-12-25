-- Headless test of the game's lake material on a mod water body,
-- from a New Game. Run with AOM_DIAG_SURFLOOK=1: every drawn surface's record, layers, textures and their
-- animation. Each stage logs "STAGE <name>".
--   PELAGIA:  the player held over Pelagia's lake: the lake's own chips' surfaces, for the comparison.
--   Then at each spot of CANDIDATES (far from both lakes), on the three flattest squares near it:
--   CONTROL: groups/lakepond's LAKE_POND (the lake material, its textures imported by name) on a body without
--            `lake`: nothing of the body holds the stage exporting the textures.
--   FAR:     three bodies, `lake = true` alone (the game's own lake surface), LAKE_POND with `lake = true`, and
--            groups/ripplepond's RIPPLE_POND (its own two-texture ripple, reflecting, scrolling), seen from a cutscene
--            camera above each; then every body removed (the holds let go).
-- groups/lakepond and groups/ripplepond are built locally (tools/make_arena_gltf.py --water square --grid 4 --style
-- lake | ripple, then tools/import_gltf.py --arena on LAKESIDE_WATER_SURF) and never committed.
local tick = 0
local LAKE = { x = -860, z = -1500, y = 11.08 } -- over Pelagia's lake's water entries
local AVION = { x = -1500, z = -300 }
local SIZE = 30
-- Spots far from both lakes: the field east of the shrine (where the shrine pool's own water keeps the lake textures
-- loaded), then two far from the shrine too.
local CANDIDATES = { { "field", 180, -294 }, { "east", 1500, -900 }, { "north", 600, 1500 } }
-- data/plan.json: {"spots": ["north"]} runs only those spots, {"pelagia": false} skips the lake
local plan = json.load("plan.json") or {}

local function say(fmt, ...)
    log.info(string.format("[water-lake] " .. fmt, ...))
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
-- The ground over a square SIZE across, every 5 units: lowest and highest.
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
local function playerAt(label)
    local ok, x, y, z = pcall(colossus.player)
    if ok and x then
        say("%s: player at %.1f,%.1f,%.1f; %.0f from Pelagia's lake, %.0f from Avion's", label, x, y, z,
            math.sqrt((x - LAKE.x) ^ 2 + (z - LAKE.z) ^ 2), math.sqrt((x - AVION.x) ^ 2 + (z - AVION.z) ^ 2))
    end
end
-- One cutscene, a camera 45 above and 55 behind each point in turn, `each` ticks each.
local function views(points, each)
    local steps = { name = "water-lake", letterbox = false, end_blend = 0 }
    for _, p in ipairs(points) do
        steps[#steps + 1] = { camera = { at = { p[1], p[2] + 45, p[3] - 55 }, look = p }, time = each / 30 }
    end
    cutscene.play(steps)
    wait(each * #points + 60)
end

local function pelagia()
    stage("pelagia")
    hold(LAKE.x, LAKE.y + 30, LAKE.z, 400)
    views({ { LAKE.x, LAKE.y, LAKE.z } }, 200)
    playerAt("pelagia")
end

local function spot(label, x, z)
    stage("spot-" .. label)
    if not goTo(x, z, 1800) then
        say("%s: no ground at %d,%d", label, x, z)
        return
    end
    local sq = flatSquares(x, z, 3)
    if #sq < 3 then
        say("%s: fewer than three squares with ground", label)
        return
    end
    for i, q in ipairs(sq) do
        say("%s: square %d at %d,%d, ground %.2f..%.2f (spread %.2f)", label, i, q.x, q.z, q.lo, q.hi, q.hi - q.lo)
    end
    hold(x, sq[1].hi + 40, z, 120)
    playerAt(label)
    local function body(q, surface)
        return { x = q.x, z = q.z, w = SIZE, d = SIZE, y = q.hi + 1, underwater = false, surface = surface }
    end
    stage("control-" .. label)
    water.add("control", body(sq[2], { object = "LAKE_POND", group = "lakepond" }))
    views({ { sq[2].x, sq[2].hi + 1, sq[2].z } }, 150)
    say("%s: control removed %s", label, tostring(water.remove("control")))
    wait(60)
    stage("far-" .. label)
    water.add("lake_object", body(sq[1], { lake = true }))
    water.add("lake_pond", body(sq[2], { object = "LAKE_POND", group = "lakepond", lake = true }))
    water.add("ripple_pond", body(sq[3], { object = "RIPPLE_POND", group = "ripplepond" }))
    wait(240)
    listBodies(label)
    local pts = {}
    for i = 1, 3 do pts[i] = { sq[i].x, sq[i].hi + 1, sq[i].z } end
    views(pts, 120)
    playerAt(label)
    stage("remove-" .. label)
    say("%s: removed %d bodies", label, water.clear())
    wait(240)
    say("%s: after remove, %d bodies", label, #water.list())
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
    playerAt("start")
    if plan.pelagia ~= false then pelagia() end
    for _, c in ipairs(CANDIDATES) do
        local want = not plan.spots
        for _, n in ipairs(plan.spots or {}) do want = want or n == c[1] end
        if want then spot(c[1], c[2], c[3]) end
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
