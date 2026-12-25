-- Headless test of water, from a New Game. Each stage logs "STAGE <name>".
--   GAME: the player dropped into Pelagia's lake (Poseidon's Lake, G2): the collision slot the water query walks, its
--         objects' water entries, the player's water fields and mode each few ticks, a swim towards the shore.
--   MOD:  (when the water table exists) a mod water body on dry ground east of the shrine: in, float, drift with the
--         current and out over the box's edge; out up a bank where the field's ground rises through the surface;
--         with plan.pit and the terrain_pit sample enabled, a body in its pit, swum against the wall 0.5 above it.
--         data/plan.json: "game": false skips the game's lakes.
local tick = 0
local plan = json.load("plan.json") or {}
local LAKE_X, LAKE_Z = -900, -1500 -- Pelagia's lake: water entries at y 11.08 over LAKE_COL6

local function say(fmt, ...)
    log.info(string.format("[water-probe] " .. fmt, ...))
end
local function stage(name)
    say("STAGE %s tick=%d", name, tick)
end
local function wait(n)
    for _ = 1, n do coroutine.yield() end
end

local cc, playerObj = nil, nil
local function findPlayer()
    local g = cell.gcGlobalVar
    local obj = game.call.SCRGetFirstObj(struct.address(g, "playerGroup"))
    if obj == nil or obj == 0 then return nil end
    playerObj = obj
    cc = struct.ScriptCharObj(obj).scriptCharacter20.character70
    return cc
end

local function player()
    local x, y, z, yaw, hp, grip, mode = colossus.player()
    return { x = x, y = y, z = z, yaw = yaw, mode = mode, hp = hp }
end

local function waterLine(label)
    local p = player()
    local c = cc
    say("%s: pos %.2f,%.2f,%.2f mode %s waterIn %d surfY %.3f depth %.3f intrusion %.3f hitSurf %d vy %.3f", label,
        p.x, p.y, p.z, p.mode, c.waterIn, c.waterSurfaceY, c.waterDepth, c.waterIntrusion, c.hitWaterSurface,
        c.swimWork.verticalVelocity)
    return p
end

-- The calls the game made, per tick: per group key, calls and hits.
local calls = {}
hook.observe("CheckUnderVariableXZSurface", function(cs)
    for i = 1, #cs do
        local c = cs[i]
        local key = c.worldP
        local e = calls[key]
        if not e then
            e = { n = 0, hit = 0 }
            calls[key] = e
        end
        e.n = e.n + 1
        if c.ret ~= nil and c.ret ~= 0 then e.hit = e.hit + 1 end
    end
end, 4096)
local function flushCalls(label)
    for k, e in pairs(calls) do
        say("%s: CheckUnderVariableXZSurface group %08x (group id %08x): %d calls, %d hits", label, k,
            mem.read_u32(k), e.n, e.hit)
    end
    calls = {}
