-- Twin colossi: two of Dormin's giant forms fought at once, each with its own brain, weak points and life. The fight
-- ends once both have fallen, or the player has. In four parts:
--   entry   the title's Custom Colossi list arms the fight; once in play, the mod takes the player to the arena
--           (a loaded game goes through Reminiscence, so its story is untouched and it ends where it started)
--   setup   both colossi spawned where FIGHT places them, their weak points defined, a brain table each
--   fight   each twin's weak points open one at a time; a twin that falls collapses while the other fights on
--   ending  the results, the player returned, both unloaded
local settings = require("settings")
local BRAIN = require("brain_table")

-- Three weak points by collision group, opened one at a time. Twins are made from the same object, so they share
-- their weak surfaces: at most 3 points can be lit across both, and one a stage keeps each twin free to be at its
-- own stage.
local POINTS = {
    { name = "chest", groups = { 10 } },
    { name = "left thigh", groups = { 1 } },
    { name = "head", groups = { 12, 11, 67, 68, 69 } },
}
local STAGES = { { 1 }, { 2 }, { 3 } }

local cfg = settings.load()
do -- test switches in data/settings.json, not player settings
    local ok, saved = pcall(json.load, "settings.json")
    saved = ok and type(saved) == "table" and saved or {}
    cfg.trace = saved.trace == true
    cfg.stabs_per_point = type(saved.stabs_per_point) == "number" and saved.stabs_per_point or 3
    cfg.gentle = saved.gentle == true -- the twins only stand and walk: no turning, swings or shaking
    cfg.count = type(saved.count) == "number" and saved.count or nil -- fewer twins, for a one-colossus control
    -- The second colossus from an asset group ("mod/name") and its own feet: Dormin beside an imported colossus
    cfg.second_group = type(saved.second_group) == "string" and saved.second_group or nil
    cfg.second_feet = type(saved.second_feet) == "table" and saved.second_feet or nil
    cfg.second_stages = type(saved.second_stages) == "table" and saved.second_stages or nil -- its own point order
end

-- --8<-- [start:fight-table]
local FIGHT = {
    id = "twin_colossi",
    name = "Twin Dormins",
    stage = 221, object = "DORMIN_P", scale = 3, life = 60,
    -- The open field east of the shrine. Each twin stands on the ground where it is placed (the spawn fits its
    -- height) and walks inside its own circle.
    colossi = {
        { name = "west twin", x = 86, z = -228, yaw = 30, r = 30 },
        { name = "east twin", x = 136, z = -236, yaw = -30, r = 30 },
    },
    start = { x = 110, z = -290 },  -- where the player arrives, facing them
    feet = { 2, 4, 6, 8 },          -- the knees and feet: the nodes the body stands on
    music = { "M14B_01", "M12B_01", "M11B_01", "pinch_14" },
}
-- --8<-- [end:fight-table]
-- The title entry's stats; a loaded game keeps its own.
local STATS = { normal = { hp = 100, grip = 100 }, hard = { hp = 70, grip = 80 } }

local tick = 0
local current -- the running fight's coroutine
local twins = {} -- one entry a colossus: { h, name, stages, stage, remaining, stabs, fallen }
local died = false

local logger = log
local function log(fmt, ...)
    logger.info(string.format("[twins] " .. fmt, ...))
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
-- bit 0 once its load has finished.
local function in_play()
    return cell_u32("vschedGameTimeExec") == 1 and cell_u32("__gameMode") & 1 == 0
end

-- In play and at rest: the play loop on and a player standing, alive, for two seconds with no title frame drawn.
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

-- A copy of the brain table with this twin's own arena circle.
local function brain_for(spot)
    local b = {}
    for k, v in pairs(BRAIN) do b[k] = v end
    b.arena = { x = spot.x, z = spot.z, r = spot.r }
    if cfg.gentle then
        b.modes = {
            idle = { motion = "hold", go = { { to = "approach", after = 1.5,
                when = { { "OverDistanceToPlayerWorldXZ", 55 } } } } },
            approach = { motion = "walk", go = { { to = "idle", when = { { "LessDistanceToPlayerWorldXZ", 45 } } },
                { to = "idle", after = 8 } } },
        }
    end
    return b
