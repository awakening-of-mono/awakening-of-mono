-- Dormin at the stone steps: an arena with a piece made outside the game (a stepped stone platform with a climbable
-- wall, imported from glTF) on a floor of the game's own stone blocks, and dormin_table_brain's fight inside it.
--   entry   the title's Custom Colossi list arms the fight; once in play, the mod takes the player to the arena
--   arena   arena.enter places the pieces, the game's own layout code creates them
--   fight   Dormin spawns on the arena's floor; the table brain drives it until it or the player falls
--   ending  the collapse, the results, the arena taken down, the player returned
local settings = require("settings")
local BRAIN = require("brain_table")

-- --8<-- [start:arena]
-- STONE_STEPS is this mod's own piece: tools/make_arena_gltf.py's stepped platform, imported with
-- tools/import_gltf.py --arena into groups/steps (mod.json "groups"). It stands on a floor of the game's own carved
-- blocks (stage 386), laid as arena_ruins lays them. Stage 221 holds Dormin. Places are arena-local; the floor's top
-- is at 0.
local ARENA = {
    stages = { 221, 386 },
    groups = { "steps" },
    start = { x = -60, y = 4.8 + 0.5, z = 45, yaw = 0 },  -- on the platform's top
    pieces = {
        { object = "STONE_STEPS", x = -60, z = 50 },
    },
}
local SIZE = 6
local WIDE, DEEP, TOP = 3.5 * SIZE, 3.25 * SIZE, 0.75 * SIZE  -- the block's width and depth, its top above its middle
for i = -5, 5 do
    for j = -3, 6 do
        ARENA.pieces[#ARENA.pieces + 1] = { object = "SANCTUARY_BLOCK", part = "sanctuary_blockA",
            x = i * WIDE, y = -TOP, z = j * DEEP, scale = SIZE }
    end
end
-- --8<-- [end:arena]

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

local FIGHT = {
    id = "arena_steps",
    name = "Dormin at the stone steps",
    object = "DORMIN_P", scale = 3, life = 120,
    at = { x = 45, z = 60 },  -- arena-local, on the floor beside the platform
    feet = { 2, 4, 6, 8 },
    music = { "M14B_01", "M12B_01", "M11B_01", "pinch_14" },
}
local STATS = { normal = { hp = 100, grip = 100 }, hard = { hp = 70, grip = 80 } }

local tick = 0
local current
local defeated, died = false, false

local logger = log
local function log(fmt, ...)
    logger.info(string.format("[arena-steps] " .. fmt, ...))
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
local function in_play()
    return cell_u32("vschedGameTimeExec") == 1 and cell_u32("__gameMode") & 1 == 0
end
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

-- ------------------------------------------------------------------ the arena

-- --8<-- [start:enter]
local function enter_arena()
    local ok, err = arena.enter(ARENA)
    assert(ok, err)
    local st, why
    repeat
        coroutine.yield()
        st, why = arena.state()
    until st ~= "entering"
    assert(st == "ready", "the arena did not stand: " .. tostring(why))
    local info = arena.info()
    log("arena standing at (%.0f, %.0f, %.0f): %d of %d pieces", info.x, info.y, info.z, info.placed, info.pieces)
    wait(30)
    local a = arena.player()
    log("player at (%.2f, %.2f, %.2f), mode %s, on piece %d (%.2f above it)", a.x, a.y, a.z, a.mode, a.ground, a.gap)
end
-- --8<-- [end:enter]

-- ------------------------------------------------------------------ setup

-- --8<-- [start:setup]
local function setup()
    local x, _, z = arena.to_world(FIGHT.at.x, 0, FIGHT.at.z)
    local h = assert(colossus.spawn { stage = 221, object = FIGHT.object, x = x, z = z, scale = FIGHT.scale,
        points = #POINTS, life = FIGHT.life, feet = FIGHT.feet, grid = 40 })
    while true do
        local st, why = colossus.state(h)
        if st == "ready" then break end
        assert(st ~= "failed", "the spawn failed: " .. tostring(why))
        coroutine.yield()
    end
    wait(30)
    local per = FIGHT.life / #POINTS
    for i, pt in ipairs(POINTS) do
        colossus.weak_define(h, i, { groups = pt.groups })
        local w = 0.34 * (per / 16.67)
        colossus.weak_damage(h, i, { w, w * 0.1, w * 1.5, w })
    end
    colossus.weak_glow(h, cfg.weak_point_glow)
    -- Dormin walks inside the arena's floor: the brain's circle, in the world.
    local cx, _, cz = arena.to_world(40, 0, 50)
    BRAIN.arena = { x = cx, z = cz, r = 45 }
    log("brain table: %d modes", colossus.brain(h, BRAIN))
    return h
end
-- --8<-- [end:setup]

-- ------------------------------------------------------------------ the fight

local function fight(h)
    defeated, died = false, false
    assert(colossus.fight_begin(h) == nil)
    for _, name in ipairs(FIGHT.music) do
        if pcall(music.play, name, { fade = 0 }) then break end
    end
    local stage, stabs, remaining = 1, 0, {}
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
        if cfg.trace and (tick - t0) % 600 == 0 then
            local a = arena.player()
            log("fight %ds: player (%.1f, %.1f, %.1f) %s, on piece %d, dormin %s", (tick - t0) // 60, a.x, a.y, a.z,
                a.mode, a.ground, tostring(colossus.brain_state(h)))
        end
        coroutine.yield()
    end
    return { seconds = (tick - t0) / 60, stabs = stabs, stage = stage }
end

-- ------------------------------------------------------------------ the ending

-- --8<-- [start:ending]
local function ending(h, entry, res, start)
    pcall(music.stop, 2)
    colossus.brain(h, nil)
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
    colossus.restore_player(h)  -- life and grip as the fight began
    colossus.despawn(h)
    while colossus.state(h) ~= "gone" do coroutine.yield() end
    arena.leave()               -- the player back where arena.enter found them
    repeat coroutine.yield() until arena.state() == "off"
    local p = player()
    log("ended: %s; back at (%.2f, %.2f, %.2f), %.3f from where the fight started", defeated and "won" or "lost",
        p.x, p.y, p.z, math.sqrt((p.x - start.x) ^ 2 + (p.y - start.y) ^ 2 + (p.z - start.z) ^ 2))
    if entry == "save" and cfg.after_fight == "return" then
        end_reminiscence()
        colossus.fade(false, 0.5)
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
    log("entry %s at (%.2f, %.2f, %.2f), hash %08x", entry.entry, start.x, start.y, start.z, colossus.story_hash())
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
    local ok, err = pcall(enter_arena)
    if not ok then
        log("no arena: %s", tostring(err))
        colossus.fade(false, 0.5)
        colossus.results {
            title = "The arena did not open",
            lines = { "Build this mod's asset group first:", "its README has the two commands." },
            timeout = 30,
        }
        repeat coroutine.yield() until not colossus.results_open()
        if entry.entry == "save" then end_reminiscence() end
        colossus.to_title()
        return
    end
    local h = setup()
    colossus.fade(false, 0.5)
    local res = fight(h)
    ending(h, entry.entry, res, start)
end

colossus.register_fight {
    id = FIGHT.id, name = FIGHT.name, entry = cfg.start_from,
    hp = STATS[cfg.difficulty].hp, grip = STATS[cfg.difficulty].grip,
    info = "An arena with a piece made in a modelling program",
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
