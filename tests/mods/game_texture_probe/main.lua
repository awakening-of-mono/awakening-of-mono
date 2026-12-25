-- Game-texture probe, run headless from a New Game: spawns groups/probe,
-- an import whose materials draw game textures by name (aom_game_texture), with settings.json's texture_stages
-- (default {217}, Valus's stage) loaded first, then despawns it. The binding is read from the AOM_DIAG_SURFLOOK lines
-- the model's surfaces log; every step logs "STAGE <name>", the last "STAGE done".
-- In play, not the title's attract demo (whose player also stands in DEFAULT): the game clock runs, the demo bit is
-- clear.
local function inPlay()
    return mem.read_u32(mem.cell_info("vschedGameTimeExec").address) == 1 and
        mem.read_u32(mem.cell_info("__gameMode").address) & 1 == 0
end
local SPOT_X, SPOT_Z = 150, -294
local AT_X, AT_Z = 150, -234

local tick = 0

local function say(fmt, ...)
    log.info(string.format("[gtprobe] " .. fmt, ...))
end
local function stage(name)
    say("STAGE %s tick=%d", name, tick)
end
local function wait(n)
    for _ = 1, n do
        coroutine.yield()
    end
end

local stages = { 217 }
do
    local ok, saved = pcall(json.load, "settings.json")
    if ok and type(saved) == "table" and type(saved.texture_stages) == "table" then
        stages = saved.texture_stages
    end
end

local function goTo(x, z, maxTicks)
    for i = 1, maxTicks or 900 do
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
    return nil
end

local function main()
    stage("start")
    local steady = 0
    while steady < 300 do
        local ok, _, _, _, _, hp, _, mode = pcall(colossus.player)
        steady = (ok and mode == "DEFAULT" and hp > 0 and inPlay()) and steady + 1 or 0
        coroutine.yield()
    end
    stage("in-play")
    assert(goTo(AT_X, AT_Z + 70, 1800), "no ground near the spawn spot")
    assert(goTo(SPOT_X, SPOT_Z, 1800), "no ground at the start spot")
    wait(60)
    local rf0 = colossus.memory()
    say("texture_stages {%s}, root free %.2f MB", table.concat(stages, ", "), rf0)
    stage("spawn")
    local h, err = colossus.spawn { group = "probe", x = AT_X, z = AT_Z, scale = 3, points = 1,
        texture_stages = stages }
    assert(h, err)
    while true do
        local st, why = colossus.state(h)
        if st == "ready" then
            break
        end
        assert(st ~= "failed", "spawn failed: " .. tostring(why))
        coroutine.yield()
    end
    wait(120)
    local rf1 = colossus.memory()
    say("ready, root free %.2f MB", rf1)
    stage("ready")
    colossus.despawn(h)
    while colossus.state(h) ~= "gone" do
        coroutine.yield()
    end
    wait(30)
    say("gone, root free %.2f MB", colossus.memory())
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
