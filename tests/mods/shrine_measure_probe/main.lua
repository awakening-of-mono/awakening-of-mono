-- Headless measurement of the shrine scene after a fight: the death
-- end probe's kill and return to the shrine, with observers on the caption tables and lines, the BGM / ADPCM calls,
-- the event demos and the jump's stage loads. Each logs "[shrine-measure]".
-- In play, not the title's attract demo (whose player also stands in DEFAULT): the game clock runs, the demo bit is
-- clear.
local function inPlay()
    return mem.read_u32(mem.cell_info("vschedGameTimeExec").address) == 1 and
        mem.read_u32(mem.cell_info("__gameMode").address) & 1 == 0
end
local SHRINE = true
local SPOT_X, SPOT_Z = 150, -294       -- the player's start, area 44
local DORMIN_X, DORMIN_Z = 150, -234   -- the measured field spot
local SCALE = 3

local H
local defeatedAt = nil
local tick = 0

local function say(fmt, ...)
    log.info(string.format("[shrine-measure] " .. fmt, ...))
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

local function cellU32(name)
    local ok, c = pcall(mem.cell_info, name)
    return ok and c and mem.read_u32(c.address) or -1
end

local function story()
    return string.format("hash %08x, without the reward %08x, max HP %.1f, max grip %.1f, lock %d, dead boss %08x",
        colossus.story_hash(), colossus.story_hash(true), game.call._gameFWorkChk(11), game.call._gameFWorkChk(12),
        cellU32("smallManagerSystemLock"), cellU32("deadBoss"))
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

local function topUpGrip()
    game.call.setPlayerGrip(game.call.getPlayerMaxGrip())
end

-- The grip test's route: stand beside a body surface at hand height, jump, and hold grab once airborne.
local function gripFromGround()
    local rx, _, rz = colossus.position(H)
    local ter = colossus.terrain(H, rx, rz) or 0
    local ups = { 0.4, 0.0, 0.8, -0.4, 1.2, 1.6 }
    for attempt = 0, 39 do
        local x, y, z, dx, dz = colossus.surface(H, ter + ups[attempt % 6 + 1] * SCALE, attempt * 5)
        if x then
            local fx, fz = x - dx * 0.6, z - dz * 0.6
            local tf = colossus.terrain(H, fx, fz)
            if tf and y - tf >= 0.9 and y - tf <= 2.6 then
                local yaw = math.deg(math.atan(dx, dz))
                colossus.press("", 0)
                for _ = 1, 8 do
                    colossus.place_player(fx, tf + 1.0, fz, yaw)
                    coroutine.yield()
                end
                wait(40)
                if player().y >= tf - 2 then
                    colossus.press("triangle", 6)
                    wait(8)
                    colossus.press("r1", 200000)
                    for _ = 1, 240 do
                        coroutine.yield()
                        if colossus.player_on(H) then
                            wait(30)
                            if colossus.player_on(H) then
                                return true
                            end
                        end
                    end
                    colossus.press("", 0)
                    wait(60)
                end
            end
        end
    end
    return false
end

local function gripMode(m)
    return m == "GRIP1" or m == "GRIP2" or m == "GRIP1_ATTACK" or m == "GRIP2_ATTACK"
end

-- Two presses of attack while holding grab: the first raises the sword, the second thrusts.
local function stab(charge)
    local life0 = colossus.life(H)
    for _ = 1, 300 do
        if gripMode(player().mode) then
            break
        end
        topUpGrip()
        coroutine.yield()
    end
    for _ = 1, 4 do
        if player().mode == "GRIP1" or player().mode == "GRIP2" then
            colossus.press("r1+square", 6)
            for _ = 1, 6 do topUpGrip() coroutine.yield() end
            colossus.press("r1", 200000)
        end
        local raised = 0
        for _ = 1, charge do
            topUpGrip()
            coroutine.yield()
            local now = player().mode
            if now == "GRIP1_ATTACK" or now == "GRIP2_ATTACK" then
                raised = raised + 1
            elseif raised > 0 then
                break
            end
        end
        if raised >= charge - 20 then
            break
        end
        wait(20)
    end
    colossus.press("r1+square", 6)
    for _ = 1, 6 do topUpGrip() coroutine.yield() end
    colossus.press("r1", 200000)
    for _ = 1, 300 do
        topUpGrip()
        coroutine.yield()
        if colossus.life(H) < life0 - 0.001 or defeatedAt then
            wait(30)
            break
        end
    end
    local life1 = colossus.life(H)
    say("stab: life %.3f -> %.3f", life0, life1)
end

-- The shrine's save prompt (bootMemoryCardSaveScript), declined as the debug scene selector does: No, then
-- "continue without saving".
local busyAt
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


