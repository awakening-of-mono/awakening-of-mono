-- dip_fox: an original colossus written as a model by tools/make_dip_fox_gltf.py and imported into Dormin's files
-- by make_mod.py (groups/dip_fox, built from the player's own game files), fought in four parts:
--   entry   the title's Custom Colossi list arms the fight; once in play, the mod takes the player to the arena
--           (a loaded game goes through Reminiscence, so its story is untouched and it ends where it started)
--   setup   the colossus spawned with the stage that holds the game textures it draws, its weak points defined,
--           its tail handed to the worm IK (tail.lua), the music on
--   fight   the brain (brain.lua) ticks until the colossus or the player falls
--   ending  the collapse, the results, the player returned
local settings = require("settings")
local Brain = require("brain")
local Tail = require("tail")

local cfg = settings.load()
do -- test switches in data/settings.json, not player settings
    local ok, saved = pcall(json.load, "settings.json")
    cfg.trace = ok and type(saved) == "table" and saved.trace == true
    cfg.show_surfaces = ok and type(saved) == "table" and saved.show_surfaces == true
    if ok and type(saved) == "table" and type(saved.music) == "boolean" then cfg.music = saved.music end
    -- a test aid: a headless pilot also walks to both sigils and stabs while the head is still stuck
    if ok and type(saved) == "table" and type(saved.test_stuck_seconds) == "number" then
        cfg.stuck_seconds = saved.test_stuck_seconds
    end
end

local FIGHT = {
    id = "dip_fox",
    name = "Dip Fox",
    -- groups/dip_fox: the model in DORMIN_P's files, renamed DIPFOX. Model units, spawned at 3x.
    group = "dip_fox", object = "DIPFOX_P", scale = 3, life = 80,
    -- The open field east of the shrine, on its flattest stretch: the ground within 16 of (110, -230) spans 0.8.
    at = { x = 110, z = -230 },
    start = { x = 110, z = -300 },  -- where the player arrives, facing it
    sole = 8.0, clearance = 0.4,    -- the root 8 model units above the spike tips standing
    -- The stone, the sigils and the eyes are the game's own textures (sz_iwa_k5, weak_point_icon_01, boss_eye_a)
    -- and the fur shells sz_fur_a1: all held by Valus's stage, loaded with the colossus.
    texture_stages = { 217 },
    music = { "M14B_01", "M12B_01", "M11B_01", "pinch_14" },
}
-- The title entry's stats; a loaded game keeps its own.
local STATS = { normal = { hp = 100, grip = 100 }, hard = { hp = 70, grip = 80 } }

local logger = log
-- trace: every node's place as the game poses it (body-local, model units), every 2 s while the tail is held still,
-- for tools/check_climb.py --places (the motion alone is not the shape: the lean and the tail's lay and IK turn it).
local places_ticks = 0
local function places_line(h, tail)
    places_ticks = places_ticks + 1
    if places_ticks % 60 ~= 1 or places_ticks > 600 then return end
    local rx, ry, rz, yaw = colossus.position(h)
    local c, s = math.cos(math.rad(yaw)), math.sin(math.rad(yaw))
    local out, i = {}, 0
    while true do
        local ok, x, y, z = pcall(colossus.pose_node, h, i)
        if not ok or x == nil then break end
        local dx, dy, dz = x - rx, y - ry, z - rz
        out[#out + 1] = string.format("%.4f,%.4f,%.4f", (c * dx - s * dz) / FIGHT.scale, dy / FIGHT.scale,
            (s * dx + c * dz) / FIGHT.scale)
        i = i + 1
    end
    logger.info(string.format("[dipfox] PLACES reach %.2f nodes %d: %s", math.deg(tail.reach or 0), i, table.concat(out, ";")))
end

local tick = 0
local damage = 0 -- the player's damage taken in the running fight
local current -- the running fight's coroutine
local defeated, died = false, false


local function log(fmt, ...)
    logger.info(string.format("[dipfox] " .. fmt, ...))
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

-- The game's play loop is running: st_gameflow turns the game clock on (vschedGameTimeExec) and clears game mode
-- bit 0 once its load has finished. The title's attract scene and the load screens have a standing player too.
local function in_play()
    return cell_u32("vschedGameTimeExec") == 1 and cell_u32("__gameMode") & 1 == 0
end

-- In play and at rest: the play loop on and a player standing, alive, for two seconds with no title frame drawn.
local function wait_for_play()
    local steady, frames, waited = 0, -1, 0
    while steady < 120 do
        local p = player()
        local _, _, now = colossus.results_open()
        steady = (in_play() and p and p.mode == "DEFAULT" and p.hp > 0 and now == frames) and steady + 1 or 0
        frames = now
        waited = waited + 1
        if cfg.trace and waited % 600 == 0 then
            log("waiting for play: %s", p and string.format("mode %s hp %.1f at (%.1f, %.1f, %.1f)", p.mode, p.hp, p.x,
                p.y, p.z) or "no player")
        end
        coroutine.yield()
    end
end

-- Reminiscence's end: st_gameflow takes state 5 on its next pass (time_attack_end, the checkpoint load and its
-- restart), and only then is the play loop the restarted one.
local function end_reminiscence()
    colossus.reminiscence_end()
    for _ = 1, 3600 do
        if cell_u32("gameflowState") ~= 5 then break end
        coroutine.yield()
    end
    wait_for_play()
end

-- Holds the player above (x, z) until the terrain there has streamed in, then stands them on it.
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

-- ------------------------------------------------------------------ setup

local function setup()
    local h = assert(colossus.spawn { group = FIGHT.group, object = FIGHT.object, x = FIGHT.at.x, z = FIGHT.at.z,
        scale = FIGHT.scale, points = #Brain.POINTS, life = FIGHT.life, feet = Brain.FEET, sole = FIGHT.sole,
        clearance = FIGHT.clearance, texture_stages = FIGHT.texture_stages })
    while true do
        local st, why = colossus.state(h)
        if st == "ready" then break end
        assert(st ~= "failed", "the spawn failed: " .. tostring(why))
        coroutine.yield()
    end
    wait(30)
    -- --8<-- [start:setup]
    if cfg.show_surfaces then log("surface overlay: %s", tostring(dev.show_surfaces(true))) end
    -- The weak points are the sigils: the triangles the import tagged from each sigil material's aom_weak_point.
    local per = FIGHT.life / #Brain.POINTS
    for i, pt in ipairs(Brain.POINTS) do
        local n = colossus.weak_define(h, i, { part = pt.part })
        log("weak point %d (%s): %d triangles", i, pt.name, n)
        local w = 0.34 * (per / 16.67)
        colossus.weak_damage(h, i, { w, w * 0.1, w * 1.5, w })
        colossus.weak_texture(h, i, "weak_point_icon_01")
    end
    colossus.weak_glow(h, cfg.weak_point_glow)
    -- The eyes: Valus's calm cyan; angry from the crouch to the slam, and when struck.
    colossus.eye(h, "calm", { texture = "boss_eye_a", hold = 4 })
    -- The tail: a worm chain on top of the motion, every pose.
    local tail = Tail.new(h, { nodes = Brain.TAIL, radius = Brain.TAIL_RADIUS, scale = FIGHT.scale })
    local brain, lean_failed
    colossus.on_pose(h, function()
        if brain then
            local ok, err = pcall(brain.pose_lean, brain)
            if not ok and not lean_failed then
                lean_failed = true
                log("lean: %s", tostring(err))
            end
        end
        local ok, err = pcall(tail.pose, tail)
        if not ok and not tail.failed then
            tail.failed = true
            log("tail IK: %s", tostring(err))
        end
        if cfg.trace and tail.settle then places_line(h, tail) end
    end)
    -- --8<-- [end:setup]
    brain = Brain.new(h, { scale = FIGHT.scale, difficulty = cfg.difficulty, clearance = FIGHT.clearance,
        shake_strength = cfg.shake_strength, stuck_seconds = cfg.stuck_seconds, log = log, trace = cfg.trace,
        home = { x = FIGHT.at.x, z = FIGHT.at.z, r = 60 }, tail = tail, damage = function() return damage end })
    brain:setup()
    return h, brain
end

-- ------------------------------------------------------------------ the fight

local function fight(h, brain)
    defeated, died = false, false
    assert(colossus.fight_begin(h) == nil)
    local playing
    for _, name in ipairs(cfg.music == false and {} or FIGHT.music) do
        if pcall(music.play, name, { fade = 0 }) then playing = name break end
    end
    log("music: %s", playing and ("AdpcmSeq_" .. playing) or "none of the battle sequences is loaded here")
    brain:enter_stage(1)
    brain:set("idle", "stand")
    damage = 0
    -- Damage taken: the life the game's damage path takes (addPlayerHp below 0, as the accessories scale it), not
    -- the life bar's drops, which anything that sets the life would move. A lethal blow or fall sets the life to 0
    -- instead: it took what was left.
    local watch = hook.observe("addPlayerHp", function(calls)
        local ratio = game.call.gStatGetPlayerAccessoriesDamgeRaitoToPlayer()
        for _, c in ipairs(calls) do
            if c.delta < 0 then damage = damage - c.delta * ratio end
        end
    end, 64)
    local kill = hook.add("setPlayerHp", function(args)
        if args.hp <= 0 then damage = damage + math.max(0, game.call.getPlayerHp()) end
    end)
    local t0 = tick
    while not defeated and not died do
        brain:tick()
        coroutine.yield()
    end
    hook.remove(watch)
    hook.remove(kill)
    return { seconds = (tick - t0) / 60, damage = damage, stabs = brain.stabs, stage = brain.stage }
end

-- ------------------------------------------------------------------ the ending

local function play_cutscene(spec)
    local over = false
    spec.on_end = function() over = true end
    cutscene.play(spec)
    while not over do coroutine.yield() end
end

-- The death: the music out; the fall (the model's "death" motion, in Dormin's whistle slot) under a slow camera
-- along its flank, then lying still ("dead", in squat_whistle); then the game's death scene (the tendrils from the
-- body, P_DOWN, Wander's collapse) and black. Not skippable, as the game's is not. Both motions play as host loops
-- at the brain's rate (real time); the fall is left a step before it would wrap.
local function death_scene(h)
    local function motion_line(when)
        local name, frame, frames = colossus.motion_state(h)
        log("death: %s, motion %s frame %.1f of %d", when, name, frame, frames)
    end
    play_cutscene {
        name = "dipfox_death", skippable = false,
        { music = false, time = 2, parallel = true },
        { colossus = h, motion = "whistle", rate = Brain.RATE, blend = 6 },
        { camera = { keys = {
            { t = 0, at = "camera", look = "camera" },
            { t = 5, at = { colossus = h, at = { -16, 4, 2 } }, look = { colossus = h, node = 9 } },
        } }, parallel = true },
        { wait = 1.5 },
        { call = function() motion_line("falling") end },
        { wait = Brain.DEATH_SECONDS - 1.6 },
        { colossus = h, motion = "squat_whistle", rate = Brain.RATE, blend = 4 },
        { wait = 1.0 },
        { call = function() motion_line("lying") end },
        { wait = 1.9 },
        { camera = "game", blend = 1 },
        { death = h },
        { fade = "out", time = 1.5 },
    }
end

local function ending(h, brain, entry, res, start, hash0)
    if defeated then
        -- The death scene ends on black: the fight is closed and the player restored before the results show.
        brain:die()
        death_scene(h)
        colossus.fight_end(h)
        colossus.restore_player(h)
        colossus.despawn(h)
        while colossus.state(h) ~= "gone" do coroutine.yield() end
        colossus.fade(false, 1)
        wait(60)
    else
        pcall(music.stop, 2)
        colossus.shake(h, nil)
        colossus.motion(h, "stand", { blend = 8 })
        wait(150)
    end
    colossus.release_player()
    colossus.results {
        title = defeated and "The Dip Fox has fallen" or "You have fallen",
        lines = {
            string.format("Time  %d:%04.1f", math.floor(res.seconds / 60), res.seconds % 60),
            string.format("Damage taken  %.0f", res.damage),
            string.format("Weak points struck  %d   Stage  %d of %d", res.stabs, res.stage, #Brain.STAGES),
        },
        timeout = 30,
    }
    repeat coroutine.yield() until not colossus.results_open()
    colossus.fade(true, 0.5)
    wait(40)
    if not defeated then
        colossus.fight_end(h)
        colossus.restore_player(h)
        colossus.despawn(h)
        while colossus.state(h) ~= "gone" do coroutine.yield() end
    end
    local hash1 = colossus.story_hash()
    log("ended: %s, hash %08x before and %08x after (%s)", defeated and "won" or "lost", hash0, hash1,
        hash0 == hash1 and "same" or "DIFFERS")
    if entry == "save" and cfg.after_fight == "return" then
        -- Reminiscence's end: its restart puts the player back at the checkpoint the entry stored.
        end_reminiscence()
        colossus.fade(false, 0.5)
        local p = player()
        log("returned to (%.2f, %.2f, %.2f), started at (%.2f, %.2f, %.2f): %.3f apart, hash %08x", p.x, p.y, p.z,
            start.x, start.y, start.z, math.sqrt((p.x - start.x) ^ 2 + (p.y - start.y) ^ 2 + (p.z - start.z) ^ 2),
            colossus.story_hash())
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
    log("entry %s at (%.2f, %.2f, %.2f), hash %08x, hp %.1f grip %.1f", entry.entry, start.x, start.y, start.z,
        hash0, start.hp, start.grip)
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
    travel(FIGHT.at.x, FIGHT.at.z)  -- the arena's ground streams in before the spawn samples it
    travel(FIGHT.start.x, FIGHT.start.z)
    wait(60)
    local h, brain = setup()
    colossus.fade(false, 0.5)
    local res = fight(h, brain)
    ending(h, brain, entry.entry, res, start, hash0)
end

colossus.register_fight {
    id = FIGHT.id, name = FIGHT.name, entry = cfg.start_from,
    hp = STATS[cfg.difficulty].hp, grip = STATS[cfg.difficulty].grip,
    info = "Dodge its leap, then climb its tail while its head is stuck",
}

colossus.on_defeated(function() defeated = true end)
colossus.on_player_died(function() died = true end)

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
