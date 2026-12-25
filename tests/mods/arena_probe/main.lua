-- A headless probe of the arena module: from the title's Custom Colossi
-- list into play, then into an arena and back. It logs the arena's pieces, the ground under a grid, the player's
-- contact while standing and walking, rays against the pieces, what the game's own ground query (colossus.terrain)
-- answers there, and the return. data/plan.json may override the arena: {"arena": {...arena.enter's table...},
-- "walk": ticks, "spawn": true}. Every step logs "PROBE <name>".
local plan = json.load("plan.json") or {}

local ARENA = plan.arena or {
    stages = { 221 },
    pieces = { { object = "END_HOME_PLAYABLE1", part = "end_home_playable1" } },
    start = { x = 0, z = 0, yaw = 0 },
}

local tick = 0
local function say(fmt, ...)
    log.info(string.format("[arena-probe] " .. fmt, ...))
end
local function step(name)
    say("PROBE %s tick=%d", name, tick)
end
local function wait(n)
    for _ = 1, n do coroutine.yield() end
end
local function press(b, n)
    colossus.press(b, n or 6)
end
local function titleFrames()
    local _, _, frames = colossus.results_open()
    return frames
end
local function cellU32(name)
    local c = mem.cell_info(name)
    return c and mem.read_u32(c.address) or -1
end
local function inPlay()
    return cellU32("vschedGameTimeExec") == 1 and cellU32("__gameMode") & 1 == 0
end
local function player()
    local ok, x, y, z, yaw, hp, grip, mode = pcall(colossus.player)
    if not ok then return nil end
    return { x = x, y = y, z = z, yaw = yaw, hp = hp, grip = grip, mode = mode }
end

local function waitPlay()
    local steady, frames = 0, -1
    for _ = 1, 40000 do
        local p = player()
        local now = titleFrames()
        steady = (inPlay() and p and p.mode == "DEFAULT" and p.hp > 0 and now == frames) and steady + 1 or 0
        frames = now
        if steady >= 120 then return true end
        coroutine.yield()
    end
    return false
end

local function chooseOnTitle()
    local f0 = titleFrames()
    while titleFrames() < f0 + 20 do coroutine.yield() end
    step("title")
    local open
    for _ = 1, 20 do
        local f1 = titleFrames()
        press("r1")
        wait(12)
        _, _, _, open = colossus.results_open()
        if open then break end
        wait(60)
        if titleFrames() == f1 then press("start") wait(120) end
    end
    say("custom colossi list open: %s", tostring(open))
    press("cross")
    wait(30)
end

local function logPlayer(tag)
    local a = arena.player()
    say("%s: (%.2f, %.2f, %.2f) yaw %.1f mode %s, ground piece %d gap %.3f, parent piece %d", tag, a.x, a.y, a.z,
        a.yaw, a.mode, a.ground, a.gap, a.parent)
    return a
end

local function groundGrid()
    local hits, n, lo, hi = 0, 0, math.huge, -math.huge
    local rows = {}
    for z = -120, 120, 20 do
        local row = {}
        for x = -120, 120, 20 do
            n = n + 1
            local y, piece = arena.ground(x, z)
            if y then
                hits = hits + 1
                lo, hi = math.min(lo, y), math.max(hi, y)
                row[#row + 1] = string.format("%6.1f", y)
            else
                row[#row + 1] = "     ."
            end
        end
        rows[#rows + 1] = string.format("z %4d:", z) .. table.concat(row, "")
    end
    say("ground: %d of %d points answer, heights %.2f .. %.2f", hits, n, lo, hi)
    for _, r in ipairs(rows) do say("%s", r) end
end

local function rays()
    local hits = 0
    for k = 0, 7 do
        local a = math.rad(k * 45)
        for _, h in ipairs(plan.ray_heights or { -18, -12 }) do
            local x0, z0 = plan.ray_from and plan.ray_from[1] or 0, plan.ray_from and plan.ray_from[2] or 60
            local x1, z1 = x0 + math.sin(a) * 200, z0 + math.cos(a) * 200
            local x, y, z, piece = arena.ray(x0, h, z0, x1, h, z1)
            if x then
                hits = hits + 1
                say("ray %d deg at %g: hit (%.2f, %.2f, %.2f) piece %d, %.1f out", k * 45, h, x, y, z, piece,
                    math.sqrt(x * x + z * z))
            end
        end
    end
    local x, y, z, piece = arena.ray(0, 50, 0, 0, -50, 0)
    for i, r in ipairs(plan.rays or {}) do
        local hx, hy, hz, hp = arena.ray(r[1], r[2], r[3], r[4], r[5], r[6])
        say("ray %d (%g, %g, %g) -> (%g, %g, %g): %s", i, r[1], r[2], r[3], r[4], r[5], r[6],
            hx and string.format("hit (%.2f, %.2f, %.2f) piece %d", hx, hy, hz, hp) or "none")
    end
    say("rays: %d of 16 level rays hit; down the middle: %s", hits,
        x and string.format("(%.2f, %.2f, %.2f) piece %d", x, y, z, piece) or "none")
end

local function gameGround()
    local answered = 0
    for _, pt in ipairs({ { 0, 0 }, { 30, 0 }, { -30, 0 }, { 0, 30 }, { 0, -30 } }) do
        local wx, _, wz = arena.to_world(pt[1], 0, pt[2])
        local y = colossus.terrain(0, wx, wz)
        local ay = arena.ground(pt[1], pt[2])
        local oy = arena.info().y
        if y then answered = answered + 1 end
        say("game ground query at (%g, %g): %s, the arena's ray %s", pt[1], pt[2],
            y and string.format("%.2f", y - oy) or "none", ay and string.format("%.2f", ay) or "none")
    end
    say("the game's ground query answers %d of 5 arena points", answered)
end

local function walk(ticks)
    local a0 = logPlayer("before the walk")
    colossus.sticks { ly = -1, ticks = ticks }
    for t = 1, ticks + 30 do
        coroutine.yield()
        if t % 60 == 0 then logPlayer("walking " .. t) end
    end
    local a1 = logPlayer("after the walk")
    say("walked %.2f units, height %.2f -> %.2f", math.sqrt((a1.x - a0.x) ^ 2 + (a1.z - a0.z) ^ 2), a0.y, a1.y)
end

-- Steering by the player's own travel: the stick's angle in the camera's frame is turned by the error between where
-- the player is heading and where the target is, after one calibration of the turn's sign.
local function heading(a0, a1)
    return math.atan(a1.x - a0.x, a1.z - a0.z)
end
local function wrap(a)
    while a > math.pi do a = a - 2 * math.pi end
    while a < -math.pi do a = a + 2 * math.pi end
    return a
end
-- Runs toward (tx, tz) for `ticks`, R1 held unless `grab` is false, Triangle (jump) every `jump` ticks when given;
-- logs the climb: each mode it enters and the height range it held in each mode. Once the player grips or hangs, R1
-- stays held and the stick pushes up; Triangle then only when `pull`.
local function steer(tag, tx, tz, ticks, jump, up, grab, pull)
    local theta, sign = 0, 1
    local a = arena.player()
    local function go(th, n)
        colossus.sticks { lx = math.sin(th), ly = -math.cos(th), ticks = n }
        local b = arena.player()
        wait(n)
        return b, arena.player()
    end
    if not up then
        local b0, b1 = go(0, 20)
        local h0 = heading(b0, b1)
        local c0, c1 = go(0.6, 20)
        local h1 = heading(c0, c1)
        sign = wrap(h1 - h0) >= 0 and 1 or -1
        theta = 0.6
    end
    local top, modes, last, span = a.y, {}, nil, {}
    for t = 1, ticks, 10 do
        local p0 = arena.player()
        local held = p0.mode:find("GRIP") or p0.mode:find("HANG")
        if jump and t % jump < 10 and (pull or not held) then
            colossus.press(held and "r1+triangle" or "triangle", held and 12 or 6)
        elseif grab and (held or not jump or t % jump >= 20) then
            colossus.press("r1", 12)
        end
        local stick = (up or held) and 0 or theta
        colossus.sticks { lx = math.sin(stick), ly = -math.cos(stick), ticks = 12 }
        wait(10)
        local p1 = arena.player()
        top = math.max(top, p1.y)
        modes[p1.mode] = (modes[p1.mode] or 0) + 1
        local sp = span[p1.mode] or { lo = p1.y, hi = p1.y }
        sp.lo, sp.hi = math.min(sp.lo, p1.y), math.max(sp.hi, p1.y)
        span[p1.mode] = sp
        if p1.mode ~= last then
            say("%s %d: mode %s at (%.2f, %.2f, %.2f), ground piece %d gap %.2f, parent %d", tag, t, p1.mode, p1.x,
                p1.y, p1.z, p1.ground, p1.gap, p1.parent)
            last = p1.mode
        end
        local d = math.sqrt((p1.x - p0.x) ^ 2 + (p1.z - p0.z) ^ 2)
        if d > 0.05 and not up and not held then
            local want = math.atan(tx - p1.x, tz - p1.z)
            theta = theta + sign * wrap(want - heading(p0, p1)) * 0.5
        end
    end
    local e = arena.player()
    local list = {}
    for m, n in pairs(modes) do
        list[#list + 1] = string.format("%s %d (y %.2f..%.2f)", m, n, span[m].lo, span[m].hi)
    end
    say("%s: from y %.2f to %.2f (highest %.2f) at (%.2f, %.2f), modes: %s", tag, a.y, e.y, top, e.x, e.z,
        table.concat(list, ", "))
    return e, top
end

local function climbTests()
    for _, c in ipairs(plan.climbs or {}) do
        arena.place_player(c.x, c.y, c.z, c.yaw or 0)
        wait(60)
        step("climb-" .. c.name)
        steer(c.name, c.tx, c.tz, c.ticks or 600, c.jump, false, c.grab ~= false)
        if c.up then steer(c.name .. "-up", c.tx, c.tz, c.up, nil, true, true) end
        if c.pull then steer(c.name .. "-pull", c.tx, c.tz, c.pull, 30, true, true, true) end
    end
end

-- The story hash: the bytes gameFlagCheckPointSave copies into a save (gameFlags through omakeStat's 0x70 bytes,
-- one run of 0x8F8), FNV-1a as colossus.story_hash, but with game flags 626..632 cleared first as that function
-- clears them in the save image: they never reach a save, and the game clears 626 on its own while the player stands
-- anywhere (the arena or the shrine). The diff names every changed word by cell, the excluded ones included.
local STORY_CELLS = { "gameFlags", "gameWork", "fruitsFlags", "tailsFlags", "gexsFlags", "omakeStat", "omakeGetFlags",
    "omakeSelectFlags", "savedGameTime", "bossClearCnt", "gameClearCnt", "gameDataExistIcoData", "gameHardMode",
    "savedClock", "timeAttackBestTimes" }
local STORY_SIZE = 0x8F8
local UNSAVED = { [0x4E] = 0xFC, [0x4F] = 0x01 } -- gameFlags bits 626..632
local function storySnap()
    local base, bytes = mem.cell_info("gameFlags").address, {}
    for o = 0, STORY_SIZE - 1 do bytes[o] = mem.read_u8(base + o) end
    return { base = base, bytes = bytes }
end
local function fnv(snap, mask)
    local h = 2166136261
    for o = 0, STORY_SIZE - 1 do
        local b = snap.bytes[o]
        if mask and UNSAVED[o] then b = b & ~UNSAVED[o] & 0xFF end
        h = ((h ~ b) * 16777619) & 0xFFFFFFFF
    end
    return h
end
local function storyDiff(a, b)
    local cells = {}
    for _, n in ipairs(STORY_CELLS) do cells[#cells + 1] = { name = n, at = mem.cell_info(n).address } end
    local n = 0
    for o = 0, STORY_SIZE - 1 do
        local x, y = a.bytes[o], b.bytes[o]
        if x ~= y then
            local at, c = a.base + o, cells[1]
            for _, e in ipairs(cells) do if e.at <= at then c = e end end
            local unsaved = UNSAVED[o] and (x ~ y) & ~UNSAVED[o] == 0
            say("story diff: %s+0x%X: %02x -> %02x%s", c.name, at - c.at, x, y,
                unsaved and " (game flags 626..632, not saved)" or "")
            n = n + 1
        end
    end
    say("story diff: %d bytes differ", n)
end

local function main()
    chooseOnTitle()
    assert(waitPlay(), "never reached play")
    step("in-play")
    colossus.entry_done("arena_probe")
    local p0 = player()
    local snap0 = storySnap()
    local hash0 = fnv(snap0, true)
    say("in play at (%.2f, %.2f, %.2f) mode %s hp %.1f, story hash %08x (unmasked %08x, colossus.story_hash %08x)",
        p0.x, p0.y, p0.z, p0.mode, p0.hp, hash0, fnv(snap0), colossus.story_hash())
    colossus.fade(true, 0.5)
    wait(40)
    local ok, err = arena.enter(ARENA)
    assert(ok, err)
    local st, why
    for _ = 1, 3600 do
        st, why = arena.state()
        if st ~= "entering" then break end
        coroutine.yield()
    end
    assert(st == "ready", "arena " .. tostring(st) .. ": " .. tostring(why))
    step("arena-ready")
    colossus.fade(false, 0.5)
    local info = arena.info()
    say("arena at (%.1f, %.1f, %.1f): %d of %d pieces placed", info.x, info.y, info.z, info.placed, info.pieces)
    groundGrid()
    wait(60)
    for i = 1, 6 do
        logPlayer("standing " .. i * 30)
        wait(30)
    end
    rays()
    gameGround()
    step("walk")
    walk(plan.walk or 300)
    climbTests()
    if plan.spawn then
        local wx, wy, wz = arena.to_world(plan.spawn.x or 0, 0, plan.spawn.z or 40)
        local h = assert(colossus.spawn { stage = 221, object = "DORMIN_P", x = wx, z = wz, scale = 3,
            feet = { 2, 4, 6, 8 }, grid = plan.spawn.grid or 40 })
        repeat coroutine.yield() until colossus.state(h) ~= "loading"
        local cs, cw = colossus.state(h)
        say("dormin in the arena: %s %s", cs, tostring(cw))
        if cs == "ready" then
            local x, y, z = colossus.position(h)
            say("dormin at (%.2f, %.2f, %.2f), arena-local y %.2f", x, y, z, y - info.y)
            wait(300)
            colossus.despawn(h)
            repeat coroutine.yield() until colossus.state(h) == "gone"
        end
    end
    step("leave")
    colossus.fade(true, 0.5)
    wait(40)
    arena.leave()
    repeat coroutine.yield() until arena.state() ~= "ready" and arena.state() ~= "leaving"
    colossus.fade(false, 0.5)
    wait(60)
    local p1 = player()
    local snap1 = storySnap()
    local hash1 = fnv(snap1, true)
    say("back at (%.2f, %.2f, %.2f) mode %s: %.3f from the start, story hash %08x (%s)", p1.x, p1.y, p1.z, p1.mode,
        math.sqrt((p1.x - p0.x) ^ 2 + (p1.y - p0.y) ^ 2 + (p1.z - p0.z) ^ 2), hash1,
        hash1 == hash0 and "same" or "DIFFERS")
    storyDiff(snap0, snap1)
    wait(600)
    p1 = player()
    say("600 ticks later: (%.2f, %.2f, %.2f) mode %s hp %.1f", p1.x, p1.y, p1.z, p1.mode, p1.hp)
    step("done")
    colossus.to_title()
end

colossus.register_fight { id = "arena_probe", name = "Arena probe", entry = "title", hp = 100, grip = 100,
    info = "A test of the arena module" }

local co
mod.on_tick(function()
    tick = tick + 1
    if co == nil then
        co = coroutine.create(main)
    end
    if co and coroutine.status(co) == "suspended" then
        local ok, e = coroutine.resume(co)
        if not ok then
            say("FAILED: %s", tostring(e))
            co = false
        end
    end
end)