end
local swims, statuses = 0, 0
-- the first swim calls after a drop: the motion playing and its root move (cc.rootDynamicsMove, swim's direction)
local swimWatch = 0
hook.observe("swim", function(cs)
    swims = swims + #cs
    if swimWatch > 0 and cc ~= nil and #cs > 0 then
        swimWatch = swimWatch - 1
        local base = struct.address(cc)
        local m = struct.address(cc, "rootDynamicsMove")
        say("swim call: motion %08x (cc+0x1c0) root move %.3f,%.3f,%.3f waterIn %d", mem.read_u32(base + 0x1c0),
            mem.read_f32(m), mem.read_f32(m + 4), mem.read_f32(m + 8), cc.waterIn)
    end
end)
hook.observe("charrootdyn_getWaterStatus", function(cs) statuses = statuses + #cs end)

-- The water entries of one collision object: 32 bytes each (u16 id0, u16 id1, f32 y, three XZ pairs), object-local.
local function dumpObject(obj)
    local lc = game.call.GetLayoutClass(obj)
    if lc == nil or lc == 0 then return end
    if type(lc) ~= "number" then lc = struct.address(lc) end
    local coll = mem.read_u32(lc + 0x184)
    if coll == 0 then return end
    local hdr = mem.read_u32(coll + 0x20)
    if hdr == 0 then return end
    local ver, n, polys = mem.read_u32(hdr), mem.read_u32(hdr + 0x38), mem.read_u32(hdr + 0x3C)
    local m = mem.read_u32(lc + 0x158)
    local tx, ty, tz = 0, 0, 0
    if m ~= 0 then tx, ty, tz = mem.read_f32(m + 48), mem.read_f32(m + 52), mem.read_f32(m + 56) end
    local ys, minx, maxx, minz, maxz = {}, 1e9, -1e9, 1e9, -1e9
    for i = 0, math.min(n, 4096) - 1 do
        local e = polys + i * 32
        local y = mem.read_f32(e + 4)
        ys[string.format("%.2f", y)] = (ys[string.format("%.2f", y)] or 0) + 1
        for k = 0, 2 do
            local x, z = mem.read_f32(e + 8 + k * 8), mem.read_f32(e + 12 + k * 8)
            minx, maxx, minz, maxz = math.min(minx, x), math.max(maxx, x), math.min(minz, z), math.max(maxz, z)
        end
    end
    local yl = {}
    for y, c in pairs(ys) do yl[#yl + 1] = y .. "x" .. c end
    table.sort(yl)
    say("  obj %08x collEnable %d version %d water entries %d origin %.1f,%.1f,%.1f%s%s", obj,
        mem.read_u8(lc + 0x1B8), ver, n, tx, ty, tz,
        n > 0 and string.format(" world x %.1f..%.1f z %.1f..%.1f", tx + minx, tx + maxx, tz + minz, tz + maxz) or "",
        n > 0 and (" y " .. table.concat(yl, " ")) or "")
end

local function slotKey()
    return cc.characterTypeGroups + cc.characterType * 4
end

local function dumpSlot(label)
    local key = slotKey()
    local objs = objects.group(key)
    say("%s: characterType %d characterTypeGroups %08x slot %08x: %d objects", label, cc.characterType,
        cc.characterTypeGroups, key, #objs)
    for _, o in ipairs(objs) do dumpObject(o) end
    local g = cell.gcGlobalVar
    local wk = struct.address(g, "worldColiGroup")
    say("%s: worldColiGroup %08x: %d objects", label, wk, #objects.group(wk))
end

local function hold(x, y, z, n)
    for _ = 1, n do
        colossus.place_player(x, y, z, 0)
        coroutine.yield()
    end
end

local function trace(label, n, every)
    local last = nil
    for i = 0, n do
        local p = player()
        local key = p.mode .. "/" .. tostring(cc.waterIn)
        if i % every == 0 or key ~= last then waterLine(string.format("%s +%d", label, i)) end
        last = key
        coroutine.yield()
    end
end

local function shrinePool()
    stage("pool")
    -- the two pools before the shrine's steps: water entries at y 9.76 over x -312..-306 / -294..-288, z -270..-262
    hold(-309, 12, -266, 60)
    trace("pool drop", 120, 10)
    flushCalls("pool")
end

local function avionLake()
    stage("avion")
    hold(-1500, 80, -300, 400)
    dumpSlot("avion")
    flushCalls("avion")
end

local function gameLake()
    stage("lake")
    -- a body far off keeps the water query's host hook on, so AOM_DIAG_WATER logs the game's own queries here
    if water ~= nil then water.add("far", { x = 5000, z = 5000, w = 1, d = 1, y = -500 }) end
    hold(LAKE_X, 40, LAKE_Z, 400)
    waterLine("held over the lake")
    dumpSlot("lake")
    flushCalls("held")
    say("swim calls so far %d, getWaterStatus calls %d", swims, statuses)
    swimWatch = 6
    trace("drop", 240, 10)
    flushCalls("drop")
    say("swim calls %d, getWaterStatus calls %d", swims, statuses)
    stage("lake-swim")
    colossus.sticks { ly = -1, ticks = 600 }
    trace("swim north", 600, 20)
    flushCalls("swim")
    colossus.sticks { ly = 1, ticks = 600 }
    trace("swim south", 600, 20)
    say("swim calls %d, getWaterStatus calls %d", swims, statuses)
    -- control: dropped from 6 above the surface the player is still in the ledge jump when he reaches the water
    stage("lake-low-drop")
    hold(LAKE_X, 11.08 + 6, LAKE_Z, 60)
    trace("low drop", 180, 10)
    -- a mod body over the lake's own bed, above the game's water (13 against 11.08): the bed is the lake's
    if water ~= nil then
        stage("lake-mod-over")
        water.add("over", { x = LAKE_X, z = LAKE_Z, w = 60, d = 60, y = 13 })
        hold(LAKE_X, 40, LAKE_Z, 60)
        swimWatch = 6
        trace("mod over the lake bed", 300, 10)
        water.remove("over")
    end
end

-- ------------------------------------------------ MOD: a mod water body on dry ground
local FIELD_X, FIELD_Z = 150, -294 -- open ground east of the shrine (area 44)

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

local function stateLine(label)
    local s = water.state()
    say("%s: pos %.2f,%.2f,%.2f mode %s in_water %s surface %.3f depth %.3f intrusion %.3f body %s hitSurf %d vy %.3f",
        label, s.x, s.y, s.z, s.mode, tostring(s.in_water), s.surface, s.depth, s.intrusion, tostring(s.body),
        cc.hitWaterSurface, cc.swimWork.verticalVelocity)
    return s
end
local function traceState(label, n, every)
    local last = nil
    for i = 0, n do
        local s = water.state()
        local key = s.mode .. "/" .. tostring(s.in_water) .. "/" .. tostring(s.body)
        if i % every == 0 or key ~= last then stateLine(string.format("%s +%d", label, i)) end
        last = key
        coroutine.yield()
    end
end

local function modStage()
    stage("mod")
    local g0 = assert(goTo(FIELD_X, FIELD_Z, 1800), "no ground at the field")
    wait(60)
    for _, d in ipairs({ { 1, 0, "+x" }, { -1, 0, "-x" }, { 0, 1, "+z" }, { 0, -1, "-z" } }) do
        local row = {}
        for t = 0, 40, 10 do
            local g = colossus.terrain(0, FIELD_X + d[1] * t, FIELD_Z + d[2] * t)
            row[#row + 1] = g and string.format("%.2f", g) or "-"
        end
        say("ground %s from the field, every 10: %s", d[3], table.concat(row, " "))
    end
    -- a body far off keeps the swim motions' stage held between the tests
    water.add("keep", { x = 5000, z = 5000, w = 1, d = 1, y = -500 })
    -- the surface 4 above the field: deep enough to swim, a short fall past the box's edge
    local surface = g0 + 4

    -- 1. a still box, 40 x 40, on the field: in, float
    stage("mod-in")
    water.add("pond", { x = FIELD_X, z = FIELD_Z, w = 40, d = 40, y = surface })
    for _, b in ipairs(water.list()) do
        say("list: %s/%s %s y %.3f current %.2f,%.2f", b.mod, b.name, b.kind, b.y, b.current[1], b.current[2])
    end
    local ay, an = water.at(FIELD_X, FIELD_Z)
    say("at the field: %s %s; at +30: %s", tostring(ay), tostring(an), tostring((water.at(FIELD_X + 30, FIELD_Z))))
    -- the first body has the swim motions' stage loaded (a few seconds): drop only once it has
    hold(FIELD_X, surface + 10, FIELD_Z, 300)
    swimWatch = 6
    traceState("pond drop", 240, 20)
    local s = stateLine("pond held still")
    say("float: root %.3f under the surface %.3f (the lake: 0.17..0.24)", s.surface - s.y, s.surface)

    -- 2. a current of 2 units a second along +x, past the old 159.5 stop and over the box's edge at x + 20
    stage("mod-drift")
    water.add("pond", { x = FIELD_X, z = FIELD_Z, w = 40, d = 40, y = surface, current = { 2, 0 } })
    local x0 = water.state().x
    local t0 = tick
    local edgeTick, outTick = nil, nil
    local last = nil
    for i = 0, 900 do
        local st = water.state()
        local key = st.mode .. "/" .. tostring(st.in_water)
        if i % 30 == 0 or key ~= last then stateLine(string.format("drift +%d", i)) end
        last = key
        if not edgeTick and st.x > FIELD_X + 20 then edgeTick = tick end
        if edgeTick and not outTick and not st.in_water and st.mode == "DEFAULT" then outTick = tick end
        if outTick and tick > outTick + 60 then break end
        coroutine.yield()
    end
    local s1 = stateLine("after the edge")
    local gOut = colossus.terrain(0, s1.x, s1.z)
    say("drift: x %.3f -> %.3f (%.3f over %d ticks); past the edge at tick %s, standing outside at tick %s; " ..
        "ground there %s, root %.3f above it", x0, s1.x, s1.x - x0, tick - t0, tostring(edgeTick and edgeTick - t0),
        tostring(outTick and outTick - t0), gOut and string.format("%.3f", gOut) or "-", gOut and s1.y - gOut or 0)
    water.remove("pond")
end

-- ------------------------------------------------ MOD: a bank, the terrain_pit sample's floor (height 0) with its pit
-- (30 across, 6 deep, centred on (-150, 150)); the body's surface is under the floor, so the pit's wall is its bank
local PIT_X, PIT_Z = -150, 150

local function pitBank()
    stage("pit")
    local g = goTo(-115, 185, 1800)
    local bottom = nil
    for _ = 1, 1200 do
        colossus.place_player(-115, (g or 0) + 1.5, 185, 0)
        bottom = colossus.terrain(0, PIT_X, PIT_Z)
        if bottom and bottom < -3 then break end
        coroutine.yield()
    end
    say("pit: floor %s, bottom %s, the wall's top at x -134: %s", tostring(g), tostring(bottom),
        tostring(colossus.terrain(0, -134, PIT_Z)))
    if not bottom or bottom > -3 then
        say("pit: the terrain_pit chip is not streamed in; no bank test")
        return
    end
    local surface = -0.5
    water.add("pit", { x = PIT_X, z = PIT_Z, w = 40, d = 26, y = surface, current = { 2, 0 } })
    hold(PIT_X, surface + 8, PIT_Z, 30)
    traceState("pit drop", 120, 20)
    -- face +x, the stick forward: swim to the wall at x -135, whose top is 0.5 above the surface
    local p = player()
    colossus.place_player(p.x, p.y, p.z, 90)
    coroutine.yield()
    colossus.sticks { ly = -1, ticks = 900 }
    local last, outTick, t0 = nil, nil, tick
    for i = 0, 900 do
        local st = water.state()
        local key = st.mode .. "/" .. tostring(st.in_water)
        if i % 30 == 0 or key ~= last then stateLine(string.format("to the bank +%d", i)) end
        last = key
        if not outTick and not st.in_water and st.x > -135 and st.y > -0.2 then outTick = tick end
        if outTick and tick > outTick + 90 then break end
        coroutine.yield()
    end
    local s = stateLine("after the bank")
    say("bank: out of the water on the floor at tick %s (x %.3f y %.3f, floor %.3f)",
        tostring(outTick and outTick - t0), s.x, s.y, colossus.terrain(0, s.x, s.z) or -99)
    water.remove("pit")
end

-- ------------------------------------------------ MOD: a bank, the field's ground rising along +z through the surface
-- (1.67 at the field, 5.89 at +20, 7.48 at +30): the body reaches past the place where the ground leaves the water
local function slopeBank()
    stage("slope")
    local g0 = assert(goTo(FIELD_X, FIELD_Z, 900), "no ground at the field")
    local surface = g0 + 3.3
    local bankT = nil
    for t = 0, 40 do
        local g = colossus.terrain(0, FIELD_X, FIELD_Z + t)
        if g and g > surface then bankT = t break end
    end
    if not bankT then
        say("slope: the ground does not rise above %.3f within 40 along +z; no bank test", surface)
        return
    end
    local zMin, zMax = FIELD_Z - 10, FIELD_Z + bankT + 8
    say("slope: surface %.3f, the ground leaves it at +%d (z %.1f); the box runs z %.1f..%.1f, ground at its far edge %.3f",
        surface, bankT, FIELD_Z + bankT, zMin, zMax, colossus.terrain(0, FIELD_X, zMax) or -99)
    water.add("slope", { x = FIELD_X, z = (zMin + zMax) / 2, w = 40, d = zMax - zMin, y = surface, current = { 0, 1 } })
    hold(FIELD_X, surface + 8, FIELD_Z, 30)
    traceState("slope drop", 150, 30)
    local p = player()
    colossus.place_player(p.x, p.y, p.z, 0)
    coroutine.yield()
    colossus.sticks { ly = -1, ticks = 900 }
    local last, outTick, t0 = nil, nil, tick
    for i = 0, 900 do
        local st = water.state()
        local key = st.mode .. "/" .. tostring(st.in_water)
        if i % 30 == 0 or key ~= last then stateLine(string.format("up the bank +%d", i)) end
        last = key
        local g = colossus.terrain(0, st.x, st.z)
        if not outTick and not st.in_water and st.z < zMax - 1 and g and g > surface then outTick = tick end
        if outTick and tick > outTick + 60 then break end
        coroutine.yield()
    end
    local st = stateLine("after the bank")
    say("slope: out of the water on the bank at tick %s (z %.3f, %.3f inside the box's edge; ground %.3f, %.3f above " ..
        "the surface)", tostring(outTick and outTick - t0), st.z, zMax - st.z, colossus.terrain(0, st.x, st.z) or -99,
        (colossus.terrain(0, st.x, st.z) or -99) - surface)
    water.remove("slope")
end

local function modTests()
    modStage()
    slopeBank()
    if plan.pit then pitBank() end
    water.remove("keep")
    say("bodies left: %d", #water.list())
    stage("mod-end")
end

local started = false
mod.on_state_loaded(function() started = true end)

local function main()
    stage("start")
    while not started do coroutine.yield() end
    stage("new-game")
    local steady = 0
    while steady < 300 do
        local ok, p = pcall(player)
        steady = (ok and p.mode == "DEFAULT" and p.hp > 0) and steady + 1 or 0
        coroutine.yield()
    end
    stage("in-play")
    assert(findPlayer(), "no player")
    waterLine("shrine")
    dumpSlot("shrine")
    wait(5)
    flushCalls("shrine")
    if water ~= nil then modTests() end
    if plan.game ~= false then
        shrinePool()
        gameLake()
        avionLake()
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
