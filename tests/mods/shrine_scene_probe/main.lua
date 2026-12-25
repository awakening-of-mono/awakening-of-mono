-- Headless test of the shrine module's scene and hint options, from a New
-- Game: Dormin at 3x east of the shrine with a sequence of three hints whose enable, show and clear conditions are
-- the game's (the player moved near and far to turn them), then the death step's return to the shrine as row 1 with
-- row 0's scene, a saved camera path (data/cutscenes/orbit.json) and lines whose voices are the mod's sounds/line.wav.
-- No test aid: no top-up, no damage, no kill (the death step runs on the living colossus, without tendrils or
-- Wander's collapse). Each stage logs "STAGE <name>"; hint showings are logged with the tick they start.
-- In play, not the title's attract demo (whose player also stands in DEFAULT): the game clock runs, the demo bit is
-- clear.
local function inPlay()
    return mem.read_u32(mem.cell_info("vschedGameTimeExec").address) == 1 and
        mem.read_u32(mem.cell_info("__gameMode").address) & 1 == 0
end
local SPOT_X, SPOT_Z = 150, -294       -- the player's start, area 44
local DORMIN_X, DORMIN_Z = 150, -234   -- the measured field spot
local SCALE = 3

local H
local tick = 0

local function say(fmt, ...)
    log.info(string.format("[scene-probe] " .. fmt, ...))
end
local function stage(name)
    say("STAGE %s tick=%d", name, tick)
end

local function player()
    local x, y, z, yaw, hp, grip, mode = colossus.player()
    return { x = x, y = y, z = z, yaw = yaw, hp = hp, grip = grip, mode = mode }
end

-- Hint showings, by the tick shrine.state() first reports one.
local showing = false
local function watchHints()
    local st = shrine.state()
    if st.hint_showing and not showing then say("hint showing from tick %d", tick) end
    showing = st.hint_showing
end
local function wait(n)
    for _ = 1, n do
        coroutine.yield()
        watchHints()
    end
end

-- Holds the player above (x, z) until the streamed terrain answers there, then stands them on it.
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
-- The player at `d` from Dormin's root, south of it, on the ground.
local function standAt(d)
    local rx, _, rz = colossus.position(H)
    local x, z = rx, rz - d
    local y = colossus.terrain(0, x, z)
    if y then colossus.place_player(x, y + 1.5, z, 0) end
    say("player put %d from the colossus at tick %d%s", d, tick, y and "" or " (NO GROUND: not moved)")
end

-- The shrine's save prompt (bootMemoryCardSaveScript), declined as the debug scene selector does: No, then
-- "continue without saving".
local busyAt
local function cellU32(name)
    local ok, c = pcall(mem.cell_info, name)
    return ok and c and mem.read_u32(c.address) or -1
end
local function declineSave()
    local busy = cellU32("mcLoadScriptBusy") ~= 0
    if busy and not busyAt then
        busyAt = tick
        say("save prompt opened at tick %d", tick)
    elseif not busy and busyAt then
        say("save prompt closed at tick %d", tick)
        busyAt = nil
    end
    if busyAt then
        local d = tick - busyAt
        if d == 150 then colossus.press("down", 2)
        elseif d == 210 then colossus.press("cross", 2)
        elseif d == 330 then colossus.press("up", 2)
        elseif d == 390 then colossus.press("cross", 2) end
    end
end

local NEAR, FAR = 30, 100
local HINTS = {
    -- 1: no enable; due from 2 s every 4 s until the player comes within 45 (its clear). Its words hold a letter the
    -- font lacks, so it is left out each time rather than drawn as the page's art.
    { text = "Seek the sleeper \u{1F40D}", after = 2, every = 4, time = 2,
        clear = { { "LessDistanceToPlayerWorldXZ", 45 } } },
    -- 2: its clock runs only while the player is within 45; shown at 3 s of it if the grip is spent or (always) true;
    -- cleared once the player is within 15 (a clear is only checked while the enable holds, as the game's).
    { text = "Stay close to it.", after = 3, time = 2,
        enable = { { "LessDistanceToPlayerWorldXZ", 45 } },
        show = { any = { { "LessPlayerGrip", 0.001 }, { "True" } } },
        clear = { { "LessDistanceToPlayerWorldXZ", 15 } } },
    -- 3: due at 1 s, but its show condition never holds.
    { text = "Never shown.", after = 1, time = 2, show = { { "OverDistanceToPlayerWorldXZ", 5000 } } },
}

local function main()
    stage("start")
    local steady = 0
    while steady < 300 do
        local ok, p = pcall(player)
        steady = (ok and p.mode == "DEFAULT" and p.hp > 0 and inPlay()) and steady + 1 or 0
        coroutine.yield()
    end
    stage("in-play")
    assert(goTo(DORMIN_X, DORMIN_Z + 70, 1800), "no ground near the spawn spot")
    assert(goTo(SPOT_X, SPOT_Z, 1800), "no ground at the start spot")
    wait(120)

    H = assert(colossus.spawn { stage = 221, object = "DORMIN_P", x = DORMIN_X, z = DORMIN_Z, scale = SCALE,
        points = 2, life = 100 })
    while colossus.state(H) ~= "ready" do
        assert(colossus.state(H) ~= "failed", "spawn failed")
        coroutine.yield()
    end
    -- A standing table brain: its script data step (updateScriptDataSystem) fills the distances the conditions read.
    colossus.brain(H, { start = "idle", motions = { stand = { anim = "stand" } },
        modes = { idle = { motion = "stand", look = false, go = {} } } })
    wait(60)
    -- A refusal first: a condition a hint cannot name.
    local ok, err = pcall(shrine.hints, H, { { text = "x", show = { { "NoSuchCondition" } } } }, { name = "bad" })
    say("a hint naming no game condition: %s", ok and "ACCEPTED" or tostring(err))
    shrine.hints(H, HINTS, { name = "scene", sequence = true })
    standAt(FAR - 40)
    assert(colossus.fight_begin(H) == nil)
    stage("fight")
    wait(60 * 9)
    standAt(NEAR)            -- hint 1's clear: hint 2 is live, its clock runs
    wait(60 * 1)
    standAt(FAR)             -- hint 2's enable fails: its clock stops
    wait(60 * 5)
    standAt(NEAR)            -- runs again: hint 2 due 2 s later
    wait(60 * 6)
    standAt(10)              -- hint 2's clear: hint 3 is live, due at 1 s, never shown
    wait(60 * 5)
    stage("hints-done")

    local over = false
    cutscene.play {
        name = "shrine", skippable = false,
        on_end = function() over = true end,
        { death = H, tendrils = false, collapse = false, music = false, shrine = 1, scene = 0,
            scene_camera = cutscene.load("orbit"),
            lines = {
                { text = "A voice of its own.", start = 0, time = 3, voice = "line.wav" },
                { text = "And another.", start = 3.5, time = 3, voice = "line.wav" },
                { text = { en = "Words alone.", ja = "\u{8A00}\u{8449}\u{3060}\u{3051}" }, start = 7, time = 3 },
                { text = "\u{1F40D}", start = 10.5, time = 3, voice = "line.wav" },
            } },
    }
    local t, camSeen = 0, false
    while not over do
        t = t + 1
        declineSave()
        local st = shrine.state()
        if st.camera and not camSeen then camSeen = true say("scene camera on at tick %d", tick) end
        coroutine.yield()
    end
    stage("death-done")
    local st = shrine.state()
    say("after: armed %s, playing %s, lines shown %d, camera %s, player at (%.1f, %.1f, %.1f)", tostring(st.armed),
        tostring(st.playing), st.lines_shown, tostring(st.camera), player().x, player().y, player().z)
    wait(120)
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
