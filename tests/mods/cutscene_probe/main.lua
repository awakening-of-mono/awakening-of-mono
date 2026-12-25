-- Headless test of the cutscene table, from a New Game: Dormin at 3x on the
-- open field east of the shrine; an intro under a held stick, a cutscene skipped with Start, an LWS camera on the
-- colossus, the kill by stabs, the death scene, the player restored, the title. Each stage logs "STAGE <name>".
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
local defeatedAt, diedAt = nil, nil
local tick = 0

local function say(fmt, ...)
    log.info(string.format("[cs-probe] " .. fmt, ...))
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
        local x, y, z, dx, dz, grp = colossus.surface(H, ter + ups[attempt % 6 + 1] * SCALE, attempt * 5)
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
                    say("grip attempt %d: surface (%.2f, %.2f, %.2f) group %d, %.2f above the ground", attempt, x, y, z,
                        grp, y - tf)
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
    local m = player().mode
    -- Raise, and wait until the raise holds; a raise that drops back before the charge is done is tried again.
    local raised = 0
    for _ = 1, 4 do
        if player().mode == "GRIP1" or player().mode == "GRIP2" then
            colossus.press("r1+square", 6)
            for _ = 1, 6 do topUpGrip() coroutine.yield() end
            colossus.press("r1", 200000)
        end
        raised = 0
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
    local seen, last = {}, nil
    local function note()
        local now = player().mode
        if now ~= last then
            seen[#seen + 1] = now
            last = now
        end
    end
    for _ = 1, 6 do topUpGrip() note() coroutine.yield() end
    colossus.press("r1", 200000)
    for _ = 1, 300 do
        topUpGrip()
        note()
        coroutine.yield()
        if colossus.life(H) < life0 - 0.001 or defeatedAt then
            wait(30)
            break
        end
    end
    local life1 = colossus.life(H)
    say("stab (charge %d, raised %d, mode %s, then %s): life %.3f -> %.3f", charge, raised, m, table.concat(seen, ">"),
        life0, life1)
    return life0 - life1
end

local function cellU32(name)
    local ok, c = pcall(mem.cell_info, name)
    return ok and c and mem.read_u32(c.address) or -1
end

-- gcGlobalVar +0x1AC: the game-pause bits PauseGame sets (the pause menu, a skip's fade).
local function pauseBits()
    local ok, c = pcall(mem.cell_info, "gcGlobalVar")
    return ok and c and mem.read_u32(c.address + 0x1AC) or -1
end

local function csState()
    -- cutscene.active and the game cells the mode moves
    local on, name = cutscene.active()
    return string.format("active %s (%s), __gameMode %d, demo bar %.2f, pause-disable %d, pause bits %d",
        tostring(on), tostring(name), cellU32("__gameMode"), game.call.getDemoBarFade(), cellU32("pauseDisableCount"),
        pauseBits())
end

-- Plays a cutscene and waits for its end; returns whether it was skipped and the ticks it took.
local function play(spec, during)
    local over, skipped, t = false, false, 0
    spec.on_end = function(s) over, skipped = true, s end
    cutscene.play(spec)
    say("playing %s: %s", spec.name, csState())
    while not over do
        t = t + 1
        if during then during(t) end
        coroutine.yield()
    end
    say("%s over after %d ticks, skipped %s: %s", spec.name, t, tostring(skipped), csState())
    return skipped, t
end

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
    local ground = assert(goTo(SPOT_X, SPOT_Z, 1800), "no ground at the start spot")
    wait(120)
    local p0 = player()
    local hash0 = colossus.story_hash()
    local rf0, _, gf0 = colossus.memory()
    say("start: player (%.2f, %.2f, %.2f) ground %.2f mode %s hash %08x root free %.2f MB garbage free %.2f MB",
        p0.x, p0.y, p0.z, ground, p0.mode, hash0, rf0, gf0)

    H = assert(colossus.spawn { stage = 221, object = "DORMIN_P", x = DORMIN_X, z = DORMIN_Z, scale = SCALE, points = 2,
        life = 100 })
    while colossus.state(H) ~= "ready" do
        assert(colossus.state(H) ~= "failed", "spawn failed")
        coroutine.yield()
    end
    wait(60)
    stage("ready")

    -- A: the intro, with the stick held forward the whole time: the player must not move.
    local px0 = player()
    local moved = 0
    play({
        name = "intro",
        { camera = { keys = {
            { t = 0, at = "camera", look = "camera" },
            { t = 2, at = { player = true, offset = { 0, 3, -6 } }, look = { colossus = H, node = 12 } },
            { t = 4, at = { colossus = H, at = { 3, 3, 14 } }, look = { colossus = H, node = 12 } },
        } }, parallel = true },
        { wait = 2 },
        { colossus = H, motion = "whistle", loop = false, blend = 8, parallel = true },
        { text = "Dormin, giant form", time = 2 },
        { camera = "game", blend = 1 },
    }, function(t)
        colossus.sticks { lx = 0, ly = -1, rx = 0, ry = 0, ticks = 2 }
        if t % 60 == 0 then
            local p = player()
            say("intro tick %d: player %.3f from where it began, mode %s", t,
                math.sqrt((p.x - px0.x) ^ 2 + (p.z - px0.z) ^ 2), p.mode)
        end
    end)
    local px1 = player()
    say("intro: player moved %.3f under a held stick", math.sqrt((px1.x - px0.x) ^ 2 + (px1.z - px0.z) ^ 2))
    stage("intro-done")
    -- The same stick after the cutscene moves the player.
    for _ = 1, 60 do
        colossus.sticks { lx = 0, ly = -1, rx = 0, ry = 0, ticks = 2 }
        coroutine.yield()
    end
    local px2 = player()
    say("after the intro: player moved %.3f under the same stick", math.sqrt((px2.x - px1.x) ^ 2 + (px2.z - px1.z) ^ 2))
    colossus.sticks { lx = 0, ly = 0, rx = 0, ry = 0, ticks = 1 }
    wait(60)

    -- B: a long cutscene skipped with Start: on_skip runs, the last placement is applied, the pause menu stays shut.
    local x, y, z = colossus.position(H)
    local skipCalled = false
    local skipped, took = play({
        name = "skip-test",
        on_skip = function() skipCalled = true end,
        { camera = { at = { colossus = H, at = { 0, 4, 16 } }, look = { colossus = H, node = 10 } } },
        { wait = 20 },
        { colossus = H, place = { x = x + 6, z = z } },
    }, function(t)
        if t == 90 then colossus.press("start", 2) end
    end)
    local nx = colossus.position(H)
    say("skip: skipped %s after %d ticks, on_skip %s, colossus x %.2f -> %.2f (placement applied %s), paused %d",
        tostring(skipped), took, tostring(skipCalled), x, nx, tostring(math.abs(nx - (x + 6)) < 0.5),
        pauseBits())
    stage("skip-done")
    wait(120)

    -- C: one of the game's own LWS camera animations, placed on the colossus.
    play({ name = "lws", { camera = { lws = "PLAYER_ACCUMULATE_ATTACK_CAM_VIB", colossus = H } }, { wait = 1 } })
    stage("lws-done")

    -- The kill, by stabs as the smoke test does.
    goTo(SPOT_X, SPOT_Z, 900)
    wait(30)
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
        -- point 1 used up: point 2 takes the held surface, as the smoke test does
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

    -- D: the death scene.
    local died
    local _, dt = play({
        name = "death", skippable = false,
        { music = false, time = 1 },
        { colossus = H, collapse = true },
        { camera = { keys = {
            { t = 0, at = "camera", look = "camera" },
            { t = 3, at = { colossus = H, at = { -6, 2, 10 } }, look = { colossus = H, node = 10 } },
        } }, parallel = true },
        { wait = 3 },
        { camera = "game", blend = 1 },
        { death = H },
        { fade = "out", time = 1.5 },
    }, function(t)
        if t == 400 then
            say("death: skip pressed at tick 400, taken %s", tostring(cutscene.skip()))
            colossus.press("start", 2)
        end
        if t % 120 == 0 then
            local p = player()
            say("death tick %d: player mode %s hp %.1f, %s", t, p.mode, p.hp, csState())
        end
    end)
    stage("death-done")
    colossus.fight_end(H)
    colossus.restore_player(H)
    colossus.despawn(H)
    while colossus.state(H) ~= "gone" do coroutine.yield() end
    colossus.fade(false, 1)
    wait(600)
    local hash1 = colossus.story_hash()
    local rf1, _, gf1 = colossus.memory()
    local p1 = player()
    say("after: hash %08x (%s), root free %.2f MB (%.2f at start), garbage free %.2f MB (%.2f), player mode %s hp %.1f",
        hash1, hash1 == hash0 and "same" or "DIFFERS", rf1, rf0, gf1, gf0, p1.mode, p1.hp)
    stage("returned")
    colossus.to_title()
    for _ = 1, 3000 do
        local _, _, frames = colossus.results_open()
        if frames > 30 then break end
        coroutine.yield()
    end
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
