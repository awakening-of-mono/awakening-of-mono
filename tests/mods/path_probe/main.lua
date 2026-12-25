-- The path probe: a headless test of colossus paths. It registers its own
-- row on the title's Custom Colossi list (the first row: enable no fight mod beside it), saves a 4-point path into its
-- data/placement.json through the workbench (developer mode), and spawns a colossus whose table brain walks that path
-- by name. The player is held far off for a lap, then put near the colossus (it leaves the path to chase), then far
-- off again (it goes back to the path). Last, the brain stops and colossus.follow_path walks a back-and-forth path.
-- Every 30 ticks a POS line logs the root, its heading and the brain's mode. Test aids, not play: the player is placed
-- by the probe, life is topped up and death is off.
local AT = { x = 110, z = -230 }
local S = 20 -- half the square's side
local SQUARE = { { AT.x - S, AT.z - S }, { AT.x + S, AT.z - S }, { AT.x + S, AT.z + S }, { AT.x - S, AT.z + S } }
local LAP_TICKS, CHASE_TICKS, BACK_TICKS, LUA_TICKS = 2400, 420, 1500, 1500

local tick = 0
local function say(fmt, ...)
    log.info(string.format("[path-probe] " .. fmt, ...))
end
local function wait(n)
    for _ = 1, n do coroutine.yield() end
end
local function player()
    local ok, x, y, z, yaw, hp, grip, mode = pcall(colossus.player)
    if not ok then return nil end
    return { x = x, y = y, z = z, yaw = yaw, hp = hp, mode = mode }
end
local function cellU32(name)
    return mem.read_u32(mem.cell_info(name).address)
end

local function chooseOnTitle()
    local function frames()
        local _, _, f = colossus.results_open()
        return f
    end
    local f0 = frames()
    while frames() < f0 + 20 do coroutine.yield() end
    for _ = 1, 20 do
        local f1 = frames()
        colossus.press("r1", 6)
        wait(12)
        local _, _, _, open = colossus.results_open()
        if open then break end
        wait(60)
        if frames() == f1 then colossus.press("start", 6) wait(120) end
    end
    colossus.press("cross", 6)
end

local function waitPlay()
    local steady, frames = 0, -1
    while steady < 120 do
        local p = player()
        local _, _, now = colossus.results_open()
        local playing = cellU32("vschedGameTimeExec") == 1 and cellU32("__gameMode") & 1 == 0
        steady = (playing and p and p.mode == "DEFAULT" and p.hp > 0 and now == frames) and steady + 1 or 0
        frames = now
        coroutine.yield()
    end
end

local function travel(x, z)
    for i = 1, 1800 do
        colossus.place_player(x, 400, z, 0)
        coroutine.yield()
        local y = i >= 90 and colossus.terrain(0, x, z)
        if y then
            colossus.place_player(x, y + 1.5, z, 0)
            return
        end
    end
    error("the ground never streamed in")
end

local h
local function pos(what)
    local x, _, z, yaw = colossus.position(h)
    local mode = colossus.brain_state(h)
    local name, target, reached, laps = colossus.path_state(h)
    local p = player()
    local d = p and math.sqrt((p.x - x) ^ 2 + (p.z - z) ^ 2) or -1
    say("POS %s tick %d at (%.2f, %.2f) heading %.1f mode %s player %.1f away%s", what, tick, x, z, yaw,
        tostring(mode), d, name and string.format(" path %s target %d reached %d laps %d", name, target, reached, laps)
        or "")
end
-- Runs n ticks holding the player at (x, z) (placed again when it drifts), logging every 30.
local function hold(n, what, x, z)
    local y = colossus.terrain(0, x, z)
    for t = 1, n do
        local p = player()
        if p and p.hp < 100 then game.call.setPlayerHp(100) end
        if x and (t == 1 or (p and ((p.x - x) ^ 2 + (p.z - z) ^ 2) > 4)) then
            colossus.place_player(x, (y or p.y) + 1.5, z, 0)
        end
        coroutine.yield()
        if t % 30 == 0 then pos(what) end
    end
