-- Headless test of a colossus as the mount, driven on its own motions:
-- Agro first as the control, then Cenobia with control = "colossus", each ridden from the pad with the same inputs on
-- the open field east of the shrine: the stick to walk, a kick to run, turns at a run, the stick let go, pulled back to
-- a stop and to backing up, spot turns, a walk with turns, the charge button, a stop, a dismount. Then Cenobia's charge
-- at an added pillar (RUINS_WALL_C of her ruins, stage 364), a whistle from 30 away, and agro.unmount. Run with
-- AOM_MOUNT_SEAT_TRACE=1: the game side logs "[mod-mount] drive", "feet", "rider-pose" and "seat-tick" lines; this
-- probe logs "PHASE <who> <phase> tick=" and an "st" line every 5 ticks.
-- probe_config.lua may return { agro = bool, cenobia = bool, real_size = bool, charge = bool, boss = bool, buttons =
-- bool, cams = bool }: boss only arms the trace and waits (with --boss cenobia: "[mod-mount] boss-tick" lines of her
-- own fight); real_size first tries mounting her at scale 1; buttons (default on) presses each button the riding
-- layouts leave free on Agro, at a stand and at a walk, with Circle as the control; cams (for AOM_SHOT_FRAMES runs in a
-- hidden window) puts the workbench's free camera on her ride: on her face from the front and the side, beside the reins
-- (her mouth and his hands in view, and close up), above her neck, behind the rider, behind her head, at the mount and
-- the dismount and beside the charge's line. stand_long: the ticks of the long stand (default 900), the rider's rest.
-- Test aids: colossus.place_player, agro.place, colossus.press, colossus.sticks, placed.add. Nothing tops up grip or life.
-- In play, not the title's attract demo (whose player also stands in DEFAULT): the game clock runs, the demo bit is
-- clear.
local function inPlay()
    return mem.read_u32(mem.cell_info("vschedGameTimeExec").address) == 1 and
        mem.read_u32(mem.cell_info("__gameMode").address) & 1 == 0
end
local tick = 0
local playerApi = player -- the player table (player.get), before the local player() below hides it
local okCfg, CFG = pcall(require, "probe_config")
if not okCfg or type(CFG) ~= "table" then
    CFG = { agro = true, cenobia = true, real_size = true, charge = true }
end
-- Cenobia's spec: a copy of mods_examples/cenobia_mount/cenobia_drive.lua.
local CEN_SPEC = require("cenobia_drive")
local function cenSpec()
    local t = {}
    for k, v in pairs(CEN_SPEC) do t[k] = v end
    return t
end
local PILLAR, PILLAR_STAGE = "RUINS_WALL_C", 364 -- a wall of her ruins (C2_SUB_COMMON_LAYOUT, disc group 250)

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
local current, phaseName = nil, "-"
-- The free camera's views of her ride, by phase: what it looks at (her face, the middle of the reins between her mouth
-- and the rider's hands, her head, her back, or ahead of her) and from where (side, up, forward from that point, along
-- her drawn body: from her node KOSI to her node HEAD, agro.node).
local camMode = nil
local CAM_VIEWS = {
    reins = { at = "reins", from = { 4.2, 0.9, 0.0 } },         -- beside the reins, her mouth and his hands in view
    reins_l = { at = "reins", from = { -4.2, 0.9, 0.0 } },      -- the same from her left
    reins_near = { at = "reins", from = { 2.0, 0.5, 0.0 } },     -- the reins close up from her right
    neck_above = { at = "neck", from = { 0.7, 2.4, 0.3 } },      -- above her neck, looking down on the reins
    behind_rider = { at = "neck", from = { 0.0, 1.4, -3.2 } },   -- behind the rider, over his shoulders
    face_front = { at = "face", from = { 0.8, 0.4, 3.2 } },     -- on her face, from the front
    face_side = { at = "face", from = { 3.0, 0.3, 0.3 } },      -- on her face and mouth, from the side
    eyes_behind = { at = "head", from = { 0.0, 2.2, -3.4 } },   -- behind her head, over the rider
    rider = { at = "seat", from = { 4.5, 1.0, 0.0 } },          -- the mount and the dismount
    charge = { at = "ahead", from = { 7.0, 2.5, -2.0 } },       -- beside her line to the wall
}
local CAM_PHASES = { ["stick-forward"] = "reins_near", ["kick-1"] = "neck_above", ["kick-2"] = "behind_rider",
    ["kicks"] = "reins_l", ["run-held"] = "reins_near", ["run-turn-l"] = "neck_above", ["run-turn-r"] = "behind_rider",
    ["let-go"] = "reins", ["pull-back"] = "reins_near", ["after-pull"] = "neck_above", ["stick-back"] = "face_side",
    ["stand"] = "face_front", ["spot-turn-l"] = "neck_above", ["spot-turn-r"] = "behind_rider",
    ["stand-long"] = "reins_near", ["stand-2"] = "face_side", ["walk-again"] = "behind_rider",
    ["walk-turn-l"] = "neck_above", ["walk-turn-r"] = "reins_l", ["charge-button"] = "reins_near",
    ["stop"] = "face_front", ["rest"] = "face_side", ["dismount"] = "rider", ["mount"] = "rider",
    ["charge-start"] = "charge", ["charging"] = "behind_rider", ["charge-after"] = "charge" }
