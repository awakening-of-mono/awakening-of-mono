-- @TITLE@: a colossus made with tools/new_colossus.py. Its model is imported into Dormin's files
-- (groups/@ID@, built by make_mod.py) and fought in four parts:
--   entry   the title's Custom Colossi list arms the fight; once in play, the mod takes the player to the arena
--           (a loaded game goes through Reminiscence, so its story is untouched and it ends where it started)
--   setup   the colossus spawned, its weak points defined; with a trigger zone, it waits for the player to walk in;
--           then the intro (data/cutscenes/intro.json, or a held shot from the intro camera spot, or none)
--   fight   the music on, the brain ticks until the colossus or the player falls
--   ending  the collapse (with data/cutscenes/death.json or the death camera spot), the results, the player returned
-- data/placement.json and data/cutscenes/ are what the workbench's Placement and Cutscene camera tabs save.
local settings = require("settings")

-- Which brain runs: "lua" (brain.lua, a state machine in Lua the host ticks) or "table" (brain_table.lua, modes and
-- transitions the game's own script system runs, as it runs the sixteen colossi's).
local BRAIN_KIND = "@BRAIN_KIND@"
local Brain = require("brain")

local cfg = settings.load()
do -- test switches in data/settings.json, not player settings
    local ok, saved = pcall(json.load, "settings.json")
    cfg.trace = ok and type(saved) == "table" and saved.trace == true
    cfg.show_surfaces = ok and type(saved) == "table" and saved.show_surfaces == true
end

