-- Probe of the world and map tables, run headless from a New Game at the
-- shrine. Every stage reached logs "STAGE <name>"; the last is "STAGE done", then the map is opened with Start.
local tick = 0

local function say(fmt, ...)
    log.info(string.format("[world-probe] " .. fmt, ...))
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
-- The sight's aim point, which the light's beam heads for (sprWeaponGetMarkerPos).
local function markerPos()
    local a = mem.cell_info("weaponMarkerPos").address
    return { mem.read_f32(a), mem.read_f32(a + 4), mem.read_f32(a + 8) }
end
local function show(what)
    local s = world.sword_state()
    say("%s: target %s owner %s at (%.1f, %.1f, %.1f), calls %d, pointing calls %d, angle %.4f, pointing %s, hoisting %s",
        what, tostring(s.target), tostring(s.owner), s.x, s.y, s.z, s.calls, s.pointing_calls, s.angle,
        tostring(s.pointing), tostring(s.hoisting))
    return s
end

local newGame = false
mod.on_state_loaded(function() newGame = true end)

local function main()
    stage("start")
    -- The title's attract demo also plays Wander: wait for the New Game.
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
    local hash0 = colossus.story_hash()
    say("player at (%.1f, %.1f, %.1f), story hash %08x", p0.x, p0.y, p0.z, hash0)

    map.marker { id = "lair", kind = "colossus", icon = 5, x = p0.x + 600, y = p0.y, z = p0.z + 400,
        label = "The fox's lair" }
    map.marker { id = "altar", kind = "shrine", pos = { p0.x - 800, p0.y, p0.z - 200 }, label = "Old altar",
        color = 0xFFD080 }
    map.marker { id = "here", kind = "cursor", x = p0.x, y = p0.y, z = p0.z, color = 0x60C0FF, pulse = true }
    map.marker { id = "lair", kind = "colossus", icon = 6, x = p0.x + 650, y = p0.y, z = p0.z + 400,
        label = "The fox's lair" }
    local ids = {}
    for _, m in ipairs(map.markers()) do ids[#ids + 1] = m.id end
    say("markers set: %s", table.concat(ids, ", "))
    stage("markers")

    if game.call.getSelectWeapon() ~= 1 then game.call.setSelectWeapon(1) end
    colossus.press("square", 6) -- draws the sword
    wait(60)
    colossus.press("circle", 100000)
    wait(90)
    show("raised, story target")

    -- At the sight's own aim point: the beam heads straight at it.
    for _ = 1, 60 do
        world.sword_target(markerPos())
        coroutine.yield()
    end
    local on = show("target on the aim point")
    -- 500 units out along the beam (the sword point toward the aim point): a far place the sword points at.
    local p = player()
    local m = markerPos()
    local fr = on.from
    local dx, dy, dz = m[1] - fr[1], m[2] - fr[2], m[3] - fr[3]
    local len = math.max(math.sqrt(dx * dx + dy * dy + dz * dz), 0.001)
    for _ = 1, 60 do -- the beam moves a little each frame (the stance settles): the target is kept on it
        local s = world.sword_state()
        m = markerPos()
        fr = s.from
        dx, dy, dz = m[1] - fr[1], m[2] - fr[2], m[3] - fr[3]
        len = math.max(math.sqrt(dx * dx + dy * dy + dz * dz), 0.001)
        world.sword_target { fr[1] + dx / len * 500, fr[2] + dy / len * 500, fr[3] + dz / len * 500 }
        coroutine.yield()
    end
    local far = show("target 500 out along the beam")
    -- Behind the player: the far side of the sword from the aim point.
    world.sword_target { x = fr[1] - dx / len * 500, y = fr[2] - dy / len * 500, z = fr[3] - dz / len * 500 }
    wait(60)
    local off = show("target behind the player")
    world.sword_target(nil)
    wait(30)
    local back = show("target cleared")
    colossus.press("", 0)
    wait(60)
    say("RESULT sword: on-target pointing %s (angle %.4f), far pointing %s (angle %.4f), behind pointing %s " ..
        "(angle %.4f), cleared target %s", tostring(on.pointing), on.angle, tostring(far.pointing), far.angle,
        tostring(off.pointing), off.angle, tostring(back.target))
    local hash1 = colossus.story_hash()
    say("story hash %08x (%s)", hash1, hash1 == hash0 and "same" or "DIFFERS")
    stage("done")
    colossus.press("start", 10)
    wait(600)
    local drawn = {}
    for _, mk in ipairs(map.markers()) do drawn[#drawn + 1] = mk.id .. "=" .. mk.drawn end
    say("after the map: drawn %s", table.concat(drawn, ", "))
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