-- ---------------------------------------------------------------- observers
local function u32(a) return mem.read_u32(a) end
local function backref(ref)
    local w = u32(ref)
    local back = w & 0x3FFFF
    if back == 0 then return 0, 0 end
    local c = u32(ref - back)
    return c, (w >> 18) & 0xFFF
end
local function sheetEntry(ref)
    local c, i = backref(ref)
    if c == 0 or c == 0xFFFFFFFF then return 0, 0, c end
    return u32(c + 0x10) + i * u32(u32(c + 8) + 0xC), u32(c + 0x0C), c
end
local function captionTable(ref, why)
    local c, idx = backref(ref)
    if c == 0 then say("%s: table ref %08x unresolved", why, ref) return end
    local base, n = u32(c + 0x10), u32(c + 0x0C)
    local stride = u32(u32(c + 8) + 0xC)
    say("%s: table ref %08x container %08x index %d, %d entr%s of %d bytes at %08x", why, ref, c, idx, n,
        n == 1 and "y" or "ies", stride, base)
    for i = 0, n - 1 do
        local e = base + i * stride
        local capC = backref(e)
        say("  entry %d: caption container %08x row %d yoff %d start %.2f end %.2f fade %.2f/%.2f", i, capC,
            mem.read_u8(e + 5), mem.read_u16(e + 6), mem.read_f32(e + 8), mem.read_f32(e + 12),
            mem.read_f32(e + 16), mem.read_f32(e + 20))
    end
end
local function watch(name, fn)
    local ok, err = pcall(hook.observe, name, function(calls)
        for _, c in ipairs(calls) do
            local ok, err = pcall(fn, c)
            if not ok then say("%s: %s", name, tostring(err)) end
        end
    end, 64)
    if not ok then say("observe %s refused: %s", name, tostring(err)) end