end

local BRAIN = {
    start = "patrol",
    motions = {
        walk = { anim = "walk", rate = 0.30, speed = 5.5, face = 25 },
        stride = { anim = "walk", rate = 0.38, speed = 7.0, face = 60 },
    },
    modes = {
        -- The path is the one the workbench saved in data/placement.json (not in this table's paths).
        patrol = {
            motion = "walk",
            path = "square",
            look = false,
            go = { { to = "chase", when = { { "LessDistanceToPlayerWorldXZ", 35 } } } },
        },
        chase = {
            motion = "stride",
            look = "player",
            go = { { to = "patrol", after = 1.0, when = { { "OverDistanceToPlayerWorldXZ", 60 } } } },
        },
    },
}

local function run()
    waitPlay()
    colossus.entry_done("path_probe")
    -- The workbench's placement editor: the path saved where a modder's Save puts it.
    local placed = workbench.placement { paths = { square = { points = SQUARE, loop = true } } }
    local file = workbench.placement_save()
    say("placement saved to %s with %d point(s) in square", tostring(file), #placed.paths.square.points)
    local back = json.load("placement.json")
    say("placement.json read back: paths.square has %d points, loop %s", #back.paths.square.points,
        tostring(back.paths.square.loop))

    travel(AT.x, AT.z + 100)
    wait(60)
    mem.write_u32(mem.cell_info("playerEnableDeath").address, 0)
    h = assert(colossus.spawn { stage = 221, object = "DORMIN_P", x = AT.x - 40, z = AT.z - 40, scale = 3,
        feet = { 2, 4, 6, 8 } })
    repeat
        coroutine.yield()
        local st, why = colossus.state(h)
        assert(st ~= "failed", tostring(why))
    until st == "ready"
    say("colossus %d ready at tick %d", h, tick)
    local modes = colossus.brain(h, BRAIN)
    say("brain up: %d modes", modes)

    say("PHASE lap: the player far off")
    hold(LAP_TICKS, "lap", AT.x, AT.z + 100)
    local x, _, z, yaw = colossus.position(h)
    local fx, fz = math.sin(math.rad(yaw)), math.cos(math.rad(yaw))
    say("PHASE chase: the player 25 in front of the colossus")
    hold(CHASE_TICKS, "chase", x + fx * 25, z + fz * 25)
    say("PHASE back: the player far off again")
    hold(BACK_TICKS, "back", AT.x, AT.z + 100)

    say("PHASE lua: brain off, follow_path back and forth")
    colossus.brain(h, nil)
    colossus.motion(h, "walk", { rate = 0.30 })
    local n = colossus.follow_path(h, { points = { { AT.x - 30, AT.z }, { AT.x, AT.z + 10 }, { AT.x + 30, AT.z } },
        loop = "pingpong" }, { speed = 5.5, turn = 30, arrive = 4 })
    say("follow_path: %d points", n)
    hold(LUA_TICKS, "lua", AT.x, AT.z + 100)
    local name, target, reached, laps, ended = colossus.path_state(h)
    say("PATH STATE %s target %d reached %d laps %d ended %s", tostring(name), target, reached, laps, tostring(ended))
    colossus.stop_path(h)
    say("stopped: path_state is %s", tostring(colossus.path_state(h)))
    mem.write_u32(mem.cell_info("playerEnableDeath").address, 1)
    colossus.despawn(h)
    while colossus.state(h) ~= "gone" do coroutine.yield() end
    say("PATH PROBE DONE tick %d", tick)
end

colossus.register_fight { id = "path_probe", name = "Path probe", entry = "title", info = "A test" }

local co = coroutine.create(function()
    chooseOnTitle()
    repeat coroutine.yield() until colossus.entry()
    run()
end)
mod.on_tick(function()
    tick = tick + 1
    if coroutine.status(co) == "suspended" then
        local ok, err = coroutine.resume(co)
        if not ok then say("FAILED: %s", tostring(err)) end
    end
end)
