-- Dormin, giant form: the reference colossus mod. A fight in four parts, each a function below:
--   entry   the title's Custom Colossi list arms the fight; once in play, the mod takes the player to the arena
--           (a loaded game goes through Reminiscence, so its story is untouched and it ends where it started)
--   setup   the colossus spawned, its weak points defined, its motions measured, the music on
--   fight   the brain (brain.lua) ticks until Dormin or the player falls
--   ending  the collapse, the results, the player returned
-- With the cutscenes setting on (cutscene.play): an intro once Dormin stands, a roar when the first weak point is
-- used up, and the game's own death scene (its tendrils and Wander's collapse) in place of the plain collapse.
local settings = require("settings")
local Brain = require("brain")

local cfg = settings.load()
do -- a test switch in data/settings.json, not a player setting
    local ok, saved = pcall(json.load, "settings.json")
    cfg.trace = ok and type(saved) == "table" and saved.trace == true
end

-- --8<-- [start:fight-table]
local FIGHT = {
    id = "dormin_giant",
    name = "Dormin, giant form",
    stage = 221, object = "DORMIN_P", scale = 3, life = 120,
    -- The open field east of the shrine, on its flattest stretch: the ground within 16 of (110, -230) spans 0.8.
    at = { x = 110, z = -230 },
    start = { x = 110, z = -290 },  -- where the player arrives, facing it
    feet = { 2, 4, 6, 8 },          -- the knees and feet: the nodes the body stands on
    -- Battle music: the colossus tracks are resident sequences named by their files (M14B "Counterattack",
    -- M12B "The Opened Way", M11B "Revived Power"); the first one loaded plays.
    music = { "M14B_01", "M12B_01", "M11B_01", "pinch_14" },
}
-- --8<-- [end:fight-table]
-- The title entry's stats; a loaded game keeps its own.
local STATS = { normal = { hp = 100, grip = 100 }, hard = { hp = 70, grip = 80 } }

local tick = 0
local current -- the running fight's coroutine
local defeated, died = false, false

local logger = log
local function log(fmt, ...)
    logger.info(string.format("[dormin] " .. fmt, ...))
end

-- --8<-- [start:helpers]
local function wait(n)
    for _ = 1, n do coroutine.yield() end
end
-- --8<-- [end:helpers]

local function player()
    local ok, x, y, z, yaw, hp, grip, mode = pcall(colossus.player)
    if not ok then return nil end
    return { x = x, y = y, z = z, yaw = yaw, hp = hp, grip = grip, mode = mode }
end

-- --8<-- [start:in-play]
local function cell_u32(name)
    return mem.read_u32(mem.cell_info(name).address)
end
-- --8<-- [end:in-play]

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

-- ------------------------------------------------------------------ cutscenes

-- --8<-- [start:cutscenes]
-- Plays a cutscene and waits for its end; true when the player skipped it.
local function play_cutscene(spec)
    local over, skipped = false, false
    spec.on_end = function(was_skipped) over, skipped = true, was_skipped end
    cutscene.play(spec)
    while not over do coroutine.yield() end
    return skipped
end

-- The intro: from the game camera to beside the player, looking up at Dormin's head (node 12), then round to its
-- face as it roars; the name on screen; back to the game camera. Start skips it.
local function intro(h)
    local skipped = play_cutscene {
        name = "dormin_intro",
        { camera = { keys = {
            { t = 0, at = "camera", look = "camera" },
            { t = 3, at = { player = true, offset = { 0, 3, -6 } }, look = { colossus = h, node = 12 } },
            { t = 7, at = { colossus = h, at = { 3, 3, 14 } }, look = { colossus = h, node = 12 } },
        } }, parallel = true },
        { wait = 3 },
        { colossus = h, motion = "whistle", loop = false, blend = 8, parallel = true },
        { text = FIGHT.name, time = 4 },
        { camera = "game", blend = 1.5 },
    }
    log("intro %s", skipped and "skipped" or "played")
end

-- The first weak point used up: a short roar, the camera on the head. The player keeps control (they are on the
-- body), so the hold is off; the bars and the camera are the cutscene's.
local function roar(h)
    cutscene.play {
        name = "dormin_roar", hold_player = false, hud = true,
        { colossus = h, motion = "whistle", loop = false, blend = 8 },
        { camera = { keys = {
            { t = 0, at = "camera", look = "camera" },
            { t = 1.5, at = { colossus = h, at = { -4, 4, 12 } }, look = { colossus = h, node = 12 } },
        } } },
        { wait = 1.5 },
        { camera = "game", blend = 1 },
    }
end

-- The death: the music out, the collapse under a slow camera, then the game's death scene (the tendrils from the
-- body, P_DOWN, Wander's collapse) and black. Not skippable, as the game's is not.
local function death_scene(h)
    play_cutscene {
        name = "dormin_death", skippable = false,
        { music = false, time = 2 },
        { colossus = h, collapse = true },
        { camera = { keys = {
            { t = 0, at = "camera", look = "camera" },
            { t = 5, at = { colossus = h, at = { -6, 2, 10 } }, look = { colossus = h, node = 10 } },
        } }, parallel = true },
        { wait = 5 },
        { camera = "game", blend = 1 },
        { death = h },
        { fade = "out", time = 1.5 },
    }
