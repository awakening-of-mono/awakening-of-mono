-- Headless test of stabs some seconds into a mod fight: Dormin at 3x east of the shrine (death_end_probe's spot),
-- fight_begin, then data/plan.json's "delay" seconds standing on the ground before the grip and the stabs. With
-- "first_fight" a 14 s fight on a despawned colossus comes first (the shrine_lines_probe form whose stabs took no
-- life); with "low_first" one stab is made where the grip from the ground caught, which near the ground thrusts into
-- the terrain and takes nothing, then the player climbs "clear" (4) above the ground and the rest kill. Each stab
-- logs the colossus's life before and after, the point the grip is on and its height, both points' state, the
-- player's modes and the attack power reached. Ends "STAGE done" on the kill, "STAGE failed" otherwise.
-- In play, not the title's attract demo (whose player also stands in DEFAULT): the game clock runs, the demo bit is
-- clear.
local function inPlay()
    return mem.read_u32(mem.cell_info("vschedGameTimeExec").address) == 1 and
        mem.read_u32(mem.cell_info("__gameMode").address) & 1 == 0
end
local plan = json.load("plan.json") or {}
local DELAY = plan.delay or 12
local MAX_STABS = plan.stabs or 12
local CLEAR = plan.clear or 4 -- the height above the ground a stab is made from
local SPOT_X, SPOT_Z = 150, -294
local DORMIN_X, DORMIN_Z = 150, -234
local SCALE = 3

local H
local defeatedAt
local began = 0
local tick = 0

local function say(fmt, ...)
    log.info(string.format("[stab-delay] " .. fmt, ...))
end
local function stage(name)
    say("STAGE %s tick=%d", name, tick)
end
local function wait(n)
    for _ = 1, n do coroutine.yield() end
end
local function player()
    local x, y, z, yaw, hp, grip, mode = colossus.player()
    return { x = x, y = y, z = z, yaw = yaw, hp = hp, grip = grip, mode = mode }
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

local function topUpGrip()
    game.call.setPlayerGrip(game.call.getPlayerMaxGrip())
end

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
                            if colossus.player_on(H) then return true end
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

local function points()
    local out = {}
    for i = 1, 2 do
        local left, life, open = colossus.weak_state(H, i)
        out[#out + 1] = string.format("p%d %.2f/%.2f %s", i, left, life, open and "open" or "closed")
    end
    return table.concat(out, ", ")
end

-- The player's height above the ground under them: a grip near the ground thrusts the sword into the ground (the
-- sword's ray meets the terrain's triangles first, which take no damage).
local function clearance()
    local p = player()
    local t = colossus.terrain(0, p.x, p.z)
    return t and p.y - t or -1
end

-- Climbs with grab held, the stick up, until the player is `up` above the ground; true when there.
local function climbClear(up)
    for _ = 1, 90 do
        if clearance() >= up then break end
        if not colossus.player_on(H) then return false end
        colossus.sticks { lx = 0, ly = -1, rx = 0, ry = 0, ticks = 10 }
        for _ = 1, 10 do topUpGrip() coroutine.yield() end
    end
    colossus.sticks { lx = 0, ly = 0, rx = 0, ry = 0, ticks = 1 }
    wait(30)
    return colossus.player_on(H) and clearance() >= up
end

-- death_end_probe's stab, with the modes it passed through and the most attack power it reached.
local function stab(n, charge)
    local life0 = colossus.life(H)
    local modes, last, power = {}, nil, 0
    local function note()
        local m = player().mode
        if m ~= last then
            modes[#modes + 1] = m
            last = m
        end
        local ok, r = pcall(game.call.getNowPowerRatio)
        if ok and r and r > power then power = r end
    end
    for _ = 1, 300 do
        if gripMode(player().mode) then break end
        topUpGrip()
        coroutine.yield()
    end
    local on, group, point = colossus.player_on(H)
    local clear = clearance()
    for _ = 1, 4 do
        if player().mode == "GRIP1" or player().mode == "GRIP2" then
            colossus.press("r1+square", 6)
            for _ = 1, 6 do topUpGrip() coroutine.yield() note() end
            colossus.press("r1", 200000)
        end
        local raised = 0
        for _ = 1, charge do
            topUpGrip()
            coroutine.yield()
            note()
            local now = player().mode
            if now == "GRIP1_ATTACK" or now == "GRIP2_ATTACK" then
                raised = raised + 1
            elseif raised > 0 then
                break
            end
        end
        if raised >= charge - 20 then break end
        wait(20)
    end
    colossus.press("r1+square", 6)
    for _ = 1, 6 do topUpGrip() coroutine.yield() note() end
    colossus.press("r1", 200000)
    for _ = 1, 300 do
        topUpGrip()
        coroutine.yield()
        note()
        if colossus.life(H) < life0 - 0.001 or defeatedAt then
            wait(30)
            break
        end
    end
    say("stab %d at %.1f s into the fight: life %.3f -> %.3f; grip on %s group %s point %s, %.2f above the ground; "
        .. "%s; power %.3f; modes %s", n, (tick - began) / 60, life0, colossus.life(H), tostring(on), tostring(group),
        tostring(point), clear, points(), power, table.concat(modes, " "))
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
    assert(goTo(SPOT_X, SPOT_Z, 1800), "no ground at the start spot")
    wait(120)
    local function spawn()
        local h = assert(colossus.spawn { stage = 221, object = "DORMIN_P", x = DORMIN_X, z = DORMIN_Z, scale = SCALE,
            points = 2, life = 100 })
        while colossus.state(h) ~= "ready" do
            assert(colossus.state(h) ~= "failed", "spawn failed")
            coroutine.yield()
        end
        wait(60)
        return h
    end
    H = spawn()
    -- plan.first_fight: a fight begun and ended that many seconds earlier, on this colossus (plan.same) or on one
    -- despawned before this one is spawned (the shrine_lines_probe forms that took no life).
    if plan.first_fight then
        assert(colossus.fight_begin(H) == nil)
        stage("first-fight")
        wait(60 * plan.first_fight)
        colossus.fight_end(H)
        if not plan.same then
            colossus.despawn(H)
            while colossus.state(H) ~= "gone" do coroutine.yield() end
            H = spawn()
        end
    end
    assert(colossus.fight_begin(H) == nil)
    began = tick
    stage("fight-begun")
    say("delay %d s, then the grip and the stabs", DELAY)
    for k = 1, DELAY do
        wait(60)
        local p = player()
        say("idle %d s: player %s hp %.1f, life %.2f, %s", k, p.mode, p.hp, colossus.life(H), points())
    end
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
    say("gripped group %d at %.1f s into the fight, %.2f above the ground; %s", held, (tick - began) / 60,
        clearance(), points())
    local stabs = 0
    -- plan.low_first: one stab where the grip from the ground caught, before the climb.
    if plan.low_first then
        stabs = 1
        stab(stabs, 120)
    end
    -- The point is the group held once clear of the ground; a fall regrabs from the ground and climbs again.
    local function getClear()
        if not colossus.player_on(H) then
            colossus.press("", 0)
            wait(120)
            assert(gripFromGround(), "no grip from the ground after a fall")
        end
        local ok = climbClear(CLEAR)
        _, held = colossus.player_on(H)
        say("climbed %s: group %s, %.2f above the ground", ok and "clear" or "short", tostring(held), clearance())
        colossus.weak_define(H, colossus.weak_state(H, 1) > 0.01 and 1 or 2, { groups = { held } })
    end
    getClear()
    while not defeatedAt and stabs < MAX_STABS do
        if colossus.weak_state(H, 1) <= 0.01 then colossus.weak_define(H, 2, { groups = { held } }) end
        stabs = stabs + 1
        stab(stabs, 120)
        if not defeatedAt and (not colossus.player_on(H) or clearance() < CLEAR) then getClear() end
    end
    colossus.press("", 0)
    if defeatedAt then
        say("RESULT killed in %d stabs", stabs)
        stage("done")
    else
        say("RESULT not killed after %d stabs, life %.2f", stabs, colossus.life(H))
        stage("failed")
    end
end

local co = coroutine.create(main)
colossus.on_defeated(function(h)
    defeatedAt = tick
    say("on_defeated(%d) at tick %d", h, tick)
end)
mod.on_tick(function()
    tick = tick + 1
    if coroutine.status(co) ~= "suspended" then return end
    local ok, err = coroutine.resume(co)
    if not ok then
        say("FAILED: %s", tostring(err))
        stage("failed")
    end
end)
