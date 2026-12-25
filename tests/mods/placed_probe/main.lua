-- Probe of the placed table, run headless from a New Game at the shrine.
-- Watches every placed object from the title on; in play it lists the objects round the player, then takes the
-- nearest statue (a layout object with collision): hides it, restores it, moves it onto the hall's floor, restores it,
-- and adds a copy on the floor. Each step casts a ray across the spots with placed.ray and walks the player at them
-- (death off while teleporting: a test aid). "STAGE done" ends it.
local tick = 0
local plan = json.load("plan.json") or {}

local function say(fmt, ...)
    log.info(string.format("[placed-probe] " .. fmt, ...))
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

local newGame = false
mod.on_state_loaded(function() newGame = true end)

local function main()
    stage("start")
    placed.watch(true)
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
    local p0 = player()
    say("player at (%.2f, %.2f, %.2f)", p0.x, p0.y, p0.z)
    local at = plan.at or { p0.x, p0.z }
    local list, more = placed.near(at[1], at[2], plan.radius or 2000)
    say("near: %d objects%s", #list, more and " (more)" or "")
    local target, best = nil, 1e9
    for _, o in ipairs(list) do
        say("near: %s %s [%s] %s %s at (%.2f, %.2f, %.2f)", o.id, o.object, o.kind, o.def, o.part, o.x, o.y, o.z)
        local d = math.abs(o.x - at[1]) + math.abs(o.z - at[2])
        if o.def:find(plan.match or "_STATUE$") and d < best then
            target, best = o, d
        end
    end
    if not target then
        say("FAILED: no %s object near the player", plan.match or "_STATUE")
        stage("failed")
        return
    end
    local tx, ty, tz = target.x, target.y, target.z
    say("target %s %s %s at (%.2f, %.2f, %.2f)", target.id, target.def, target.part, tx, ty, tz)
    -- The statue's collision is upright walls (a box with no top): it is probed sideways. A ray across its spot at
    -- chest height (from +x to -x), and the player walked at it from 5 to its +x side.
    local fx, fz = tx + (plan.floor and plan.floor[1] or 14), tz + (plan.floor and plan.floor[2] or 0)
    local ax, az = fx + (plan.add and plan.add[1] or 0), fz + (plan.add and plan.add[2] or -6.5)
    local deathCell = mem.cell_info("playerEnableDeath").address
    local deathOn = mem.read_u32(deathCell)
    mem.write_u32(deathCell, 0)
    say("death cell %d; off for the teleports", deathOn)
    -- Sideways rays at chest height across a spot: along x from its +x side and along z from the gap before it (the
    -- statues stand in rows along z, on a ledge that a low ray along x meets first).
    local function across(x, z, what)
        local hx, hy, hz = placed.ray(x + 6, ty + 6, z, x - 6, ty + 6, z)
        local kx, ky, kz = placed.ray(x, ty + 6, z + 3.25, x, ty + 6, z - 3.25)
        say("%s: ray along x at (%.2f, %.2f): %s; along z: %s", what, x, z,
            hx and string.format("hits at (%.2f, %.2f, %.2f)", hx, hy, hz) or "no hit",
            kx and string.format("hits at (%.2f, %.2f, %.2f)", kx, ky, kz) or "no hit")
        return hx, kz
    end
    -- The stick is camera-relative: two pushes in the open give the stick for world -x.
    local sx, sy = 0, -1
    local function push(x, z, lx, ly, n)
        colossus.place_player(x, ty + 0.6, z)
        wait(60)
        local a = player()
        colossus.sticks { lx = lx, ly = ly, ticks = n }
        wait(n + 20)
        local b = player()
        return a, b
    end
    local function calibrate(x, z)
        local a1, b1 = push(x, z, 0, -1, 40)
        local a2, b2 = push(x, z, 1, 0, 40)
        local v1 = { b1.x - a1.x, b1.z - a1.z }
        local v2 = { b2.x - a2.x, b2.z - a2.z }
        -- stick (sx, sy) moves sx * v2 - sy * v1; solve for world (-1, 0)
        local det = v2[1] * (-v1[2]) - (-v1[1]) * v2[2]
        if math.abs(det) > 1e-3 then
            sx = (-1 * (-v1[2]) - 0 * (-v1[1])) / det
            sy = (v2[1] * 0 - v2[2] * -1) / det
            local m = math.max(math.abs(sx), math.abs(sy))
            sx, sy = sx / m, sy / m
        end
        say("stick calibration: ly -1 moves (%.2f, %.2f), lx 1 moves (%.2f, %.2f): world -x is stick (%.2f, %.2f)",
            v1[1], v1[2], v2[1], v2[2], sx, sy)
    end
    -- The player put 5 on the spot's +x side and walked toward -x for 120 ticks: past the spot, or stopped before it.
    local function walk(x, z, what)
        calibrate(x + 6, z) -- the camera turns as the player moves: once per walk
        local a, b = push(x + 5, z, sx, sy, 120)
        say("%s: player walked from (%.2f, %.2f, %.2f) to (%.2f, %.2f, %.2f) mode %s: %s", what, a.x, a.y, a.z, b.x, b.y,
            b.z, b.mode, b.x < x + 2 and "went into the spot" or "stopped at its face")
        return b.x
    end
    local function find(id, x, z)
        for _, o in ipairs(placed.near(x, z, 4)) do
            if o.id == id then
                return o
            end
        end
    end
    local function show(what, o)
        say("%s: near lists it %s", what, o and string.format("at (%.2f, %.2f, %.2f) hidden=%s moved=%s resident=%s",
            o.x, o.y, o.z, tostring(o.hidden), tostring(o.moved), tostring(o.resident)) or "absent")
    end

    calibrate(fx, fz - 3.25)
    across(tx, tz, "before, at the statue")
    across(fx, fz, "before, at the floor spot")
    walk(fx, fz, "before, at the floor spot")
    stage("before")

    placed.hide(target.id)
    wait(30)
    show("hidden", find(target.id, tx, tz))
    across(tx, tz, "hidden, where the statue stood")
    stage("hidden")

    say("restore %d", placed.restore(target.id))
    wait(30)
    show("restored", find(target.id, tx, tz))
    across(tx, tz, "restored, at the statue")
    stage("restored")

    placed.move(target.id, { x = fx, y = ty, z = fz })
    wait(30)
    show("moved", find(target.id, fx, fz))
    across(fx, fz, "moved, at the floor spot")
    across(tx, tz, "moved, at the old spot")
    walk(fx, fz, "moved, at the floor spot")
    stage("moved")
    placed.hide(target.id)
    wait(30)
    across(fx, fz, "moved then hidden, at the floor spot")
    walk(fx, fz, "moved then hidden, at the floor spot")
    stage("moved-hidden")
    say("restore %d", placed.restore(target.id))
    wait(30)
    across(fx, fz, "restored, at the floor spot")
    across(tx, tz, "restored, at the statue")

    across(ax, az, "before the add, at its spot")
    local id = placed.add { object = target.def, part = target.part, x = ax, y = ty, z = az, rot = { 0, -90, 0 } }
    say("added %s at (%.2f, %.2f, %.2f)", id, ax, ty, az)
    for _ = 1, 300 do
        local a = placed.added()[1]
        if a and (a.placed or a.state == "failed") then
            break
        end
        coroutine.yield()
    end
    for _, a in ipairs(placed.added()) do
        say("added: %s area %s placed %s placements %d removals %d state %s %s", a.id, a.area, tostring(a.placed),
            a.placements, a.removals, a.state, a.error)
    end
    wait(10)
    show("added", find(id, ax, az))
    across(ax, az, "added, at its spot")
    walk(ax, az, "added, at its spot")
    stage("added")

    -- Away and back with the target hidden: the area streams out (the added object is taken away, the hidden row goes
    -- with its stage) and in again (the added object placed again, the hidden row kept from being created).
    if plan.away then
        placed.hide(target.id)
        wait(30)
        local wx, wz = plan.away[1], plan.away[2]
        local gy = placed.ground(wx, wz)
        colossus.place_player(wx, (gy or 0) + 2, wz)
        wait(plan.away_ticks or 900)
        local p = player()
        say("away: player at (%.2f, %.2f, %.2f), ground there %s", p.x, p.y, p.z, gy and string.format("%.2f", gy) or "nil")
        for _, a in ipairs(placed.added()) do
            say("away: %s placed %s placements %d removals %d", a.id, tostring(a.placed), a.placements, a.removals)
        end
        stage("away")
        colossus.place_player(tx + 14, ty + 0.6, tz)
        wait(plan.away_ticks or 900)
        for _, a in ipairs(placed.added()) do
            say("back: %s placed %s placements %d removals %d", a.id, tostring(a.placed), a.placements, a.removals)
        end
        show("back, the hidden statue", find(target.id, tx, tz))
        across(tx, tz, "back, where the hidden statue stands")
        across(ax, az, "back, at the added spot")
        stage("back")
    end

    say("restore all %d", placed.restore())
    wait(60)
    across(ax, az, "restored, at the added spot")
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
