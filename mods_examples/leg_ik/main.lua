-- Leg IK sample: an imported fox (groups/leg_fox, built by make_mod.py) walks on the spot on a slope
-- east of the shrine, first with the feet as the motion puts them, then with the game's own leg IK (the data
-- tools/import_gltf.py writes for the map's "ik_legs"), then with the host's foot IK (colossus.foot_ik), then with the
-- Lua solver in ik.lua (colossus.on_pose). Each phase logs every leg's foot height above the ground under it. Then it
-- walks across the field at each speed: the motion's feet alone, the host's foot IK with planted feet stepping with the
-- motion's stride, the same with the reach rule alone, and the game's own leg IK; each logs how far the standing feet
-- slide, whether a knee turns over, and how the body rides.
-- data/settings.json may set "solver" ("game", "host", "lua", "walk" or "all", the default), "ticks" (the length of a
-- phase, default 900), "walk_ticks" (default 600), "walk_reach" (the farthest a walk goes, default 120 units) and
-- "speeds" (world units a second, or "stride": the walk's own stride speed, from colossus.measure_motion; default
-- {4, "stride"}). The walks go the way the ground is most level from the spot.
local IK = require("ik")

local SPOT = { x = 150, z = -234 }   -- open, sloped field east of the shrine (area 44)
local PLAYER = { x = 150, z = -294 }
local SCALE = 3
local WALK_RATE = 0.225
-- --8<-- [start:legs]
-- The Fox's legs on Dormin's node numbers (import/fox_map.json): upper joint, middle joint, foot.
local LEGS = {
    { 2, 3, 4 },    -- left hind: Bone_SUNE_L, Bone_TOE_L, Bone_TUMASAKI_L
    { 6, 7, 8 },    -- right hind
    { 14, 15, 16 }, -- left fore: Bone_JOWA_L, Bone_UDE_L, Bone_HAND_A_L
    { 31, 32, 33 }, -- right fore
}
-- --8<-- [end:legs]
local FEET = { 4, 8, 16, 33 }

local cfg = { solver = "all", ticks = 900, walk_ticks = 600, walk_reach = 120, speeds = { 4, "stride" } }
do
    local ok, saved = pcall(json.load, "settings.json")
    if ok and type(saved) == "table" then
        for k, v in pairs(saved) do cfg[k] = v end
    end
end

local function say(fmt, ...)
    log.info(string.format("[leg_ik] " .. fmt, ...))
end
local function wait(n)
    for _ = 1, n do coroutine.yield() end
end

-- Holds the player above (x, z) until the streamed terrain answers there, then stands them on it.
local function go_to(x, z)
    for i = 1, 1800 do
        colossus.place_player(x, 400, z, 0)
        coroutine.yield()
        if i >= 30 and colossus.terrain(0, x, z) then
            wait(60)
            local y = colossus.terrain(0, x, z)
            if y then
                colossus.place_player(x, y + 1.5, z, 0)
                return y
            end
        end
    end
    error("the ground at (" .. x .. ", " .. z .. ") never streamed in")
end

