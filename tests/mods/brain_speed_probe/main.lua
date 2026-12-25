-- The brain speed probe: a headless test that a table brain's motion `speed` is the real walk speed. For each walking
-- motion of the dormin_table_brain sample a fresh colossus walks at a player held far ahead, and the probe logs the
-- straight-line distance it covered over a window, as world units a second, against the motion's `speed`. The window
-- is long (20 s) so the walk's own sway, a few units back and forth each step, weighs under 2%. data/probe.json, when
-- present, replaces any of: motions, start, player, arena ({x, z, r}: the sample's circle), settle, window.
-- Test aids, not play: the player is placed by the probe and death is off.
local CFG = {
    motions = {
        walk = { anim = "walk", rate = 0.30, speed = 5.5, face = 25 },
        stride = { anim = "walk", rate = 0.38, speed = 7.0, face = 35 },
    },
    start = { x = 110, z = -300 },
    player = { x = 110, z = -20 },
    settle = 120, -- ticks before the window: the motion's blend and the first step
    window = 1200,
    trace = 60, -- ticks between POS lines
}

local tick = 0
local function say(fmt, ...)
    log.info(string.format("[speed-probe] " .. fmt, ...))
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

local function holdPlayer()
    local p, at = player(), CFG.player
    if p and ((p.x - at.x) ^ 2 + (p.z - at.z) ^ 2) > 4 then
        local y = colossus.terrain(0, at.x, at.z)
        colossus.place_player(at.x, (y or p.y) + 1.5, at.z, 0)
    end
end

-- A fresh colossus at the start, spawned as the sample spawns it; the player goes there first so the ground under it
-- streams in.
local function spawn()
    travel(CFG.start.x, CFG.start.z + 40)
    wait(60)
    local h = assert(colossus.spawn { stage = 221, object = "DORMIN_P", x = CFG.start.x, z = CFG.start.z, scale = 3,
        feet = { 2, 4, 6, 8 } })
    repeat
        coroutine.yield()
        local st, why = colossus.state(h)
        assert(st ~= "failed", tostring(why))
    until st == "ready"
    travel(CFG.player.x, CFG.player.z)
    wait(60)
    return h
end

-- One walk in motion `key`: a one-mode brain, settle + window ticks; the speed is the straight line over the window.
local function measure(key, m)
    local h = spawn()
    say("colossus %d ready at tick %d", h, tick)
    local brain = { start = "go", arena = CFG.arena, motions = { [key] = m },
        modes = { go = { motion = key, look = false, go = {} } } }
    colossus.brain(h, brain)
    local x0, z0, x, z, yaw
    for t = 1, CFG.settle + CFG.window do
        holdPlayer()
        coroutine.yield()
        x, _, z, yaw = colossus.position(h)
        if t == CFG.settle then
            x0, z0 = x, z
        end
        if t % CFG.trace == 0 then
            say("POS %s t %d at (%.2f, %.2f) heading %.1f", key, t, x, z, yaw)
        end
    end
    local real = math.sqrt((x - x0) ^ 2 + (z - z0) ^ 2) / (CFG.window / 60)
    say("SPEED %s rate %.2f speed %.2f real %.3f a second (%.1f%% of speed)", key, m.rate or 0, m.speed, real,
        100 * real / m.speed)
    colossus.brain(h, nil)
    colossus.despawn(h)
    while colossus.state(h) ~= "gone" do coroutine.yield() end
end

local function run()
    waitPlay()
    colossus.entry_done("brain_speed_probe")
    local ok, cfg = pcall(json.load, "probe.json")
    if ok and type(cfg) == "table" then
        for k, v in pairs(cfg) do CFG[k] = v end
        say("settings from data/probe.json")
    end
    mem.write_u32(mem.cell_info("playerEnableDeath").address, 0)
    local keys = {}
    for k in pairs(CFG.motions) do keys[#keys + 1] = k end
    table.sort(keys)
    for _, k in ipairs(keys) do measure(k, CFG.motions[k]) end
    mem.write_u32(mem.cell_info("playerEnableDeath").address, 1)
    say("SPEED PROBE DONE tick %d", tick)
end

colossus.register_fight { id = "brain_speed_probe", name = "Brain speed probe", entry = "title", info = "A test" }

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