end
local function args(c)
    local t = {}
    for k, v in pairs(c) do
        t[#t + 1] = string.format("%s=%s", k, type(v) == "number" and string.format("%x", math.floor(v) & 0xFFFFFFFF) or tostring(v))
    end
    table.sort(t)
    return table.concat(t, " ")
end
local function setupObservers()
    watch("DisplayCaptionTable", function(c) captionTable(c.captionTableRef, "DisplayCaptionTable t" .. tick) end)
    watch("DisplayCaptionTableChild", function(c)
        say("DisplayCaptionTableChild tick %d %s", tick, args(c))
        captionTable(c.captionTableRef, "DisplayCaptionTableChild t" .. tick)
    end)
    watch("DisplayCaptionTableBlock", function(c)
        say("DisplayCaptionTableBlock tick %d %s", tick, args(c))
        captionTable(c.captionTable, "DisplayCaptionTableBlock t" .. tick)
    end)
    watch("DisplayCaptionTableBlockWithDlLayer", function(c)
        say("DisplayCaptionTableBlockWithDlLayer tick %d %s", tick, args(c))
        captionTable(c.captionTable, "DisplayCaptionTableBlockWithDlLayer t" .. tick)
    end)
    watch("st_dispcaption", function(c)
        local w = c.line
        say("line spawned tick %d: line %08x tex %08x row %d span %.2f fade %.2f/%.2f", tick, w, u32(w), u32(w + 12),
            mem.read_f32(w + 24), mem.read_f32(w + 28), mem.read_f32(w + 32))
    end)
    for _, n in ipairs({ "bgmStandby", "bgmStandbyWithPri", "bgmStandbyWithPriority", "bgmPlay", "bgmStop",
        "bgmDemoPackagePreload", "bgmDemoPackagePlay", "gameFlowLoadStageBgmAndFade", "SCRFuncStartEventDemo",
        "createScrEventDemoManager", "waitSheetAndShowCaption", "jumphokoraflowDemoEnd", "jumphokoraGetDemoInfo",
        "begin_stream_lws_movie_playing_game_camera", "bgmScriptSendSoundSignal", "adpcmStreamSignal",
        "st_jumphokoraflow", "bgmAutoStart", "sePlay", "seDelayPlay", "sePlaySystemSound", "sePlayStageEnv" }) do
        watch(n, function(c) say("%s tick %d %s", n, tick, args(c)) end)
    end
end

local function dumpRows()
    local row0 = game.call.bossStatSrhSheetAliveBoss()
    say("rows from %08x (the next living colossus's row)", row0)
    for i = 0, 15 do
        local r = row0 + i * 0xEC
        local m = sheetEntry(r + 0x98)
        local b = sheetEntry(r + 0x9C)
        local b2 = sheetEntry(r + 0xA4)
        say("row %2d: hokoraStage %d music %08x stageBgm %08x limit %d second %d secondBgm %08x next flag %d",
            i, u32(r + 0x94), m, b, mem.read_u16(r + 0xA0), mem.read_u16(r + 0xA2), b2, u32(r + 0x20))
    end
end

local function main()
    stage("start")
    setupObservers()
    local steady = 0
    while steady < 300 do
        local ok, p = pcall(player)
        steady = (ok and p.mode == "DEFAULT" and p.hp > 0 and inPlay()) and steady + 1 or 0
        coroutine.yield()
    end
    stage("in-play")
    dumpRows()
    assert(goTo(DORMIN_X, DORMIN_Z + 70, 1800), "no ground near the spawn spot")
    assert(goTo(SPOT_X, SPOT_Z, 1800), "no ground at the start spot")
    wait(120)
    local hash0, plain0 = colossus.story_hash(), colossus.story_hash(true)
    say("before: %s", story())

    H = assert(colossus.spawn { stage = 221, object = "DORMIN_P", x = DORMIN_X, z = DORMIN_Z, scale = SCALE, points = 2,
        life = 100 })
    while colossus.state(H) ~= "ready" do
        assert(colossus.state(H) ~= "failed", "spawn failed")
        coroutine.yield()
    end
    wait(60)
    stage("ready")

    assert(colossus.fight_begin(H) == nil)
    local x0, _, z0 = colossus.position(H)
    goTo(x0 + 34, z0, 900)
    wait(120)
    colossus.press("square", 6)
    wait(120)
    assert(gripFromGround(), "no grip from the ground")
    local _, held = colossus.player_on(H)
    colossus.weak_define(H, 1, { groups = { held } })
    colossus.weak_damage(H, 1, { 0.6, 0, 0, 0 })
    colossus.weak_damage(H, 2, { 0.6, 0, 0, 0 })
    colossus.weak_open(H, { 1, 2 })
    local stabs = 0
    while not defeatedAt and stabs < 40 do
        if colossus.weak_state(H, 1) <= 0.01 then colossus.weak_define(H, 2, { groups = { held } }) end
        stabs = stabs + 1
        stab(120)
        if not defeatedAt and not colossus.player_on(H) then
            colossus.press("", 0)
            wait(120)
            assert(gripFromGround(), "no grip from the ground after a fall")
            _, held = colossus.player_on(H)
            colossus.weak_define(H, colossus.weak_state(H, 1) > 0.01 and 1 or 2, { groups = { held } })
        end
    end
    assert(defeatedAt, "not defeated after " .. stabs .. " stabs")
    colossus.press("", 0)
    stage("defeated")
    say("at the kill: %s", story())

    local over = false
    local steps = {
        name = "death", skippable = false,
        on_end = function() over = true end,
        { colossus = H, collapse = true },
        { wait = 2 },
        { death = H, blood = true, reward = true, shrine = SHRINE },
    }
    if not SHRINE then steps[#steps + 1] = { fade = "out", time = 1.5 } end
    cutscene.play(steps)
    local t = 0
    while not over do
        t = t + 1
        declineSave()
        if t % 300 == 0 then
            local ok, p = pcall(player)
            say("death tick %d: player %s, state %s, %s", t, ok and p.mode or "-", colossus.state(H), story())
        end
        coroutine.yield()
    end
    stage("death-done")
    if SHRINE then
        say("colossus state after the shrine: %s", colossus.state(H))
    else
        colossus.fight_end(H)
        colossus.restore_player(H)
        colossus.despawn(H)
        while colossus.state(H) ~= "gone" do coroutine.yield() end
        colossus.fade(false, 1)
    end
    wait(300)
    -- In control: the stick moves the player, in each of four directions for 2 seconds.
    local p1 = player()
    local moves = {}
    for _, d in ipairs({ { 0, -1 }, { 0, 1 }, { -1, 0 }, { 1, 0 } }) do
        local a = player()
        for _ = 1, 120 do
            colossus.sticks { lx = d[1], ly = d[2], rx = 0, ry = 0, ticks = 2 }
            coroutine.yield()
        end
        local b = player()
        moves[#moves + 1] = string.format("%.2f", math.sqrt((b.x - a.x) ^ 2 + (b.z - a.z) ^ 2))
    end
    colossus.sticks { lx = 0, ly = 0, rx = 0, ry = 0, ticks = 1 }
    say("after: player at (%.1f, %.1f, %.1f) mode %s hp %.1f; the stick moved it %s; pause bits %d, game mode %d",
        p1.x, p1.y, p1.z, p1.mode, p1.hp, table.concat(moves, " / "),
        mem.read_u32(mem.cell_info("gcGlobalVar").address + 0x1AC), cellU32("__gameMode"))
    local hash1, plain1 = colossus.story_hash(), colossus.story_hash(true)
    say("after: %s", story())
    say("story: hash %s, without the reward %s", hash1 == hash0 and "same" or "DIFFERS",
        plain1 == plain0 and "same" or "DIFFERS")
    stage("done")
end

local co = coroutine.create(main)

colossus.on_defeated(function(h)
    defeatedAt = tick
    say("on_defeated(%d) at tick %d", h, tick)
end)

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