-- Waits n ticks, logging the motion's frame and the feet's heights every `every` ticks; over the last two thirds,
-- each leg's foot node height above the ground under it (mean, min, max) and its knee's side (the bend axis,
-- cross(upper, lower), against the body's right: the same sign in every phase means the knee bends the same way).
local function watch(h, n, every, phase)
    local st = {}
    for k = 1, #LEGS do st[k] = { sum = 0, lo = 1e9, hi = -1e9, side = 0, n = 0 } end
    for t = 1, n do
        coroutine.yield()
        if t > n / 3 then
            local _, _, _, yaw = colossus.position(h)
            local rx, rz = math.cos(yaw), -math.sin(yaw)
            for k, leg in ipairs(LEGS) do
                local ax, ay, az = colossus.node(h, leg[1])
                local bx, by, bz = colossus.node(h, leg[2])
                local cx, cy, cz = colossus.node(h, leg[3])
                local g = colossus.terrain(h, cx, cz)
                if g then
                    local s = st[k]
                    local d = cy - g
                    s.sum, s.n = s.sum + d, s.n + 1
                    s.lo, s.hi = math.min(s.lo, d), math.max(s.hi, d)
                    local ux, uy, uz = bx - ax, by - ay, bz - az
                    local vx, vy, vz = cx - bx, cy - by, cz - bz
                    s.side = s.side + ((uy * vz - uz * vy) * rx + (ux * vy - uy * vx) * rz)
                end
            end
        end
        if t % every == 0 then
            local name, frame = colossus.motion_state(h)
            local ys = {}
            for k, leg in ipairs(LEGS) do
                local _, y = colossus.node(h, leg[3])
                ys[k] = string.format("%.2f", y)
            end
            say("%s frame %.2f, feet y %s", name, frame, table.concat(ys, " "))
        end
    end
    local _, root_y = colossus.position(h)
    say("RESULT %s body root y %.3f", phase, root_y)
    for k, s in ipairs(st) do
        if s.n > 0 then
            say("RESULT %s leg %d: foot above ground mean %.3f min %.3f max %.3f, knee side %s (%d poses)", phase, k,
                s.sum / s.n, s.lo, s.hi, s.side >= 0 and "+" or "-", s.n)
        end
    end
end

-- --8<-- [start:walk]
-- Walks the body ahead (+Z of its spawn yaw) at `speed` for n ticks, after `settle` ticks in place. Per leg: how fast
-- the foot slides while it stands (its height above its ground within 0.5 of the least of the whole walk), how often
-- the knee turns over (the bend's side against the body's right changes sign), and the body's largest rise or fall in
-- one tick.
local function walk(h, n, settle, phase, speed)
    local x0, _, z0, yaw = colossus.position(h)
    local dx, dz = math.sin(math.rad(yaw)), math.cos(math.rad(yaw))
    local st = {}
    for k = 1, #LEGS do st[k] = { low = 1e9, steps = {}, side = 0, flips = 0, n = 0 } end
    local prev, jump, rise = {}, 0, 0
    local root_prev
    for t = 1, settle + n do
        if t > settle then
            local d = (t - settle) * speed / 60
            colossus.move(h, x0 + dx * d, z0 + dz * d)
        end
        coroutine.yield()
        local _, ry, _, ryaw = colossus.position(h)
        if t > settle and root_prev then
            if cfg.trace and math.abs(ry - root_prev) > 0.1 then
                say("%s tick %d: the body moved %.3f up in one tick", phase, t - settle, ry - root_prev)
            end
            jump = math.max(jump, math.abs(ry - root_prev))
            rise = rise + math.abs(ry - root_prev)
        end
        root_prev = ry
        if cfg.trace and t > settle and t <= settle + 120 and t % 10 == 0 then
            local name, frame, frames = colossus.motion_state(h)
            local ys = {}
            for k, leg in ipairs(LEGS) do
                local fx, fy, fz = colossus.node(h, leg[3])
                ys[k] = string.format("(%.2f %.2f %.2f)", fx, fy, fz)
            end
            say("%s tick %d: %s frame %.2f of %d, feet %s", phase, t - settle, name, frame, frames or -1,
                table.concat(ys, " "))
        end
        local rx, rz = math.cos(math.rad(ryaw)), -math.sin(math.rad(ryaw))
        for k, leg in ipairs(LEGS) do
            local ax, ay, az = colossus.node(h, leg[1])
            local bx, by, bz = colossus.node(h, leg[2])
            local cx, cy, cz = colossus.node(h, leg[3])
            local g = colossus.terrain(h, cx, cz)
            local s = st[k]
            if g and t > settle then
                local above = cy - g
                s.low = math.min(s.low, above)
                local p = prev[k]
                if p then
                    s.steps[#s.steps + 1] = { above = above, slid = math.sqrt((cx - p[1]) ^ 2 + (cz - p[2]) ^ 2) }
                end
                local ux, uy, uz = bx - ax, by - ay, bz - az
                local vx, vy, vz = cx - bx, cy - by, cz - bz
                local side = (uy * vz - uz * vy) * rx + (ux * vy - uy * vx) * rz
                local sg = side >= 0 and 1 or -1
                if s.side ~= 0 and sg ~= s.side then s.flips = s.flips + 1 end
                s.side = sg
                s.n = s.n + 1
            end
            prev[k] = { cx, cz }
        end
    end
    local x1, _, z1 = colossus.position(h)
    say("RESULT %s walked %.2f in %d ticks; body: largest rise or fall in a tick %.3f, %.3f a tick on average", phase,
        math.sqrt((x1 - x0) ^ 2 + (z1 - z0) ^ 2), n, jump, rise / n)
    for k, s in ipairs(st) do
        local slide, stand = 0, 0
        for _, q in ipairs(s.steps) do
            if q.above < s.low + 0.5 then slide, stand = slide + q.slid, stand + 1 end
        end
        say("RESULT %s leg %d: standing %d of %d ticks, sliding %.3f a second while standing, knee turned over %d "
            .. "times (side %s)", phase, k, stand, s.n, stand > 0 and slide / stand * 60 or 0, s.flips,
            s.side >= 0 and "+" or "-")
    end
    return x0, z0
end
-- --8<-- [end:walk]

-- In play, not the title's attract demo (whose player also stands in DEFAULT): the game clock runs, the demo bit is
-- clear.
local function in_play()
    return mem.read_u32(mem.cell_info("vschedGameTimeExec").address) == 1 and
        mem.read_u32(mem.cell_info("__gameMode").address) & 1 == 0
end

local function main()
    local steady = 0
    while steady < 300 do
        local ok, _, _, _, _, hp, _, mode = pcall(colossus.player)
        steady = (ok and mode == "DEFAULT" and hp > 0 and in_play()) and steady + 1 or 0
        coroutine.yield()
    end
    go_to(SPOT.x, SPOT.z + 70)
    go_to(PLAYER.x, PLAYER.z)
    wait(60)
    local h = assert(colossus.spawn { group = "leg_fox", object = "LEGFOX_P", x = SPOT.x, z = SPOT.z,
        scale = SCALE, feet = FEET })
    while true do
        local st, why = colossus.state(h)
        if st == "ready" then break end
        assert(st ~= "failed", "the spawn failed: " .. tostring(why))
        coroutine.yield()
    end
    wait(30)
    -- the slope under the four feet
    for k, leg in ipairs(LEGS) do
        local x, _, z = colossus.node(h, leg[3])
        say("leg %d foot at (%.2f, %.2f): ground %.3f", k, x, z, colossus.terrain(h, x, z) or -1)
    end
    -- The walk's stride speed: its stance foot's slide under the body (per motion frame, at scale 1), at the rate it
    -- plays. A body walked at this speed leaves a standing foot where it is.
    colossus.measure_motion(h, "walk", { loop = true })
    local info
    repeat
        coroutine.yield()
        info = colossus.motion_info(h, "walk")
    until info.done
    local stride = math.sqrt(info.foot_forward ^ 2 + info.foot_side ^ 2) * SCALE * WALK_RATE * 60
    say("walk stride speed %.2f a second (foot %.4f a frame at scale 1, rate %.3f)", stride,
        math.sqrt(info.foot_forward ^ 2 + info.foot_side ^ 2), WALK_RATE)
    colossus.motion(h, "walk", { rate = WALK_RATE })
    local every = math.max(1, math.floor(cfg.ticks / 3))
    local all = cfg.solver == "all" or cfg.solver == "both"

    say("PHASE motion only, %d ticks", cfg.ticks)
    colossus.game_ik(h, false)
    colossus.foot_ik(h, { legs = LEGS, solve = false, log = every })
    watch(h, cfg.ticks, every, "motion")

    if cfg.solver == "game" or cfg.solver == "all" then
        -- the game's own leg IK: CalcNodeQuaternionWithIK runs the walk's chain (nico_IK_footPosCalc ... legSetLower)
        say("PHASE game leg IK, %d ticks", cfg.ticks)
        colossus.game_ik(h, true)
        watch(h, cfg.ticks, every, "game")
        colossus.game_ik(h, false)
        -- The game's IK keeps the body where the mod puts it; the motion-only body stands on its highest foot, so the
        -- fore legs cannot reach their ground. Lower it as foot_ik does (the motion's lowest foot on the lowest ground),
        -- hold that height, then let the game's IK lift each foot to its own ground.
        colossus.foot_ik(h, { legs = LEGS, solve = false, lowest = true })
        wait(120)
        colossus.foot_ik(h, false)
        colossus.follow_ground(h, false)
        say("PHASE game leg IK, body lowered, %d ticks", cfg.ticks)
        colossus.game_ik(h, true)
        watch(h, cfg.ticks, every, "game_lowered")
        colossus.game_ik(h, false)
        colossus.follow_ground(h, true)
    end

    if cfg.solver == "host" or all then
        say("PHASE host foot_ik, %d ticks", cfg.ticks)
        colossus.foot_ik(h, { legs = LEGS, log = every })
        watch(h, cfg.ticks, every, "host")
    end

    if cfg.solver == "lua" or all then
        say("PHASE Lua solver, %d ticks", cfg.ticks)
        -- measuring only, with the body on its lowest foot's ground as the host's solver sets it
        colossus.foot_ik(h, { legs = LEGS, solve = false, lowest = true })
        local solver = IK.new(h, { legs = LEGS, lift = 0.4, log = say, every = every })
        colossus.on_pose(h, function() solver:pose() end)
        watch(h, cfg.ticks, every, "lua")
        colossus.on_pose(h, nil)
    end

    if cfg.solver == "walk" or all then
        -- The heading (degrees) along which the ground under the next walk_reach units rises and falls least.
        local yaw0, best
        for k = 0, 15 do
            local a, rough, last = k * 22.5, 0, nil
            for d = 10, cfg.walk_reach + 20, 10 do
                local y = colossus.terrain(h, SPOT.x + math.sin(math.rad(a)) * d, SPOT.z + math.cos(math.rad(a)) * d)
                if not y then rough = math.huge break end
                if last then rough = rough + math.abs(y - last) end
                last = y
            end
            if not best or rough < best then yaw0, best = a, rough end
        end
        say("walks head %.1f degrees: the ground rises and falls %.2f over %d units", yaw0, best, cfg.walk_reach + 20)
        local function back()
            colossus.foot_ik(h, false)
            colossus.game_ik(h, false)
            colossus.place(h, { x = SPOT.x, z = SPOT.z, yaw = yaw0 })
        end
        for _, sp in ipairs(cfg.speeds) do
            local speed = sp == "stride" and stride or sp
            local tag = sp == "stride" and "stride" or string.format("%g", sp)
            local n = math.min(cfg.walk_ticks, math.floor(cfg.walk_reach / speed * 60))
            local walk_every = math.max(1, math.floor((n + 120) / 2))
            say("PHASE walk at %.2f a second (%s), motion's feet, %d ticks", speed, tag, n)
            back()
            colossus.foot_ik(h, { legs = LEGS, solve = false, log = walk_every })
            walk(h, n, 120, "walk_motion_" .. tag, speed)

            -- --8<-- [start:plant]
            say("PHASE walk at %.2f a second, host foot IK with planted feet, %d ticks", speed, n)
            back()
            -- Each knee's pole: where it points as the motion stands it now, body-local (the middle joint from the
            -- middle of the hip and the foot).
            local _, _, _, yaw = colossus.position(h)
            local c, sn = math.cos(math.rad(yaw)), math.sin(math.rad(yaw))
            local planted = {}
            for k, leg in ipairs(LEGS) do
                local ax, ay, az = colossus.node(h, leg[1])
                local bx, by, bz = colossus.node(h, leg[2])
                local cx, cy, cz = colossus.node(h, leg[3])
                local wx, wy, wz = bx - (ax + cx) / 2, by - (ay + cy) / 2, bz - (az + cz) / 2
                planted[k] = { leg[1], leg[2], leg[3], pole = { c * wx - sn * wz, wy, sn * wx + c * wz } }
            end
            -- Each foot stands while the walk keeps it down and steps when the walk lifts it (step.stride, the default).
            colossus.foot_ik(h, { legs = planted, plant = true, step = { time = 0.4 }, log = walk_every })
            walk(h, n, 120, "walk_plant_" .. tag, speed)
            -- --8<-- [end:plant]

            say("PHASE walk at %.2f a second, planted feet by the reach rule alone, %d ticks", speed, n)
            back()
            colossus.foot_ik(h, { legs = planted, plant = true, step = { time = 0.4, stride = false },
                log = walk_every })
            walk(h, n, 120, "walk_reach_" .. tag, speed)

            say("PHASE walk at %.2f a second, game leg IK, %d ticks", speed, n)
            back()
            colossus.game_ik(h, true)
            walk(h, n, 120, "walk_game_" .. tag, speed)
        end
    end

    colossus.foot_ik(h, false)
    colossus.game_ik(h, true)
    say("PHASE done")
end

local co = coroutine.create(main)
mod.on_tick(function()
    if coroutine.status(co) ~= "suspended" then return end
    local ok, err = coroutine.resume(co)
    if not ok then say("FAILED: %s", tostring(err)) end
end)
