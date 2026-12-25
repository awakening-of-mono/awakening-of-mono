-- Probe of the terrain table, run headless from a New Game at the shrine.
-- Watches every chip the game streams; with data/plan.json {"replace": {...terrain.replace's table...}, "stand":
-- {"x", "z", "y"}, "away": {"x", "z", "y"}} it replaces a chip, sends the player away so the chip unloads, stands them
-- on it (the chip and its collision stream in), away again and back again. The player's death is off while teleporting
-- (a test aid: a teleport can land before the far ground's collision streams in) and back on, once the chip's collision
-- stands, for the drop into the pit ("death back on"). "STAGE done" ends it.
local tick = 0
local plan = json.load("plan.json") or {}

local function say(fmt, ...)
    log.info(string.format("[terrain-probe] " .. fmt, ...))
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
local function showPlayer(what)
    local p = player()
    local cx, cz = terrain.chip_at(p.x, p.z)
    local g = colossus.terrain(nil, p.x, p.z)
    say("%s: player at (%.2f, %.2f, %.2f) mode %s, chip %d,%d, game ground query %s", what, p.x, p.y, p.z, p.mode, cx,
        cz, g and string.format("%.2f", g) or "nil")
    return p
end
local function showChips(what)
    for _, c in ipairs(terrain.chips()) do
        say("%s: chip %d,%d %s, loads %d/%d, unloads %d/%d, resident %s/%s, collision %s, carved %d", what, c.x, c.z,
            c.state, c.loads[1], c.loads[2], c.unloads[1], c.unloads[2], tostring(c.resident[1]),
            tostring(c.resident[2]), tostring(c.collision), c.carved)
    end
end
local function go(at, what)
    colossus.place_player(at.x, at.y, at.z)
    wait(400)
    showPlayer(what)
    showChips(what)
end

local newGame = false
mod.on_state_loaded(function() newGame = true end)

local function main()
    stage("start")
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
    terrain.watch(true)
    local p0 = showPlayer("start")
    local cx, cz, sq = terrain.chip_at(p0.x, p0.z)
    say("chip %d,%d square x %.1f..%.1f z %.1f..%.1f", cx, cz, sq[1], sq[2], sq[3], sq[4])
    wait(240)
    if not plan.replace then
        stage("done")
        return
    end
    local deathCell = mem.cell_info("playerEnableDeath").address
    local deathOn = mem.read_u32(deathCell)
    say("death cell %d; off for the teleports", deathOn)
    mem.write_u32(deathCell, 0)
    terrain.replace(plan.replace)
    for _ = 1, 600 do
        local c = terrain.chips()[1]
        if c and c.state ~= "loading" then break end
        coroutine.yield()
    end
    showChips("replaced")
    stage("replaced")
    go(plan.away, "away 1")
    stage("away1")
    -- Onto the chip's floor beside the pit (death still off), until its collision stands and the game's ground under
    -- it is carved; then death back on, and into the pit with no aid but the teleport (a 2-unit drop).
    go(plan.approach or plan.stand, "beside the pit")
    local stood = false
    for _ = 1, 600 do
        local c = terrain.chips()[1]
        if c and c.collision then
            stood = true
            break
        end
        coroutine.yield()
    end
    wait(30) -- the pieces' carve runs when they register; an empty cell may have none to carve
    showChips("collision in")
    if not stood then
        say("FAILED: the chip's collision never stood; death stays off")
        stage("failed")
        return
    end
    mem.write_u32(deathCell, deathOn)
    say("death back on (%d)", mem.read_u32(deathCell))
    go(plan.stand, "in the pit")
    wait(200)
    showPlayer("in the pit, later")
    stage("stand1")
    mem.write_u32(deathCell, 0)
    go(plan.away, "away 2")
    stage("away2")
    go(plan.stand, "on the chip again")
    stage("stand2")
    mem.write_u32(deathCell, deathOn)
    local n = terrain.restore()
    say("restored %d", n)
    wait(60)
    showChips("restored")
    stage("done")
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
