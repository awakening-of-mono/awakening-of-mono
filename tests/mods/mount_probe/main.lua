-- Headless test of agro.mount from a New Game at the shrine: Celosia in
-- Agro's place, whistled for, mounted, ridden, dismounted, a colossus brain testing PlayerRidingHorse, Agro back.
-- Each stage logs "STAGE <name>". Test aids: colossus.place_player, agro.place (the ride is on the open field east of
-- the shrine, facing its flattest run), colossus.press, colossus.sticks.
-- In play, not the title's attract demo (whose player also stands in DEFAULT): the game clock runs, the demo bit is
-- clear.
local function inPlay()
    return mem.read_u32(mem.cell_info("vschedGameTimeExec").address) == 1 and
        mem.read_u32(mem.cell_info("__gameMode").address) & 1 == 0
end
local tick = 0

-- Horse motion (the part of horse_A_<name>.anb after "horse_A_") -> Celosia's (after "leo_A_").
local CELOSIA = {
    uma_stand1 = "stand", uma_stand2 = "stand", uma_stand3 = "stand", uma_stand4 = "stand", uma_stand5 = "stand",
    uma_stand1_active1 = "stand", uma_stand1_active2 = "stand", uma_stand1_player = "stand",
    uma_back_start = "back_start", uma_back = "back", uma_back_stop = "back_end",
    uma_walk_start = "walk_start", uma_walk = "walk_1", uma_walk_stop = "walk_1_end",
    uma_run_n_start = "walk_2", uma_run_n = "walk_2", uma_run_n_stop = "walk_2_end", uma_run_n_from_walk = "walk_2",
    uma_run_start = "run_from_walk2", uma_run = "run", uma_run2 = "run", uma_run_from_run_n = "run_from_walk2",
    uma_run_stop1 = "run_end", uma_run_stop2 = "run_end", uma_run_stop3 = "run_end",
    uma_run_stop_r = "run_end", uma_run_stop_l = "run_end", uma_run_stop_wall_r = "run_end",
    uma_run_stop_wall_l = "run_end", uma_run_wall_r = "run", uma_run_wall_l = "run", uma_run_turn = "quickturn_r",
    uma_run_dash_1 = "run", uma_run_dash_2 = "run", uma_run_dash_r1 = "run", uma_run_dash_r2 = "run",
    uma_run_dash_l1 = "run", uma_run_dash_l2 = "run",
    uma_turn_r_start = "turn_r_start", uma_turn_l_start = "turn_l_start", uma_turn_r = "turn_r_1", uma_turn_l = "turn_l_1",
    uma_turn_r_single_start = "quickturn_r_start", uma_turn_r_single = "quickturn_r",
    uma_turn_r_single_end = "quickturn_r_end", uma_turn_l_single_start = "quickturn_l_start",
    uma_turn_l_single = "quickturn_l", uma_turn_l_single_end = "quickturn_l_end",
    uma_turn_r_acute = "turn_r_acute", uma_turn_l_acute = "turn_l_acute",
    uma_turn_r_walk = "turn_r_from_walk_1", uma_turn_l_walk = "turn_l_from_walk_1",
    uma_turn_r_walk_single = "quickturn_r_stand", uma_turn_l_walk_single = "quickturn_l_stand",
    uma_jump_over_start = "jump_start", uma_jump_over = "jump", uma_jump_over_fall = "jump_fall",
    uma_jump_land = "jump_land", uma_fall = "fall", uma_down = "fall", uma_down_fall = "fall",
    uma_down_land = "jump_land_stop", uma_neigh = "shake", uma_restive = "shake", uma_surprise = "shake",
    uma_dislike = "shake",
    add_horse_turn_r_start1 = "add_walk_turn_r_start", add_horse_turn_r_start2 = "add_walk_turn_r_start",
    add_horse_turn_r_loop = "add_walk_turn_r_loop", add_horse_turn_r_stop = "add_walk_turn_r_end",
    add_horse_turn_l_start1 = "add_walk_turn_l_start", add_horse_turn_l_start2 = "add_walk_turn_l_start",
    add_horse_turn_l_loop = "add_walk_turn_l_loop", add_horse_turn_l_stop = "add_walk_turn_l_end",
    add_horse_turn_r_run_start = "add_walk_turn_r_start", add_horse_turn_r_run_loop = "add_walk_turn_r_loop",
    add_horse_turn_r_run_stop = "add_walk_turn_r_end", add_horse_turn_l_run_start = "add_walk_turn_l_start",
    add_horse_turn_l_run_loop = "add_walk_turn_l_loop", add_horse_turn_l_run_stop = "add_walk_turn_l_end",
}

local function say(fmt, ...)
    log.info(string.format("[mount-probe] " .. fmt, ...))
