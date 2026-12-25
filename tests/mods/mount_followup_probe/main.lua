-- Headless test of the mount follow-ups: Agro ridden first as the
-- control (walk, gallop), the box mount (box_mount's group, built into this folder's groups/ by its make_mod.py) at a
-- walk (one kick), a left and a right turn at a walk, the stop from a walk and from the gallop (stick back); Agro ridden again
-- after agro.unmount (her bridle back); the box with bridle = true; Celosia's gallop. Run with AOM_MOUNT_SEAT_TRACE=1
-- for the per-frame seat and travel lines and the bridle lines. Test aids: colossus.place_player, agro.place,
-- colossus.press, colossus.sticks. Nothing tops up grip or life.
-- In play, not the title's attract demo (whose player also stands in DEFAULT): the game clock runs, the demo bit is
-- clear.
local function inPlay()
    return mem.read_u32(mem.cell_info("vschedGameTimeExec").address) == 1 and
        mem.read_u32(mem.cell_info("__gameMode").address) & 1 == 0
end
local tick = 0

local CELOSIA = {
    uma_stand1 = "stand", uma_walk_start = "walk_start", uma_walk = "walk_1", uma_walk_stop = "walk_1_end",
    uma_run_n_start = "walk_2", uma_run_n = "walk_2", uma_run_n_stop = "walk_2_end", uma_run_n_from_walk = "walk_2",
    uma_run_start = "run_from_walk2", uma_run = "run", uma_run2 = "run", uma_run_from_run_n = "run_from_walk2",
    uma_run_stop1 = "run_end", uma_run_stop2 = "run_end", uma_run_stop3 = "run_end",
}
local BOX_GAITS = { idle = "idle", walk = "walk", canter = "canter", gallop = "gallop", stop = "stop",
    turn_l = "turn_l", turn_r = "turn_r" }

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
    say("%s: mount obj %d at %.2f %.2f %.2f yaw %.1f speed %.3f riding %s | player %s at %.2f %.2f %.2f, %.2f away",
        label, a.obj, a.x, a.y, a.z, a.yaw, a.speed, tostring(a.riding), a.player_mode, p.x, p.y, p.z, dist(a, p))
    return a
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
local function toField()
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
    local fy = colossus.terrain(0, fx, fz) or player().y
    agro.place(fx, fy + 1, fz, bestYaw)
    wait(90)
    agroLine("on the field")
    return mountUp()
end
local function travel(who, gait, n)
    local a = agro.state()
    wait(n)
    local b = agro.state()
    say("TRAVEL %s %s: %.4f per tick over %d ticks (controller speed %.3f)", who, gait, dist(a, b) / n, n, b.speed)
end
local function phase(who, tier)
    say("PHASE %s %s tick=%d", who, tier, tick)
