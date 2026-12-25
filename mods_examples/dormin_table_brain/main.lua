-- Dormin, giant form, with a brain written as data: dormin_fight's fight, where Dormin's behaviour is the table in
-- brain_table.lua, run by the game's own script data system (colossus.brain). This file keeps what is not behaviour:
--   entry   the title's Custom Colossi list arms the fight; once in play, the mod takes the player to the arena
--   setup   the colossus spawned, its weak points defined, its brain table loaded
--   fight   the weak points open in stages; the table brain drives Dormin until it or the player falls
--   ending  the collapse, the results, the player returned
local settings = require("settings")
local BRAIN = require("brain_table")

-- Six weak points by collision group (one skeleton node each), opened two at a time.
local POINTS = {
    { name = "chest", groups = { 10 } },
    { name = "head", groups = { 12, 11, 67, 68, 69 } },
    { name = "left arm", groups = { 14, 15 } },
    { name = "right arm", groups = { 31, 32 } },
    { name = "left thigh", groups = { 1 } },
    { name = "right thigh", groups = { 5 } },
}
local STAGES = { { 1, 2 }, { 3, 4 }, { 5, 6 } }

local cfg = settings.load()
do -- a test switch in data/settings.json, not a player setting
    local ok, saved = pcall(json.load, "settings.json")
    cfg.trace = ok and type(saved) == "table" and saved.trace == true
end

-- --8<-- [start:fight-table]
local FIGHT = {
    id = "dormin_table",
    name = "Dormin, table brain",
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
    logger.info(string.format("[dormin-table] " .. fmt, ...))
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

-- ------------------------------------------------------------------ setup

-- --8<-- [start:setup]
local function setup()
    local h = assert(colossus.spawn { stage = FIGHT.stage, object = FIGHT.object, x = FIGHT.at.x, z = FIGHT.at.z,
        scale = FIGHT.scale, points = #POINTS, life = FIGHT.life, feet = FIGHT.feet })
    while true do
        local st, why = colossus.state(h)
        if st == "ready" then break end
        assert(st ~= "failed", "the spawn failed: " .. tostring(why))
        coroutine.yield()
    end
    wait(30)
    local per = FIGHT.life / #POINTS
    for i, pt in ipairs(POINTS) do
        local n = colossus.weak_define(h, i, { groups = pt.groups })
        log("weak point %d (%s): %d triangles", i, pt.name, n)
        local w = 0.34 * (per / 16.67)
        colossus.weak_damage(h, i, { w, w * 0.1, w * 1.5, w })
    end
    colossus.weak_glow(h, cfg.weak_point_glow)
    -- The head's rig and limits: the game's own gaze IK (colossus.look_at). Dormin's head bone points up the neck, so
    -- the gaze is measured from the left eye (node 29), held on the face's front. Where it looks is each mode's
    -- `look` in the brain table; with the setting off the head stays at rest.
    colossus.look_at(h, cfg.look_at_player and "player" or nil, { aim_node = 29, turn = 60, up = 30, down = 45 })
    log("brain table: %d modes", colossus.brain(h, BRAIN))
    return h
end
-- --8<-- [end:setup]

-- ------------------------------------------------------------------ the fight

-- --8<-- [start:fight]
local function fight(h)
    defeated, died = false, false
    assert(colossus.fight_begin(h) == nil)
    local playing
    for _, name in ipairs(FIGHT.music) do
        if pcall(music.play, name, { fade = 0 }) then playing = name break end
    end
    log("music: %s", playing and ("AdpcmSeq_" .. playing) or "none of the battle sequences is loaded here")
    local stage, stabs, remaining, mode = 1, 0, {}, nil
    local look_at_tick = -1
    local function open(n)
        colossus.weak_open(h, STAGES[n])
        for _, i in ipairs(STAGES[n]) do remaining[i] = colossus.weak_state(h, i) end
        log("stage %d: %s and %s open", n, POINTS[STAGES[n][1]].name, POINTS[STAGES[n][2]].name)
    end
    open(1)
    local t0 = tick
    while not defeated and not died do
        local cleared = true
        for _, i in ipairs(STAGES[stage]) do
            local rem = colossus.weak_state(h, i)
            if rem < remaining[i] - 0.001 then
                stabs = stabs + 1
                log("%s stabbed: %.2f left", POINTS[i].name, rem)
            end
            remaining[i] = rem
            cleared = cleared and rem <= 0.01
        end
        if cleared and stage < #STAGES then
            stage = stage + 1
            open(stage)
        end
        local now = colossus.brain_state(h)
        if cfg.trace and now ~= mode then
            log("mode %s", tostring(now))
            look_at_tick = tick + 45
        end
        if cfg.trace and tick == look_at_tick then
            local ls = colossus.look_state(h)
            log("look in %s: exec %s, on target %s, turn %.1f pitch %.1f, face %.1f degrees off its target",
                tostring(now), tostring(ls.exec), tostring(ls.executed), ls.turn, ls.pitch, ls.error)
        end
        mode = now
        coroutine.yield()
    end
    return { seconds = (tick - t0) / 60, stabs = stabs, stage = stage }
end
-- --8<-- [end:fight]

-- ------------------------------------------------------------------ the ending

-- --8<-- [start:ending]
local function ending(h, entry, res, start, hash0)
    pcall(music.stop, 2)
    colossus.brain(h, nil) -- the host drives the motions from here
    colossus.shake(h, nil)
    if defeated then
        colossus.collapse(h)
        colossus.camera_shake("PLAYER_ACCUMULATE_ATTACK_CAM_VIB")
        wait(240)
    else
        colossus.motion(h, "stand", { blend = 8 })
        wait(150)
    end
    colossus.release_player()
    colossus.results {
        title = defeated and "Dormin has fallen" or "You have fallen",
        lines = {
            string.format("Time  %d:%04.1f", math.floor(res.seconds / 60), res.seconds % 60),
            string.format("Weak points struck  %d   Stage  %d of %d", res.stabs, res.stage, #STAGES),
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
    local h = setup()
    colossus.fade(false, 0.5)
    local res = fight(h)
    ending(h, entry.entry, res, start, hash0)
end
-- --8<-- [end:run]

-- --8<-- [start:register]
colossus.register_fight {
    id = FIGHT.id, name = FIGHT.name, entry = cfg.start_from,
    hp = STATS[cfg.difficulty].hp, grip = STATS[cfg.difficulty].grip,
    info = "A brain written as data",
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