end
local function stage(name)
    say("STAGE %s tick=%d", name, tick)
end
local function wait(n)
    for _ = 1, n do coroutine.yield() end
end
local function player()
    local x, y, z, yaw, hp, grip, mode = colossus.player()
    return { x = x, y = y, z = z, yaw = yaw, mode = mode, hp = hp }
end
local function dist(a, b)
    return math.sqrt((a.x - b.x) ^ 2 + (a.z - b.z) ^ 2)
end
local function agroLine(label)
    local a = agro.state()
    if not a then
        say("%s: no mount in the world", label)
        return nil
    end
    local p = player()
    say("%s: mount obj %d at %.2f %.2f %.2f yaw %.1f speed %.3f riding %s called %s stand_by %s life %.1f | player %s at %.2f %.2f %.2f, %.2f away, %.2f above",
        label, a.obj, a.x, a.y, a.z, a.yaw, a.speed, tostring(a.riding), tostring(a.called), tostring(a.stand_by),
        a.life, a.player_mode, p.x, p.y, p.z, dist(a, p), p.y - a.y)
    return a
end
local function mountState(label)
    local m = agro.mount_state()
    say("%s: mount %s %s obj %s mapped %s held %s of %s horse motions, %s of the character's, seat node %s",
        label, m.state, tostring(m.object or m.reason), tostring(m.obj), tostring(m.mapped), tostring(m.held),
        tostring(m.horse_motions), tostring(m.motions), tostring(m.seat_node))
    return m
end
local function groundSpot(p, r, tol)
    for k = 0, 15 do
        local ang = k * math.pi / 8
        local x, z = p.x + r * math.sin(ang), p.z + r * math.cos(ang)
        local y = colossus.terrain(0, x, z)
        if y and math.abs(y - p.y) < tol then return x, y, z end
    end
end
local function mountUp()
    for _, side in ipairs({ -1.1, 1.1, -0.8, 0.8, -1.4, 1.4 }) do
        local a = agro.state()
        local yaw = math.rad(a.yaw)
        local rx, rz = math.cos(yaw), -math.sin(yaw)
        local px, pz = a.x + side * rx, a.z + side * rz
        local face = math.deg(math.atan(a.x - px, a.z - pz))
        colossus.place_player(px, player().y + 0.5, pz, face)
        wait(20)
        colossus.press("triangle", 4)
        for _ = 1, 8 do
            wait(30)
            local s = agroLine("mount side " .. side)
            if s and s.riding then return true end
        end
    end
    return false
end