end
-- The stick pulled back (the horse's brake; let go, a gallop only eases to a canter): the mount's speed every 15
-- ticks until it stands (speed 0) or n ticks pass, then the stick let go.
local function stop(who, label, n)
    colossus.sticks { lx = 0, ly = 1, ticks = n }
    phase(who, label)
    for i = 1, n // 15 do
        wait(15)
        local a = agro.state()
        say("STOP %s %s +%d: speed %.3f yaw %.1f", who, label, i * 15, a.speed, a.yaw)
        if a.speed == 0 and i > 2 then break end
    end
    colossus.sticks { lx = 0, ly = 0, ticks = 1 }
    wait(30)
    agroLine(who .. " after " .. label)
end

local function ride(who, full)
    colossus.sticks { lx = 0, ly = 0, ticks = 120 }
    wait(150)
    colossus.sticks { ly = -1, ticks = 2000 }
    phase(who, "walk")
    colossus.press("cross", 4)  -- one kick: the horse sets off at a walk (the stick alone only steers)
    wait(140)
    travel(who, "walk", 60)
    if full then
        local a0 = agro.state()
        phase(who, "turn_l at a walk")
        colossus.sticks { lx = -0.7, ly = -0.7, ticks = 120 }
        wait(120)
        local a1 = agro.state()
        say("TURN %s left at a walk: yaw %.1f -> %.1f, speed %.3f", who, a0.yaw, a1.yaw, a1.speed)
        phase(who, "turn_r at a walk")
        colossus.sticks { lx = 0.7, ly = -0.7, ticks = 120 }
        wait(120)
        local a2 = agro.state()
        say("TURN %s right at a walk: yaw %.1f -> %.1f, speed %.3f", who, a1.yaw, a2.yaw, a2.speed)
        colossus.sticks { ly = -1, ticks = 60 }
        wait(60)
        stop(who, "stop from a walk", 240)
        colossus.sticks { ly = -1, ticks = 2000 }
        colossus.press("cross", 4)
        wait(60)
    end
    phase(who, "gallop")
    for _ = 1, 12 do
        colossus.press("cross", 4)
        wait(20)
    end
    for _ = 1, 3 do
        colossus.press("cross", 4)
        travel(who, "gallop", 20)
    end
    phase(who, "gallop-held")
    travel(who, "gallop-held", 60)
    if full or who == "agro" then
        stop(who, "stop from a gallop", 750)
    else
        colossus.sticks { lx = 0, ly = 0, ticks = 1 }
        wait(150)
    end
    phase(who, "end")
    colossus.press("triangle", 4)
    wait(150)
    agroLine(who .. " dismounted")
end

local function mountState(label)
    local m = agro.mount_state()
    say("%s: mount %s %s obj %s mapped %s held %s of %s horse motions, %s of the character's, seat node %s",
        label, m.state, tostring(m.object or m.reason), tostring(m.obj), tostring(m.mapped), tostring(m.held),
        tostring(m.horse_motions), tostring(m.motions), tostring(m.seat_node))
    return m
end
local function waitMount(want)
    local m
    for _ = 1, 2400 do
        coroutine.yield()
        m = agro.mount_state()
        if m.state == want or m.state == "failed" then break end
    end
    return m
end
local function try(who, args, full, rideIt)
    local ok, err = pcall(agro.mount, args)
    say("agro.mount %s: %s %s", who, tostring(ok), tostring(err))
    local m = waitMount("ready")
    mountState(who .. " after mount")
    if m.state ~= "ready" then return false end
    if rideIt then
        if toField() then
            ride(who, full)
        else
            say("%s: not mounted", who)
        end
    else
        wait(60)
    end
    agro.unmount()
    m = waitMount("off")
    say("%s unmounted: %s", who, m.state)
    wait(60)
    return true
end
local function rideAgro(label)
    mountState(label)  -- with AOM_MOUNT_SEAT_TRACE, turns the trace's hooks on for Agro
    if toField() then
        ride(label, false)
    else
        say("%s: not mounted", label)
    end
end

local function main()
    stage("start")
    local steady = 0
    while steady < 300 do
        local ok, p = pcall(player)
        local st = creatures.state()
        steady = (ok and p.mode == "DEFAULT" and p.hp > 0 and inPlay() and agro.state() ~= nil and st.active and not st.locked
            and st.areas > 0) and steady + 1 or 0
        coroutine.yield()
    end
    stage("in-play")
    rideAgro("agro")
    local box = { group = "box_mount", object = "BOXMOUNT_P", gaits = BOX_GAITS, seat = "Bone_OP_g" }
    if not try("box", box, true, true) then stage("failed") return end
    rideAgro("agro-again")
    try("box-bridle", { group = "box_mount", object = "BOXMOUNT_P", gaits = BOX_GAITS, seat = "Bone_OP_g",
        bridle = true }, false, false)
    try("celosia", { object = "LEO", stage = 278, motion_stage = 260, map = CELOSIA, seat = "Bone_KOSI",
        seat_offset = { 0, 0.4, 0 } }, false, true)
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