local function camTick()
    local view = CAM_VIEWS[camMode]
    local hx, hy, hz = agro.node("Bone_HEAD")
    local kx, ky, kz = agro.node("Bone_KOSI")
    if not view or not hx or not kx then return end
    local dx, dz = hx - kx, hz - kz
    local dl = math.max(math.sqrt(dx * dx + dz * dz), 1e-3)
    local fx, fz = dx / dl, dz / dl
    local rx, rz = fz, -fx
    -- Her face is forward of and below her head node, her mouth more so (the bridle trace: the corners of her mouth
    -- 0.5 forward of and 0.65 under it); the rider's hands are just under his root.
    local p = player()
    if view.at == "face" then
        hx, hy, hz = hx + 0.3 * fx, hy - 0.35, hz + 0.3 * fz
    elseif view.at == "reins" then
        hx, hy, hz = (hx + 0.5 * fx + p.x) / 2, (hy - 0.65 + p.y - 0.15) / 2, (hz + 0.5 * fz + p.z) / 2
    elseif view.at == "seat" then
        hx, hy, hz = kx, ky, kz
    elseif view.at == "neck" then
        hx, hy, hz = (hx + kx) / 2, (hy + ky) / 2 + 0.3, (hz + kz) / 2
    elseif view.at == "ahead" then
        hx, hz = hx + 3.5 * fx, hz + 3.5 * fz
    end
    local f = view.from
    local cx, cy, cz = hx + f[1] * rx + f[3] * fx, hy + f[2], hz + f[1] * rz + f[3] * fz
    local look = math.deg(math.atan(hx - cx, hz - cz))
    local pitch = math.deg(math.atan(hy - cy, math.sqrt((hx - cx) ^ 2 + (hz - cz) ^ 2)))
    workbench.camera { x = cx, y = cy, z = cz, yaw = look, pitch = pitch }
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
local function mountState(label)
    local m = agro.mount_state()
    say("%s: mount %s %s obj %s mapped %s held %s of %s, %s of the character's, seat node %s", label, m.state,
        tostring(m.object or m.reason), tostring(m.obj), tostring(m.mapped), tostring(m.held),
        tostring(m.horse_motions), tostring(m.motions), tostring(m.seat_node))
    return m
end
local phase
local function mountUp(sides)
    phase("mount", "mount")
    for _, side in ipairs(sides or { -1.1, 1.1, -0.8, 0.8, -1.4, 1.4 }) do
        local a = agro.state()
        local yaw = math.rad(a.yaw)
        local rx, rz = math.cos(yaw), -math.sin(yaw)
        local px, pz = a.x + side * rx, a.z + side * rz
        local face = math.deg(math.atan(a.x - px, a.z - pz))
        colossus.place_player(px, (colossus.terrain(0, px, pz) or player().y) + 0.3, pz, face)
        wait(20)
        say("PHASE mount side %.1f tick=%d", side, tick)
        -- Triangle again each half second while he stands there: her stand sways her (and Agro's flank collision on
        -- her nodes) under his forward ray.
        for _ = 1, 8 do
            if player().mode == "DEFAULT" then colossus.press("triangle", 4) end
            wait(30)
            local s = agroLine("mount side " .. side)
            if s and s.riding then return true end
        end
    end
    return false