local function main()
    stage("start")
    local steady = 0
    while steady < 300 do
        local ok, p = pcall(player)
        -- In the world at the shrine: the creature manager runs unlocked with area tables (not the opening's ride).
        local st = creatures.state()
        steady = (ok and p.mode == "DEFAULT" and p.hp > 0 and inPlay() and agro.state() ~= nil and st.active and not st.locked
            and st.areas > 0) and steady + 1 or 0
        coroutine.yield()
    end
    stage("in-play")
    agroLine("agro before")
    mountState("before")

    -- B. Celosia in Agro's place.
    local ok, err = pcall(agro.mount, { object = "LEO", stage = 278, motion_stage = 260, map = CELOSIA,
        seat = "Bone_KOSI", seat_offset = { 0, 0.4, 0 } })
    say("agro.mount: %s %s", tostring(ok), tostring(err))
    local m
    for _ = 1, 2400 do
        coroutine.yield()
        m = agro.mount_state()
        if m.state == "ready" or m.state == "failed" then break end
    end
    mountState("after mount")
    if m.state ~= "ready" then
        stage("failed")
        return
    end
    stage("mounted-in")
    for i = 1, 4 do
        wait(30)
        agroLine("standing +" .. i * 30)
    end
    local again = pcall(agro.mount, { object = "LEO", stage = 278, motion_stage = 260 })
    say("second mount refused: %s", tostring(not again))

    -- Whistle: put it 28 away and call.
    local p = player()
    local ax, ay, az = groundSpot(p, 28, 3)
    say("mount spot: %s", ax and string.format("%.1f %.1f %.1f", ax, ay, az) or "none")
    if ax then agro.place(ax, ay + 1, az, 0) end
    wait(90)
    agroLine("placed")
    agro.call()
    local closest = 1e9
    for i = 1, 30 do
        wait(30)
        local s = agroLine("called +" .. i * 30)
        if s then closest = math.min(closest, dist(s, player())) end
    end
    say("call: came to within %.2f", closest)
    stage("call")

    -- C. Ride, on the open field east of the shrine: the shrine's hall floor and stairs (ground kind 3) hold a horse
    -- to a canter. Test aid: the player and the mount are placed there, the mount facing the flattest run.
    local fx, fz = 110, -230
    colossus.place_player(fx, (colossus.terrain(0, fx, fz) or player().y) + 1.5, fz, 90)
    wait(300)
    local best, bestYaw = 1e9, 90
    for k = 0, 15 do
        local ang = k * math.pi / 8
        local y0 = colossus.terrain(0, fx, fz)
        local worst = 0
        for d = 10, 160, 10 do
            local y1 = colossus.terrain(0, fx + d * math.sin(ang), fz + d * math.cos(ang))
            if not y0 or not y1 then worst = 1e9 break end
            worst = math.max(worst, math.abs(y1 - y0))
            y0 = y1
        end
        if worst < best then best, bestYaw = worst, math.deg(ang) end
    end
    say("field run: yaw %.1f, largest 10-unit rise %.2f", bestYaw, best)
    local fy = colossus.terrain(0, fx, fz) or player().y
    agro.place(fx, fy + 1, fz, bestYaw)
    wait(90)
    agroLine("on the field")
    local riding = mountUp()
    say("mounted: %s", tostring(riding))
    if riding then
        -- Stick forward, then a kick (cross, 4 ticks) every 20 ticks (three kicks a second hold the gallop), then
        -- no kicks for the last 240 ticks.
        colossus.sticks { ly = -1, ticks = 1200 }
        local prev = agro.state()
        local top, topWorld = 0, 0
        for i = 1, 60 do
            if i > 8 and i <= 48 then colossus.press("cross", 4) end
            wait(20)
            local s = agroLine("ride +" .. i * 20)
            if s and prev then
                local v = math.sqrt((s.x - prev.x) ^ 2 + (s.z - prev.z) ^ 2) / 20
                top, topWorld = math.max(top, s.speed), math.max(topWorld, v)
                say("ride +%d: %.3f per tick over the ground", i * 20, v)
            end
            prev = s
        end
        say("ride: top speed %.3f, top ground speed %.3f per tick", top, topWorld)
        colossus.sticks { ly = 0, ticks = 1 }
        wait(150)
        agroLine("stick released")
        stage("ride")

        -- PlayerRidingHorse on a mod colossus's brain.
        local rp = player()
        local cx, _, cz = groundSpot(rp, 70, 6)
        local okSpawn, h = pcall(colossus.spawn, { stage = 221, object = "DORMIN_P", x = cx or rp.x + 70,
            z = cz or rp.z, scale = 3, feet = { 2, 4, 6, 8 } })
        say("colossus spawn: %s %s", tostring(okSpawn), tostring(h))
        if okSpawn then
            local st, why
            for _ = 1, 1200 do
                coroutine.yield()
                st, why = colossus.state(h)
                if st == "ready" or st == "failed" then break end
            end
            say("colossus %d: %s %s", h, tostring(st), tostring(why))
            if st == "ready" then
                colossus.brain(h, {
                    start = "afoot",
                    motions = { stand = { anim = "stand" }, roar = { anim = "whistle" } },
                    modes = {
                        afoot = { motion = "stand", look = false,
                            go = { { to = "mounted", when = { { "PlayerRidingHorse" } } } } },
                        mounted = { motion = "roar", look = false,
                            go = { { to = "afoot", when = { { "PlayerRidingHorse", expect = false } } } } },
                    },
                })
                for i = 1, 4 do
                    wait(30)
                    say("brain while riding +%d: mode %s", i * 30, tostring(colossus.brain_state(h)))
                end
                colossus.press("triangle", 4)
                for i = 1, 8 do
                    wait(30)
                    local a2 = agroLine("dismount +" .. i * 30)
                    say("brain after dismount +%d: mode %s", i * 30, tostring(colossus.brain_state(h)))
                end
                colossus.brain(h, nil)
            end
            colossus.despawn(h)
            for _ = 1, 600 do
                coroutine.yield()
                if colossus.state(h) == "gone" then break end
            end
        else
            colossus.press("triangle", 4)
            for i = 1, 6 do
                wait(30)
                agroLine("dismount +" .. i * 30)
            end
        end
        stage("dismount")
    end

    -- Agro back.
    agro.unmount()
    for _ = 1, 1200 do
        coroutine.yield()
        if agro.mount_state().state == "off" then break end
    end
    mountState("after unmount")
    wait(60)
    agroLine("agro back")
    stage("done")
end

local co = coroutine.create(main)
mod.on_tick(function()
    tick = tick + 1
    if coroutine.status(co) ~= "suspended" then return end
    local ok, err = coroutine.resume(co)
    if not ok then
        say("FAILED: %s", tostring(err))
        stage("failed")
    end
end)
