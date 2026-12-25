-- Smoke test of the colossus module, run headless from a New Game:
-- Dormin at 3x on the open field east of the shrine, two weak points open, killed by stabs through the pad, the
-- fight ended and the player returned. Every stage reached logs "STAGE <name>"; the last is "STAGE done".
-- In play, not the title's attract demo (whose player also stands in DEFAULT): the game clock runs, the demo bit is
-- clear.
local function inPlay()
    return mem.read_u32(mem.cell_info("vschedGameTimeExec").address) == 1 and
        mem.read_u32(mem.cell_info("__gameMode").address) & 1 == 0
end
local SPOT_X, SPOT_Z = 150, -294       -- the player's start, area 44
local DORMIN_X, DORMIN_Z = 150, -234   -- the measured field spot
local SCALE = 3
local START_HP, START_GRIP = 70, 55    -- not full, so the restore is measured

local H
local defeatedAt, diedAt = nil, nil
local tick = 0

local function say(fmt, ...)
    log.info(string.format("[smoke] " .. fmt, ...))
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

local function main()
    stage("start")
    local steady = 0
    while steady < 300 do
        local ok, p = pcall(player)
        steady = (ok and p.mode == "DEFAULT" and p.hp > 0 and inPlay()) and steady + 1 or 0
        coroutine.yield()
    end
    stage("in-play")
    -- The Dormin spot first, so its terrain is streamed for the spawn's grid, then the start spot.
    assert(goTo(DORMIN_X, DORMIN_Z + 70, 1800), "no ground near the spawn spot")
    local ground = assert(goTo(SPOT_X, SPOT_Z, 1800), "no ground at the start spot")
    wait(120)
    game.call.setPlayerHp(START_HP)
    game.call.setPlayerGrip(START_GRIP)
    wait(2)
    local p0 = player()
    local hash0 = colossus.story_hash()
    local rf0, _, gf0 = colossus.memory()
    say("start: player (%.2f, %.2f, %.2f) ground %.2f hp %.1f grip %.1f mode %s hash %08x root free %.2f MB garbage free %.2f MB",
        p0.x, p0.y, p0.z, ground, p0.hp, p0.grip, p0.mode, hash0, rf0, gf0)

    stage("spawn")
    local err
    H, err = colossus.spawn { stage = 221, object = "DORMIN_P", x = DORMIN_X, z = DORMIN_Z, scale = SCALE, points = 2,
        life = 100 }
    assert(H, err)
    while true do
        local st, why = colossus.state(H)
        if st == "ready" then
            break
        end
        assert(st ~= "failed", "spawn failed: " .. tostring(why))
        coroutine.yield()
    end
    wait(60)
    local dx, dy, dz = colossus.position(H)
    local rf1, _, gf1 = colossus.memory()
    local life, maxLife = colossus.life(H)
    say("ready: root (%.2f, %.2f, %.2f), terrain under it %.2f, life %.1f / %.1f, root free %.2f MB garbage free %.2f MB",
        dx, dy, dz, colossus.terrain(H, dx, dz) or -1, life, maxLife, rf1, gf1)
    stage("ready")

    -- The collision groups, one per skeleton node, centred in body-local units: which ones are head, chest, arms
    -- and thighs.
    local groups = colossus.groups(H)
    for _, g in ipairs(groups) do
        say("group %d: %d triangles at (%.2f, %.2f, %.2f)", g.group, g.triangles, g.x, g.y, g.z)
    end

    -- Motion with the player off the body: a host-driven walk with the root moved by the brain and the height
    -- following the pre-spawn grid, a one-shot turn, an additive jolt and a camera shake.
    colossus.motion(H, "walk")
    local wx, _, wz = colossus.position(H)
    for i = 1, 240 do
        colossus.move(H, wx, wz + 0.036 * i)
        if i % 60 == 0 then
            local x, y, z = colossus.position(H)
            local name, frame = colossus.motion_state(H)
            say("walk %d: root (%.2f, %.2f, %.2f) terrain %.2f motion %s frame %.2f", i, x, y, z,
                colossus.terrain(H, x, z) or -1, name, frame)
        end
        coroutine.yield()
    end
    colossus.motion(H, "stand")
    wait(30)
    colossus.motion(H, "turn_l", { loop = false })
    for i = 1, 180 do
        if i % 45 == 0 then
            local name, frame = colossus.motion_state(H)
            say("turn %d: motion %s frame %.2f", i, name, frame)
        end
        coroutine.yield()
    end
    colossus.motion(H, "stand")
    colossus.add_motion(H, "add_common_reaction")
    say("camera shake loaded: %s", tostring(colossus.camera_shake("PLAYER_ACCUMULATE_ATTACK_CAM_VIB")))
    wait(90)
    stage("motions")

    -- Back next to the body, then the fight.
    goTo(SPOT_X, SPOT_Z, 900)
    wait(30)
    game.call.setPlayerHp(START_HP)
    game.call.setPlayerGrip(START_GRIP)
    wait(2)
    p0 = player()
    assert(colossus.fight_begin(H) == nil)
    stage("fight")
    local x0, _, z0 = colossus.position(H)
    goTo(x0 + 34, z0, 900)
    wait(120)
    colossus.press("square", 6)  -- draws the sword
    wait(120)
    assert(gripFromGround(), "no grip from the ground")
    local _, held = colossus.player_on(H)
    stage("gripped")
    say("gripping group %d", held)

    colossus.shake(H, 0, 40)
    for _ = 1, 120 do topUpGrip() coroutine.yield() end
    colossus.shake(H, nil)
    say("after the shake: on the body %s", tostring(colossus.player_on(H)))

    -- Two weak points open at once: point 1 on the group held, point 2 on its nearest neighbour.
    local hg
    for _, g in ipairs(groups) do
        if g.group == held then hg = g end
    end
    local best, bestD = nil, 1e9
    for _, g in ipairs(groups) do
        if hg and g.group ~= held then
            local d = (g.x - hg.x) ^ 2 + (g.y - hg.y) ^ 2 + (g.z - hg.z) ^ 2
            if d < bestD then best, bestD = g.group, d end
        end
    end
    say("point 1: %d triangles on group %d", colossus.weak_define(H, 1, { groups = { held } }), held)
    say("point 2: %d triangles on group %s", colossus.weak_define(H, 2, { groups = { best or held } }), tostring(best))
    colossus.weak_damage(H, 1, { 0.6, 0, 0, 0 })
    colossus.weak_damage(H, 2, { 0.6, 0, 0, 0 })
    colossus.weak_open(H, { 1, 2 })
    colossus.weak_glow(H, true)
    stage("weak-open")

    local stabs = 0
    while not defeatedAt and stabs < 40 do
        local rem1 = colossus.weak_state(H, 1)
        if rem1 <= 0.01 then
            -- point 1 is used up; point 2 moves onto the held surface
            local n = colossus.weak_define(H, 2, { groups = { held } })
            if n > 0 and stabs < 40 then say("point 2 moved onto group %d: %d triangles", held, n) end
        end
        stabs = stabs + 1
        stab(120)
        if not colossus.player_on(H) then
            say("fell off; gripping again")
            colossus.press("", 0)
            wait(120)
            assert(gripFromGround(), "no grip from the ground after a fall")
            _, held = colossus.player_on(H)
            local a = colossus.weak_state(H, 1) > 0.01 and 1 or 2
            colossus.weak_define(H, a, { groups = { held } })
        end
    end
    for i = 1, 2 do
        local rem, life, open = colossus.weak_state(H, i)
        say("point %d: %.3f of %.3f left, open %s", i, rem, life, tostring(open))
    end
    assert(defeatedAt, "not defeated after " .. stabs .. " stabs")
    stage("defeated")
    say("defeated after %d stabs, life %.3f", stabs, colossus.life(H))

    colossus.collapse(H)
    for i = 1, 120 do
        if i % 40 == 0 then
            local name, frame = colossus.motion_state(H)
            say("collapse %d: %s frame %.2f", i, name, frame)
        end
        coroutine.yield()
    end
    colossus.press("", 0)
    colossus.release_player()
    wait(30)
    colossus.fight_end(H)
    colossus.restore_player(H)
    wait(2)
    local p1 = player()
    local d = math.sqrt((p1.x - p0.x) ^ 2 + (p1.y - p0.y) ^ 2 + (p1.z - p0.z) ^ 2)
    say("restored: %.3f from the start, hp %.1f (was %.1f) grip %.1f (was %.1f) mode %s", d, p1.hp, p0.hp, p1.grip,
        p0.grip, p1.mode)
    stage("restored")

    colossus.despawn(H)
    while colossus.state(H) ~= "gone" do
        coroutine.yield()
    end
    wait(60)
    local hash1 = colossus.story_hash()
    local rf2, _, gf2 = colossus.memory()
    local p2 = player()
    say("after despawn: hash %08x (%s), root free %.2f MB (%.2f at start), garbage free %.2f MB (%.2f at start), player (%.2f, %.2f, %.2f) hp %.1f grip %.1f mode %s",
        hash1, hash1 == hash0 and "same" or "DIFFERS", rf2, rf0, gf2, gf0, p2.x, p2.y, p2.z, p2.hp, p2.grip, p2.mode)
    stage("despawned")
    wait(600)
    local p3 = player()
    local rf3, _, gf3 = colossus.memory()
    say("600 ticks later: player (%.2f, %.2f, %.2f) hp %.1f mode %s, root free %.2f MB garbage free %.2f MB", p3.x, p3.y,
        p3.z, p3.hp, p3.mode, rf3, gf3)
    stage("first-fight-done")

    -- A second fight on the same spot, ended by the player's death: the game over is the mod's.
    H = assert(colossus.spawn { stage = 221, object = "DORMIN_P", x = DORMIN_X, z = DORMIN_Z, scale = SCALE, points = 2 })
    while colossus.state(H) ~= "ready" do
        assert(colossus.state(H) ~= "failed", "second spawn failed")
        coroutine.yield()
    end
    wait(60)
    assert(colossus.fight_begin(H) == nil)
    game.call.setPlayerHp(0)
    for _ = 1, 900 do
        coroutine.yield()
        if diedAt then
            break
        end
    end
    assert(diedAt, "on_player_died did not fire")
    stage("player-died")
    wait(120)
    local pd = player()
    say("after the death: mode %s hp %.1f", pd.mode, pd.hp)
    colossus.fight_end(H)
    colossus.restore_player(H)
    wait(2)
    local pr = player()
    say("restored after the death: player (%.2f, %.2f, %.2f) hp %.1f mode %s", pr.x, pr.y, pr.z, pr.hp, pr.mode)
    colossus.despawn(H)
    while colossus.state(H) ~= "gone" do
        coroutine.yield()
    end
    wait(600)
    local hash2 = colossus.story_hash()
    local rf4, _, gf4 = colossus.memory()
    local p4 = player()
    say("after the second fight: hash %08x (%s), root free %.2f MB garbage free %.2f MB, player (%.2f, %.2f, %.2f) hp %.1f mode %s",
        hash2, hash2 == hash0 and "same" or "DIFFERS", rf4, gf4, p4.x, p4.y, p4.z, p4.hp, p4.mode)
    stage("done")
end

local co = coroutine.create(main)

colossus.on_defeated(function(h)
    defeatedAt = tick
    say("on_defeated(%d) at tick %d", h, tick)
end)
colossus.on_player_died(function(h)
    diedAt = tick
    say("on_player_died(%d) at tick %d", h, tick)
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