end
local FIELD = { x = 110, z = -230 }
local fieldYaw = 90
local function findField()
    colossus.place_player(FIELD.x, (colossus.terrain(0, FIELD.x, FIELD.z) or player().y) + 1.5, FIELD.z, 90)
    wait(300)
    local best = 1e9
    for k = 0, 15 do
        local ang = k * math.pi / 8
        local y0 = colossus.terrain(0, FIELD.x, FIELD.z)
        local worst = 0
        for d = 10, 160, 10 do
            local y1 = colossus.terrain(0, FIELD.x + d * math.sin(ang), FIELD.z + d * math.cos(ang))
            if not y0 or not y1 then worst = 1e9 break end
            worst = math.max(worst, math.abs(y1 - y0))
            y0 = y1
        end
        if worst < best then best, fieldYaw = worst, math.deg(ang) end
    end
    say("field run: yaw %.1f, largest 10-unit rise %.2f", fieldYaw, best)
end
local function toField(sides)
    colossus.place_player(FIELD.x, (colossus.terrain(0, FIELD.x, FIELD.z) or player().y) + 1.5, FIELD.z, 90)
    wait(60)
    local fy = colossus.terrain(0, FIELD.x, FIELD.z) or player().y
    agro.place(FIELD.x, fy + 1, FIELD.z, fieldYaw)
    wait(90)
    agroLine("on the field")
    return mountUp(sides)
end
function phase(who, name)
    phaseName = name
    say("PHASE %s %s tick=%d", who, name, tick)
    if CFG.cams then
        local want = CAM_PHASES[name]
        if (want ~= nil) ~= (camMode ~= nil) then pcall(workbench.free_camera, want ~= nil) end
        camMode = want
    end
end
local function hold(who, name, sticks, n, press)
    phase(who, name)
    colossus.sticks { lx = sticks[1], ly = sticks[2], ticks = n }
    if press then colossus.press(press, 4) end
    wait(n)
end