-- Where it stands, where the player arrives, the arena, the trigger zone and the camera spots: data/placement.json
-- (world x, z; the ground's height is found). Each item may be absent.
local place = json.load("placement.json") or {}
local AT = place.colossus or { x = 110, z = -230, yaw = 0 }
local FIGHT = {
    id = "@ID@",
    name = "@TITLE@",
    group = "@ID@", object = "@OBJECT@", scale = 3, life = 40,
    at = AT,
    start = place.player or { x = 110, z = -290 },
    -- The brain's home: lunges stop at its edge. The arena circle, or home_radius round the colossus's spot.
    home = place.arena and { x = place.arena.x, z = place.arena.z, r = place.arena.r }
        or { x = AT.x, z = AT.z, r = place.home_radius or 45 },
    trigger = place.trigger, -- walking into it starts the fight; none: the fight starts on arrival
    camera = { intro = place.intro_camera, death = place.death_camera },
    feet = { @FEET@ },  -- the leg tips (Dormin's node numbers): the nodes the body stands on
    -- Battle music: resident sequences named by their files; the first one loaded plays.
    music = { "M14B_01", "M12B_01", "M11B_01", "pinch_14" },
}
-- The ambient zone: walking into it blends the fog and light to a game look (its "use", such as "avion" for the
-- haze of Avion's fight) and back on leaving. The workbench's Placement tab sets it; uncomment to turn it on.
-- if place.ambient_zone then ambient.zone("arena", place.ambient_zone) end
-- The world objects the workbench's Placement tab hides, moves, breaks or adds: placed.apply makes them, from
-- on_tick (once), for example where the fight starts: if place.objects then placed.apply(place.objects) end
-- The title entry's stats; a loaded game keeps its own.
local STATS = { normal = { hp = 100, grip = 100 }, hard = { hp = 70, grip = 80 } }

local tick = 0
local current -- the running fight's coroutine
local defeated, died, triggered = false, false, false

local logger = log
local function log(fmt, ...)
    logger.info(string.format("[@TAG@] " .. fmt, ...))
end

local function wait(n)
    for _ = 1, n do coroutine.yield() end
end

local function player()
    local ok, x, y, z, yaw, hp, grip, mode = pcall(colossus.player)
    if not ok then return nil end
    return { x = x, y = y, z = z, yaw = yaw, hp = hp, grip = grip, mode = mode }
end

local function cell_u32(name)
    return mem.read_u32(mem.cell_info(name).address)
end

-- The game's play loop is running and loaded (the title's attract scene has a standing player too).
local function in_play()
    return cell_u32("vschedGameTimeExec") == 1 and cell_u32("__gameMode") & 1 == 0
end

-- In play and at rest: a player standing, alive, for two seconds with no title frame drawn.
local function wait_for_play()
    local steady, frames = 0, -1
    while steady < 120 do
        local p = player()
        local _, _, now = colossus.results_open()
        steady = (in_play() and p and p.mode == "DEFAULT" and p.hp > 0 and now == frames) and steady + 1 or 0
        frames = now
        coroutine.yield()
    end
end

-- Reminiscence's end: the restart puts the player back at the checkpoint the entry stored.
local function end_reminiscence()
    colossus.reminiscence_end()
    for _ = 1, 3600 do
        if cell_u32("gameflowState") ~= 5 then break end
        coroutine.yield()
    end
    wait_for_play()
end

-- Holds the player above (x, z) until the ground there has streamed in, then stands them on it. The spawn samples
-- the ground under the colossus, so its place is visited first.
local function travel(x, z)
    for i = 1, 1800 do
        colossus.place_player(x, 400, z, 0)
        coroutine.yield()
        if i >= 30 and colossus.terrain(0, x, z) then
            for _ = 1, 60 do
                colossus.place_player(x, 400, z, 0)
                coroutine.yield()
            end
            local y = colossus.terrain(0, x, z)
            if y then
                colossus.place_player(x, y + 1.5, z, 0)
                return y
            end
        end
    end
    error("the ground at (" .. x .. ", " .. z .. ") never streamed in")
end

-- ------------------------------------------------------------------ cutscenes

-- The cut `name` the workbench's director saved (data/cutscenes/<name>.json), or else a shot held `hold` seconds
-- from the placement's camera spot, or nil.
local function scene(name, h, hold)
    local ok, spec = pcall(cutscene.load, name, { colossus = h })
    if ok then
        log("%s: the cut data/cutscenes/%s.json, %d step(s)", name, name, #spec)
    else
        if not tostring(spec):find("does not exist", 1, true) then log("%s: %s", name, tostring(spec)) end
        local spot = FIGHT.camera[name]
        if not spot then return nil end
        spec = { name = name, end_blend = 1,
            { camera = { at = spot.at, look = spot.look, fov = spot.fov } }, { wait = hold } }
        log("%s: the %s_camera spot, held %.1f s", name, name, hold)
    end
    spec.name = spec.name or name
    return spec
end

-- Starts a scene; returns a function that is true once it has ended (at once when there is none).
local function play(spec)
    if not spec then return function() return true end end
    local ended = false
    spec.on_end = function(skipped)
        ended = true
        log("%s ended%s", spec.name, skipped and " (skipped)" or "")
    end
    local ok, err = pcall(cutscene.play, spec)
    if not ok then
        log("%s not played: %s", spec.name, tostring(err))
        return function() return true end
    end
    return function() return ended end
end

-- ------------------------------------------------------------------ setup

local function setup()
    local h = assert(colossus.spawn { group = FIGHT.group, object = FIGHT.object, x = FIGHT.at.x, z = FIGHT.at.z,
        yaw = FIGHT.at.yaw, scale = FIGHT.scale, points = #Brain.POINTS, life = FIGHT.life, feet = FIGHT.feet })
    while true do
        local st, why = colossus.state(h)
        if st == "ready" then break end
        assert(st ~= "failed", "the spawn failed: " .. tostring(why))
        coroutine.yield()
    end
    wait(30)
    if cfg.show_surfaces then log("surface overlay: %s", tostring(dev.show_surfaces(true))) end
    -- The weak points: the triangles the import tagged from each material's aom_weak_point.
    local per = FIGHT.life / #Brain.POINTS
    for i, pt in ipairs(Brain.POINTS) do
        local n = colossus.weak_define(h, i, { part = pt.part })
        log("weak point %d (%s): %d triangles", i, pt.name, n)
        local w = 0.34 * (per / 16.67) -- three full stabs clear a point
        colossus.weak_damage(h, i, { w, w * 0.1, w * 1.5, w })
        if pt.texture then colossus.weak_texture(h, i, pt.texture) end
    end
    colossus.weak_glow(h, cfg.weak_point_glow)
    local brain = Brain.new(h, { scale = FIGHT.scale, difficulty = cfg.difficulty, shake_strength = cfg.shake_strength,
        log = log, trace = cfg.trace, home = FIGHT.home })
    return h, brain
end

-- The trigger zone: the colossus stands until the player walks in.
local function wait_for_trigger()
    if not FIGHT.trigger then return end
    local z = FIGHT.trigger
    triggered = false
    colossus.trigger("fight", z)
    log("waiting for the trigger zone at (%.1f, %.1f), radius %.1f", z.x, z.z, z.r)
    repeat coroutine.yield() until triggered
    colossus.trigger("fight", nil)
    local p = player()
    log("trigger entered at (%.1f, %.1f)", p and p.x or 0, p and p.z or 0)
end

-- ------------------------------------------------------------------ the fight

local function fight(h, brain)
    defeated, died = false, false
    assert(colossus.fight_begin(h) == nil)
    if BRAIN_KIND == "table" then -- the game's script system runs it from now on
        local tbl = require("brain_table")
        tbl.arena = FIGHT.home
        log("brain table: %d modes", colossus.brain(h, tbl))
    end
    local playing
    for _, name in ipairs(FIGHT.music) do
        if pcall(music.play, name, { fade = 0 }) then playing = name break end
    end
    log("music: %s", playing and ("AdpcmSeq_" .. playing) or "none of the battle sequences is loaded here")
    brain:enter_stage(1)
    local t0 = tick
    while not defeated and not died do
        if BRAIN_KIND == "table" then
            brain:watch() -- stages and stabs; the table moves the body
        else
            brain:tick()
        end
        coroutine.yield()
    end
    return { seconds = (tick - t0) / 60, stabs = brain.stabs, stage = brain.stage }
end

-- ------------------------------------------------------------------ the ending

local function ending(h, brain, entry, res, start, hash0)
    pcall(music.stop, 2)
    if BRAIN_KIND == "table" then colossus.brain(h, nil) end -- the host drives the motions from here
    if defeated then
        brain:die()
        local done = play(scene("death", h, 4))
        wait(240)
        while not done() do coroutine.yield() end
    else
        colossus.shake(h, nil)
        colossus.motion(h, "stand", { blend = 8 })
        wait(150)
    end
    colossus.release_player()
    colossus.results {
        title = defeated and (FIGHT.name .. " has fallen") or "You have fallen",
        lines = {
            string.format("Time  %d:%04.1f", math.floor(res.seconds / 60), res.seconds % 60),
            string.format("Weak points struck  %d   Stage  %d of %d", res.stabs, res.stage, #Brain.STAGES),
        },
        timeout = 30,
    }
    repeat coroutine.yield() until not colossus.results_open()
    colossus.fade(true, 0.5)
    wait(40)
    colossus.fight_end(h)
    colossus.restore_player(h)
    colossus.despawn(h)
    while colossus.state(h) ~= "gone" do coroutine.yield() end
    local hash1 = colossus.story_hash()
    log("ended: %s, hash %08x before and %08x after (%s)", defeated and "won" or "lost", hash0, hash1,
        hash0 == hash1 and "same" or "DIFFERS")
    if entry == "save" and cfg.after_fight == "return" then
        end_reminiscence()
        colossus.fade(false, 0.5)
    else
        if entry == "save" then end_reminiscence() end
        colossus.to_title()
        log("back to the title")
    end
end

-- ------------------------------------------------------------------ the entry

local function run(entry)
    wait_for_play()
    colossus.entry_done(FIGHT.id)
    local start = player()
    local hash0 = colossus.story_hash()
    log("entry %s at (%.2f, %.2f, %.2f), hash %08x", entry.entry, start.x, start.y, start.z, hash0)
    if entry.entry == "save" then
        colossus.reminiscence_begin()
        wait(5)
    else
        game.call.setPlayerMaxHp(entry.hp)
        game.call.setPlayerHp(entry.hp)
        game.call.setPlayerMaxGrip(entry.grip)
        game.call.setPlayerGrip(entry.grip)
    end
    colossus.fade(true, 0.5)
    wait(40)
    travel(FIGHT.at.x, FIGHT.at.z)
    travel(FIGHT.start.x, FIGHT.start.z)
    wait(60)
    local h, brain = setup()
    colossus.fade(false, 0.5)
    wait_for_trigger()
    local intro = play(scene("intro", h, 3))
    while not intro() do coroutine.yield() end
    local res = fight(h, brain)
    ending(h, brain, entry.entry, res, start, hash0)
end

colossus.register_fight {
    id = FIGHT.id, name = FIGHT.name, entry = cfg.start_from,
    hp = STATS[cfg.difficulty].hp, grip = STATS[cfg.difficulty].grip,
    info = "One sigil, on its back",
}

colossus.on_defeated(function() defeated = true end)
colossus.on_player_died(function() died = true end)
colossus.on_trigger(function(name) if name == "fight" then triggered = true end end)

mod.on_tick(function()
    tick = tick + 1
    if current == nil then
        local e = colossus.entry()
        if e and e.id == FIGHT.id then
            current = coroutine.create(run)
            local ok, err = coroutine.resume(current, e)
            if not ok then log("FAILED: %s", tostring(err)) current = nil end
        end
        return
    end
    if coroutine.status(current) == "suspended" then
        local ok, err = coroutine.resume(current)
        if not ok then
            log("FAILED: %s", tostring(err))
            current = nil
        end
    else
        current = nil
    end
end)