end

-- ------------------------------------------------------------------ setup

-- --8<-- [start:setup]
local function spawn(spot, k)
    local from = { stage = FIGHT.stage, object = FIGHT.object, feet = FIGHT.feet }
    if k == 2 and cfg.second_group then
        -- An asset group's own GameObject (its one, when `object` is left out)
        from = { group = cfg.second_group, feet = cfg.second_feet or FIGHT.feet }
    end
    local h = assert(colossus.spawn { stage = from.stage, group = from.group, object = from.object, x = spot.x,
        z = spot.z, yaw = spot.yaw, scale = FIGHT.scale, points = #POINTS, life = FIGHT.life, feet = from.feet })
    while true do
        local st, why = colossus.state(h)
        if st == "ready" then break end
        assert(st ~= "failed", spot.name .. ": the spawn failed: " .. tostring(why))
        coroutine.yield()
    end
    return h
end

local function setup()
    twins = {}
    -- One after the other: each spawn loads on the host's own fiber, and the second finds the stage loaded.
    for k, spot in ipairs(FIGHT.colossi) do
        if not cfg.count or k <= cfg.count then
            twins[#twins + 1] = { h = spawn(spot, k), name = spot.name, spot = spot,
                stages = k == 2 and cfg.second_stages or STAGES }
        end
    end
    wait(30)
    local per = FIGHT.life / #POINTS
    for _, t in ipairs(twins) do
        for i, pt in ipairs(POINTS) do
            local n = colossus.weak_define(t.h, i, { groups = pt.groups })
            if t == twins[1] or cfg.second_group then
                log("%s: weak point %d (%s): %d triangles", t.name, i, pt.name, n)
            end
            -- Three full stabs clear a point (16.67 x 0.34 a stab at the default weights; scaled to this life).
            local w = 0.34 * (per / 16.67) * 3 / cfg.stabs_per_point
            colossus.weak_damage(t.h, i, { w, w * 0.1, w * 1.5, w })
        end
        colossus.weak_glow(t.h, cfg.weak_point_glow)
        if cfg.look_at_player then
            colossus.look_at(t.h, "player", { aim_node = 29, turn = 60, up = 30, down = 45 })
        end
        log("%s: handle %d, brain table %d modes", t.name, t.h, colossus.brain(t.h, brain_for(t.spot)))
    end
end
-- --8<-- [end:setup]

-- ------------------------------------------------------------------ the fight

local function open_stage(t, n)
    t.stage = n
    colossus.weak_open(t.h, t.stages[n])
    for _, i in ipairs(t.stages[n]) do t.remaining[i] = colossus.weak_state(t.h, i) end
    log("%s: stage %d, %s open", t.name, n, POINTS[t.stages[n][1]].name)
end

-- --8<-- [start:fight]
local function fight()
    died = false
    for _, t in ipairs(twins) do
        t.remaining, t.stabs, t.fallen = {}, 0, false
        assert(colossus.fight_begin(t.h) == nil) -- one fight: the second shares the first's boss row
        open_stage(t, 1)
    end
    for _, name in ipairs(FIGHT.music) do
        if pcall(music.play, name, { fade = 0 }) then break end
    end
    local t0, standing, focus = tick, #twins, nil
    while standing > 0 and not died do
        for _, t in ipairs(twins) do
            if not t.fallen then
                local cleared = true
                for _, i in ipairs(t.stages[t.stage]) do
                    local rem = colossus.weak_state(t.h, i)
                    if rem < t.remaining[i] - 0.001 then
                        t.stabs = t.stabs + 1
                        log("%s: %s stabbed, %.2f left", t.name, POINTS[i].name, rem)
                    end
                    t.remaining[i] = rem
                    cleared = cleared and rem <= 0.01
                end
                if t.defeated then
                    -- This twin falls; the other fights on.
                    t.fallen = true
                    standing = standing - 1
                    colossus.weak_open(t.h, {})
                    colossus.brain(t.h, nil)
                    colossus.shake(t.h, nil)
                    colossus.collapse(t.h)
                    colossus.camera_shake("PLAYER_ACCUMULATE_ATTACK_CAM_VIB")
                    log("%s has fallen (%d of %d standing)", t.name, standing, #twins)
                elseif cleared and t.stage < #t.stages then
                    open_stage(t, t.stage + 1)
                end
            end
        end
        local now = colossus.focus()
        if cfg.trace and now ~= focus then log("focus: handle %s", tostring(now)) end
        focus = now
        coroutine.yield()
    end
    local stabs = 0
    for _, t in ipairs(twins) do stabs = stabs + t.stabs end
    return { seconds = (tick - t0) / 60, stabs = stabs, felled = #twins - standing }
end
-- --8<-- [end:fight]

-- ------------------------------------------------------------------ the ending

-- --8<-- [start:ending]
local function ending(entry, res, start, hash0)
    pcall(music.stop, 2)
    for _, t in ipairs(twins) do
        if not t.fallen then
            colossus.brain(t.h, nil)
            colossus.shake(t.h, nil)
            colossus.motion(t.h, "stand", { blend = 8 })
        end
    end
    wait(died and 150 or 240)
    colossus.release_player()
    colossus.results {
        title = died and "You have fallen" or "The twins have fallen",
        lines = {
            string.format("Time  %d:%04.1f", math.floor(res.seconds / 60), res.seconds % 60),
            string.format("Colossi felled  %d of %d", res.felled, #twins),
            string.format("Weak points struck  %d", res.stabs),
        },
        timeout = 30,
    }
    repeat coroutine.yield() until not colossus.results_open()
    colossus.fade(true, 0.5)
    wait(40)
    for _, t in ipairs(twins) do colossus.fight_end(t.h) end
    colossus.restore_player(twins[1].h) -- where the fight began
    for _, t in ipairs(twins) do colossus.despawn(t.h) end
    for _, t in ipairs(twins) do
        while colossus.state(t.h) ~= "gone" do coroutine.yield() end
    end
    local hash1 = colossus.story_hash()
    log("ended: %s, %d of %d felled, hash %08x before and %08x after (%s)", died and "lost" or "won", res.felled,
        #twins, hash0, hash1, hash0 == hash1 and "same" or "DIFFERS")
    if entry == "save" and cfg.after_fight == "return" then
        end_reminiscence()
        colossus.fade(false, 0.5)
        local p = player()
        log("returned to (%.2f, %.2f, %.2f), started at (%.2f, %.2f, %.2f): %.3f apart", p.x, p.y, p.z,
            start.x, start.y, start.z, math.sqrt((p.x - start.x) ^ 2 + (p.y - start.y) ^ 2 + (p.z - start.z) ^ 2))
    else
        if entry == "save" then end_reminiscence() end
        colossus.to_title()
        log("back to the title")
    end
end
-- --8<-- [end:ending]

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
    -- The ground under both spots streams in before the spawns sample it.
    for _, spot in ipairs(FIGHT.colossi) do travel(spot.x, spot.z) end
    travel(FIGHT.start.x, FIGHT.start.z)
    wait(60)
    setup()
    colossus.fade(false, 0.5)
    local res = fight()
    ending(entry.entry, res, start, hash0)
end

-- --8<-- [start:register]
colossus.register_fight {
    id = FIGHT.id, name = FIGHT.name, entry = cfg.start_from,
    hp = STATS[cfg.difficulty].hp, grip = STATS[cfg.difficulty].grip,
    info = "Two at once, three weak points each",
}

-- Each event names its colossus; the fight ends once every twin has fallen.
colossus.on_defeated(function(h)
    for _, t in ipairs(twins) do
        if t.h == h then t.defeated = true end
    end
end)
colossus.on_player_died(function() died = true end)
-- --8<-- [end:register]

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