-- The rider's motions and modes over n ticks after a press of the button ("none": no press, the control window).
local function survey(who, where, button, n)
    if where ~= "charge-button" then phase(who, "button-" .. button .. "-" .. where) end
    local p0 = playerApi.get()
    if button ~= "none" then colossus.press(button, 4) end
    local seen, order, modes, morder, first = {}, {}, {}, {}, nil
    for k = 1, n do
        coroutine.yield()
        local pv = playerApi.get()
        if not seen[pv.motion] then seen[pv.motion], order[#order + 1] = true, pv.motion end
        if not modes[pv.mode] then modes[pv.mode], morder[#morder + 1] = true, pv.mode end
        if not first and (pv.motion ~= p0.motion or pv.mode ~= p0.mode) then first = k end
    end
    say("button %s %s at %s: rider %s -> %s | mode %s -> %s | first change +%s", who, button, where, p0.motion,
        table.concat(order, ","), p0.mode, table.concat(morder, ","), tostring(first or "-"))
end
-- Circle (the action button) second: its reaction resets the rider's idle time before the free candidates.
local SURVEY = { "none", "circle", "l3", "r3", "up", "down" }
local CHARGE_BUTTON = (CEN_SPEC.charge and CEN_SPEC.charge.button) or "circle"

-- The same inputs for every mount (the stick forward is ly = -1).
local function ride(who)
    current = who
    wait(60) -- a kick in the first ticks after mounting is not taken on Agro
    hold(who, "stick-forward", { 0, -1 }, 240)
    phase(who, "kick-1")
    colossus.sticks { lx = 0, ly = -1, ticks = 2000 }
    colossus.press("cross", 4)
    wait(240)
    phase(who, "kick-2")
    colossus.press("cross", 4)
    wait(240)
    phase(who, "kicks")
    for _ = 1, 6 do
        colossus.press("cross", 4)
        wait(20)
    end
    hold(who, "run-held", { 0, -1 }, 180)
    hold(who, "run-turn-l", { -1, -0.6 }, 150)
    hold(who, "run-turn-r", { 1, -0.6 }, 150)
    hold(who, "let-go", { 0, 0 }, 180)
    hold(who, "pull-back", { 0, 1 }, 60)
    hold(who, "after-pull", { 0, -1 }, 180)
    hold(who, "stick-back", { 0, 1 }, 420)
    hold(who, "stand", { 0, 0 }, 120)
    if who == "agro" and CFG.buttons ~= false then
        -- The buttons the riding layouts leave free, each pressed once at a stand (Circle, the action button, the
        -- control that the instrument sees a reaction).
        for _, b in ipairs(SURVEY) do survey(who, "stand", b, 70) end
    end
    hold(who, "spot-turn-l", { -1, 0 }, 150)
    hold(who, "spot-turn-r", { 1, 0 }, 150)
    -- A long stand with the stick let go: the rider's rest at a stand, then the walk that ends it.
    hold(who, "stand-long", { 0, 0 }, CFG.stand_long or 900)
    hold(who, "stand-2", { 0, 0 }, 90)
    hold(who, "walk-again", { 0, -1 }, 240, who == "agro" and "cross" or nil)
    if who == "agro" and CFG.buttons ~= false then
        colossus.sticks { lx = 0, ly = -1, ticks = 70 * #SURVEY }
        for _, b in ipairs(SURVEY) do survey(who, "walk", b, 70) end
    end
    hold(who, "walk-turn-l", { -1, -1 }, 150)
    hold(who, "walk-turn-r", { 1, -1 }, 150)
    phase(who, "charge-button")
    colossus.sticks { lx = 0, ly = -1, ticks = 240 }
    survey(who, "charge-button", CHARGE_BUTTON, 240)
    agroLine(who .. " after the charge button")
    hold(who, "stop", { 0, 1 }, 200)
    hold(who, "rest", { 0, 0 }, 120)
    phase(who, "dismount")
    current = nil
    colossus.press("triangle", 4)
    wait(150)
    agroLine(who .. " dismounted")
end

-- Her charge at a wall of her ruins: put 8 ahead of her on the field (her charge in her fight covers about 10-15 at
-- her size, 7-11 at the mount's), then the charge button.
local function chargeTest()
    -- On the field's flattest run, so nothing but the wall stands in her way.
    colossus.place_player(FIELD.x, (colossus.terrain(0, FIELD.x, FIELD.z) or player().y) + 1.5, FIELD.z, fieldYaw)
    wait(60)
    agro.place(FIELD.x, (colossus.terrain(0, FIELD.x, FIELD.z) or player().y) + 1, FIELD.z, fieldYaw)
    wait(90)
    local a = agro.state()
    local yaw = math.rad(a.yaw)
    local fx, fz = math.sin(yaw), math.cos(yaw)
    local px, pz = a.x + 8 * fx, a.z + 8 * fz
    local py = player().y -- he stands on the ground beside her (the live ray can find a layer under it)
    local okAdd, id = pcall(placed.add, { object = PILLAR, stage = PILLAR_STAGE, x = px, y = py, z = pz,
        yaw = math.deg(yaw) + 90 })
    say("pillar %s: %s %s at %.2f %.2f %.2f", PILLAR, tostring(okAdd), tostring(id), px, py, pz)
    wait(240)
    for _, o in ipairs(placed.added()) do
        say("added %s %s state %s broken %s", tostring(o.id), tostring(o.object), tostring(o.state), tostring(o.broken))
    end
    if not mountUp() then
        say("charge: not mounted")
        return
    end
    current = "charge"
    wait(60)
    hold("charge", "charge-start", { 0, -1 }, 30, CHARGE_BUTTON)
    hold("charge", "charging", { 0, -1 }, 330)
    hold("charge", "charge-after", { 0, 0 }, 180)
    local b = agro.state()
    say("charge: she is %.2f along her line from the start (the wall at 8), %.2f aside",
        (b.x - a.x) * fx + (b.z - a.z) * fz, (b.x - a.x) * fz - (b.z - a.z) * fx)
    for _, o in ipairs(placed.added()) do
        say("after the charge: %s %s state %s broken %s", tostring(o.id), tostring(o.object), tostring(o.state),
            tostring(o.broken))
    end
    phase("charge", "dismount")
    current = nil
    colossus.press("triangle", 4)
    wait(150)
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
local function unmount(who)
    agro.unmount()
    local m = waitMount("off")
    say("%s unmounted: %s", who, m.state)
    wait(60)
end
local function whistle()
    -- Her on the field's flat run facing away from him, him 30 along it.
    local yaw = math.rad(fieldYaw)
    local px, pz = FIELD.x + 30 * math.sin(yaw), FIELD.z + 30 * math.cos(yaw)
    -- Him there first, high, so the ground streams in under him; then on it.
    colossus.place_player(px, player().y + 3, pz, fieldYaw + 180)
    wait(120)
    local fy = colossus.terrain(0, FIELD.x, FIELD.z) or player().y
    colossus.place_player(px, (colossus.terrain(0, px, pz) or player().y) + 0.5, pz, fieldYaw + 180)
    agro.place(FIELD.x, fy + 1, FIELD.z, fieldYaw + 180)
    wait(90)
    phase("whistle", "call")
    current = "whistle"
    local ok, err = pcall(agro.call)
    say("agro.call: %s %s", tostring(ok), tostring(err))
    for k = 1, 16 do
        wait(30)
        local s = agroLine("whistle +" .. (k * 30))
        if s and dist(s, player()) < 6 and k > 4 then break end
    end
    current = nil
end

local function main()
    stage("start")
    local steady = 0
    while steady < 300 do
        local ok, p = pcall(player)
        local st = creatures.state()
        steady = (ok and p.mode == "DEFAULT" and p.hp > 0 and inPlay() and (CFG.boss or agro.state() ~= nil) and st.active and
            not st.locked) and steady + 1 or 0
        coroutine.yield()
        if CFG.boss then agro.mount_state() end
    end
    stage("in-play")
    mountState("before") -- with AOM_MOUNT_SEAT_TRACE, arms the game side's traces for Agro too
    if CFG.boss then
        for _ = 1, CFG.boss_ticks or 6000 do
            coroutine.yield()
        end
        stage("done")
        return
    end
    findField()
    local okBad, errBad = pcall(agro.mount, { object = "CERBERUS", stage = 281, motion_stage = 263, control = "trot" })
    say("refused control: %s %s", tostring(okBad), tostring(errBad))
    if CFG.agro then
        if toField() then ride("agro") else say("agro: not mounted") end
    end
    if CFG.cenobia then
        if CFG.real_size then
            local spec = cenSpec()
            spec.scale = 1
            say("agro.mount real size: %s", tostring(pcall(agro.mount, spec)))
            local m = waitMount("ready")
            mountState("real size")
            if m.state == "ready" then
                say("real size: %s", toField({ -1.1, 1.1, -1.4, 1.4, -1.8, 1.8 }) and "mounted" or "not mounted")
                if agro.state() and agro.state().riding then
                    colossus.press("triangle", 4)
                    wait(150)
                end
            end
            unmount("real size")
        end
        local ok, err = pcall(agro.mount, cenSpec())
        say("agro.mount cenobia: %s %s", tostring(ok), tostring(err))
        local m = waitMount("ready")
        mountState("cenobia after mount")
        if m.state == "ready" then
            if toField() then ride("cenobia") else say("cenobia: not mounted") end
            if CFG.charge then chargeTest() end
            whistle()
        end
        unmount("cenobia")
        agroLine("Agro back")
    end
    stage("done")
end

local co = coroutine.create(main)
mod.on_tick(function()
    tick = tick + 1
    if camMode then pcall(camTick) end
    if current and tick % 5 == 0 then
        local a = agro.state()
        if a then
            say("st %s %s %d: %.3f %.3f %.3f yaw %.2f speed %.3f mode %s", current, phaseName, tick, a.x, a.y, a.z,
                a.yaw, a.speed, a.player_mode)
        end
    end
    if coroutine.status(co) ~= "suspended" then return end
    local ok, err = coroutine.resume(co)
    if not ok then
        say("FAILED: %s", tostring(err))
        stage("failed")
    end
end)