end
-- --8<-- [end:cutscenes]

-- ------------------------------------------------------------------ setup

-- --8<-- [start:setup]
local function setup()
    local h = assert(colossus.spawn { stage = FIGHT.stage, object = FIGHT.object, x = FIGHT.at.x, z = FIGHT.at.z,
        scale = FIGHT.scale, points = #Brain.POINTS, life = FIGHT.life, feet = FIGHT.feet })
    while true do
        local st, why = colossus.state(h)
        if st == "ready" then break end
        assert(st ~= "failed", "the spawn failed: " .. tostring(why))
        coroutine.yield()
    end
    wait(30)
    local per = FIGHT.life / #Brain.POINTS
    for i, pt in ipairs(Brain.POINTS) do
        local n = colossus.weak_define(h, i, { groups = pt.groups })
        log("weak point %d (%s): %d triangles", i, pt.name, n)
        -- Three full stabs clear a point (16.67 x 0.34 a stab at the default weights; scaled to this life).
        local w = 0.34 * (per / 16.67)
        colossus.weak_damage(h, i, { w, w * 0.1, w * 1.5, w })
    end
    colossus.weak_glow(h, cfg.weak_point_glow)
    -- --8<-- [start:look]
    -- The head follows the player as the colossi's do: the game's own gaze IK (colossus.look_at). Dormin's head bone
    -- points up the neck, so the gaze is measured from the left eye (node 29), held on the face's front.
    if cfg.look_at_player then
        colossus.look_at(h, "player", { aim_node = 29, turn = 60, up = 30, down = 45 })
    end
    -- --8<-- [end:look]
    local brain = Brain.new(h, { scale = FIGHT.scale, difficulty = cfg.difficulty,
        shake_strength = cfg.shake_strength, log = log, home = { x = FIGHT.at.x, z = FIGHT.at.z, r = 45 },
        trace = cfg.trace })
    local roared = false
    brain.on_point_cleared = function(_, name)
        log("%s used up", name)
        if cfg.cutscenes and not roared and not cutscene.active() then
            roared = true
            roar(h)
        end
    end
    brain:measure(wait)
    return h, brain
end
-- --8<-- [end:setup]

-- ------------------------------------------------------------------ the fight

-- --8<-- [start:fight]
local function fight(h, brain)
    defeated, died = false, false
    assert(colossus.fight_begin(h) == nil)
    local playing
    for _, name in ipairs(FIGHT.music) do
        if pcall(music.play, name, { fade = 0 }) then playing = name break end
    end
    log("music: %s", playing and ("AdpcmSeq_" .. playing) or "none of the battle sequences is loaded here")
    brain:enter_stage(1)
    brain:set("idle", "stand")
    -- Damage taken: the life the game's damage path takes (addPlayerHp below 0, as the accessories scale it), not
    -- the life bar's drops, which anything that sets the life would move. A lethal blow or fall sets the life to 0
    -- instead: it took what was left.
    local damage = 0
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
-- --8<-- [end:fight]

-- ------------------------------------------------------------------ the ending

-- --8<-- [start:ending]
local function ending(h, brain, entry, res, start, hash0)
    local scene = defeated and cfg.cutscenes
    if scene then
        -- The death scene ends on black: the fight is closed and the player restored before the results show.
        colossus.shake(h, nil)
        brain.state = "dead"
        death_scene(h)
        colossus.fight_end(h)
        colossus.restore_player(h)
        colossus.despawn(h)
        while colossus.state(h) ~= "gone" do coroutine.yield() end
        colossus.fade(false, 1)
        wait(60)
    end
    pcall(music.stop, 2)
    if scene then
        -- the collapse is the scene's
    elseif defeated then
        brain:die()
        wait(240)
    else
        colossus.shake(h, nil)
        colossus.motion(h, "stand", { blend = 8 })
        wait(150)
    end
    colossus.release_player()
    colossus.results {
        title = defeated and "Dormin has fallen" or "You have fallen",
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
    if not scene then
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
-- --8<-- [end:ending]

-- ------------------------------------------------------------------ the entry

-- --8<-- [start:run]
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
    if cfg.cutscenes then
        wait(30)
        intro(h)
    end
    local res = fight(h, brain)
    ending(h, brain, entry.entry, res, start, hash0)
end
-- --8<-- [end:run]

-- --8<-- [start:register]
colossus.register_fight {
    id = FIGHT.id, name = FIGHT.name, entry = cfg.start_from,
    hp = STATS[cfg.difficulty].hp, grip = STATS[cfg.difficulty].grip,
    info = "Three stages, six weak points",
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
-- --8<-- [end:register]
