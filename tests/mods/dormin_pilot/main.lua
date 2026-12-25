-- The pilot of the dormin_fight sample (mods_examples/dormin_fight): a scripted player for headless runs. Every
-- press goes through the pad driver (colossus.press / colossus.sticks). data/plan.json:
--   { "entry": "title" | "save", "fights": ["win", "die"], "idle": 3000 }
--   optional: "charge" (most ticks a stab is held), "stab_variants" ({"charged" (default), "hold",
--   "tap_hold", "tap2", "timedN"} in turn),
--   "trace_stab" (each stab's modes and its calls down the hit path), "no_climb" (placements only),
--   "no_draw" (the sword stays sheathed on the ground before a climb), "attach_top" (a drop onto the point from
--   above before the side placements; a grab left hanging (its stabs drop into the hang) or caught beside the
--   point is let go and taken again from another height and side, every other time by the side placements first),
--   "no_light" (no sword-light test), "up_first" (a climb goes straight up until near the target's height), "freeze" (the body held still
--   before each stab), "route" (a way up from the ground before the stabs, step by step: route() below),
--   "trigger" ([x, z, r]: after the spawn, walks into the mod's trigger zone and waits out the intro it plays),
--   "route_only" (the route is the whole fight: no placements after it; a colossus still up then makes the player give
--   up, so the mod's ending runs). tools/route_test.py runs a mod with this pilot and reads its ROUTE, RESULT and
--   STORY lines (docs_site/docs/tutorials/route-tests.md).
--   Several colossi (twin_colossi): "multi" (a "win" fights every colossus up, one after the other; with
--   "reverse", the last spawned first), "points" (the sample's point groups, if not dormin_fight's), "place_probe" (colossus.place tried on the last colossus first),
--   "max_stabs" (the most stabs a "win" tries on one colossus, default 80),
--   "hold_test" (before a "win", the first point (or "hold_point") held that many ticks without a stab, its feet-off losses counted;
--   with "hold_move", colossus.move walks the body at that many units a second meanwhile, ahead and back),
--   "wait_calm" (a stab waits for a table brain's calm between shakes, as a player waits the shaking out),
--   "trace_interest" (the calls of the camera's boss interest and their results, every 600 ticks, with the focus;
--   before each colossus after the first, the boss-view key candidates l1, l2 and r2 are held in turn on the ground),
--   "double_blow" (before the fight: colossus.hurt_player blows at the player, one alone and two from two colossi
--   in one tick, a strong one (power 2, damage 25) and a weak one (power 1, damage 10) in both orders)
-- Test aids, not play: HP and grip are topped up, and death is off, during a "win" fight. Each stage's first point is climbed to from
-- the ground with the stick; a failed climb and the later reaches set the player beside the point's surface in the
-- air (place_player) before grabbing it.
local plan = json.load("plan.json") or {}
plan.entry = plan.entry or "title"
plan.fights = plan.fights or { "win", "die" }
plan.idle = plan.idle or 3000
local STAB_TRACE, stabCalls, stabCount = {}, {}, 0
-- plan.trace_interest: the camera's boss interest calls, counted.
local interest = { n = 0, hits = 0, other = 0, total = 0 }
local fighting -- the colossus a "win" is on, for the body watch

-- The sample's points by collision group (brain.lua's POINTS).
local POINT_GROUPS = plan.points or { { 10 }, { 12, 11, 67, 68, 69 }, { 14, 15 }, { 31, 32 }, { 1 }, { 5 } }

local tick = 0
local topUp = false
-- Why the last route step failed (its ROUTE line prints it), and the test aids that ran (the RESULT line).
local why
local aids = { hp = 0, grip = 0, worst = 0, placed = 0, drops = 0, ground = 0 }
-- During a route, each step's grip change per player mode (the game drains and refills grip by the motion played):
-- { [mode] = { ticks, change } }, printed on the step's ROUTE line as a GRIP line.
local gripTally, gripLast = nil, nil
local function fail(fmt, ...)
    why = string.format(fmt, ...)
    return false
end

local function say(fmt, ...)
    log.info(string.format("[pilot] " .. fmt, ...))
end
local function step(name)
    say("PILOT %s tick=%d", name, tick)
end

local function player()
    local ok, x, y, z, yaw, hp, grip, mode = pcall(colossus.player)
    if not ok then return nil end
    return { x = x, y = y, z = z, yaw = yaw, hp = hp, grip = grip, mode = mode }
end

local function wait(n)
    for _ = 1, n do coroutine.yield() end
end

local function titleFrames()
    local _, _, frames = colossus.results_open()
    return frames
end

local function waitTitle()
    local f0 = titleFrames()
    while titleFrames() < f0 + 20 do coroutine.yield() end
end

local function cellU32(name)
    local c = mem.cell_info(name)
    return c and mem.read_u32(c.address) or -1
end

-- st_gameflow's play loop: the game clock on and game mode bit 0 (its load) clear.
local function inPlay()
    return cellU32("vschedGameTimeExec") == 1 and cellU32("__gameMode") & 1 == 0
end

local function waitPlay(limit)
    local steady, frames, other = 0, -1, 0
    for _ = 1, limit or 30000 do
        local p = player()
        local now = titleFrames()
        steady = (inPlay() and p and p.mode == "DEFAULT" and p.hp > 0 and now == frames) and steady + 1 or 0
        frames = now
        if steady >= 120 then return true end
        -- A loaded game starts with the player resting at the shrine until the stick moves.
        other = (inPlay() and p and p.mode ~= "DEFAULT" and p.hp > 0) and other + 1 or 0
        if other > 0 and other % 300 == 0 then
            say("player %s in play: a nudge of the stick", p.mode)
            colossus.sticks { ly = -1, ticks = 8 }
        end
        coroutine.yield()
    end
    return false
end

local function press(b, n)
    colossus.press(b, n or 6)
end

-- ------------------------------------------------------------------ on the body

local function gripMode(m)
    return m == "GRIP1" or m == "GRIP2" or m == "GRIP1_ATTACK" or m == "GRIP2_ATTACK"
end

-- Why a hold ended: the mode the player let go in.
local function lostHold(p, what)
    local m = p and p.mode or "?"
    local kind = (m:find("SLIP") or m:find("SLIDE") or m:find("TUMBLE")) and "slipped"
        or (p and p.grip <= 0.5) and "grip ran out" or (m:find("FALL") or m:find("JUMP") or m == "FLOAT") and "fell off"
        or "grip lost"
    return fail("%s %s (mode %s, grip %.1f)", kind, what, m, p and p.grip or -1)
end

local function held(h)
    local ok, on, g = pcall(colossus.player_on, h)
    return ok and on and g or nil
end

-- The weak point (1-based) whose own triangles the grip is on, 0 for none: the triangle the game's grip record names.
local function heldPoint(h)
    local ok, on, _, pt = pcall(colossus.player_on, h)
    return ok and on and pt or 0
end

local function inList(g, list)
    for _, x in ipairs(list) do if x == g then return true end end
    return false
end

-- The fight still on: the colossus ready, no results open, the player alive.
local function fightOn(h)
    local p = player()
    return colossus.state(h) == "ready" and not colossus.results_open() and p ~= nil and p.hp > 0
end

-- Beside the surface of one of `groups`, in the air with grab held: the player catches it. Level rays toward the
-- body at the groups' node heights, all the way round, find a surface of theirs. `turn` (a regrab) starts at another
-- spot.
local function attach(h, groups, turn)
    turn = turn or 0
    local spots = {}
    for _, g in ipairs(groups) do
        local _, ny = colossus.node(h, g)
        for _, up in ipairs({ 0, 1.5, -1.5, 3, -3, 4.5 }) do
            for turn = 0, 31 do
                local x, y, z, dx, dz, hit = colossus.surface(h, ny + up, turn)
                if x and inList(hit, groups) then spots[#spots + 1] = { x, y, z, dx, dz, hit } end
            end
        end
    end
    say("attach: %d level rays reach groups %s", #spots, table.concat(groups, ","))
    aids.placed = aids.placed + 1
    for k = 1, math.min(#spots, 24) do
        if not fightOn(h) then return false end
        local sp = spots[(k - 1 + turn) * 7 % #spots + 1]
        local x, y, z, dx, dz = sp[1], sp[2], sp[3], sp[4], sp[5]
        local yaw = math.deg(math.atan(dx, dz))
        press("", 0)
        for _ = 1, 4 do
            colossus.place_player(x - dx * 1.2, y - 1.6, z - dz * 1.2, yaw)
            coroutine.yield()
        end
        press("r1", 200000)
        for t = 1, 40 do
            coroutine.yield()
            local now = held(h)
            if not now and t >= 12 then break end -- falling: a fall from up here kills
            if now and inList(now, groups) then
                wait(20)
                if held(h) then
                    say("attached to group %d (spot %d, surface group %d at height %.1f)", held(h), k, sp[6], y)
                    return true
                end
            end
        end
        -- Not caught: back on the ground before the fall can hurt.
        press("", 0)
        local tx, tz = x - dx * 8, z - dz * 8
        local ty = colossus.terrain(h, tx, tz)
        if ty then colossus.place_player(tx, ty + 1.5, tz, yaw) end
        wait(30)
    end
    return false
end

-- From above the node of one of `groups`, a drop with grab held: the player lands on the body and grips it standing
-- (a stab needs the feet on the body; hanging by the hands, the raise drops back into the hang).
-- `turn` (a regrab after a hang) starts at another height and lands off the node's centre.
local DROP_SIDE = { { 0, 0 }, { 1.5, 0 }, { 0, 1.5 }, { -1.5, 0 }, { 0, -1.5 } }
local function dropOn(h, groups, turn)
    turn = turn or 0
    aids.placed = aids.placed + 1
    local ups = { 6, 10, 3 }
    for k = 1, #ups do
        local up = ups[(k + turn - 1) % #ups + 1]
        local side = DROP_SIDE[turn % #DROP_SIDE + 1]
        if not fightOn(h) then return false end
        local nx, ny, nz = colossus.node(h, groups[1])
        press("r1", 200000)
        for _ = 1, 4 do
            colossus.place_player(nx + side[1], ny + up, nz + side[2], 0)
            coroutine.yield()
        end
        for t = 1, 90 do
            coroutine.yield()
            local now = held(h)
            if now and inList(now, groups) and t >= 20 then
                say("dropped onto group %d from %.0f above its node, mode %s", now, up, player().mode)
                return true
            end
        end
        local p = player()
        say("drop %d onto %s: held %s, mode %s", k, table.concat(groups, ","), tostring(held(h)), p.mode)
        if held(h) then return true end
    end
    return false
end

-- The smoke test's route onto the body: beside a body surface at hand height, a jump, then grab held.
local function gripFromGround(h, groups)
    local rx, _, rz = colossus.position(h)
    local ter = colossus.terrain(h, rx, rz) or 0
    local ups = { 0.4, 0.0, 0.8, -0.4, 1.2, 1.6 }
    -- The first tries start on the side of the body the target is on.
    local base = 0
    if groups then
        local nx, _, nz = colossus.node(h, groups[1])
        base = math.floor(math.atan(nz - rz, nx - rx) / (2 * math.pi) * 32 + 0.5) % 32
    end
    local tried = 0
    for attempt = 0, 39 do
        if not fightOn(h) then return false end
        local turn = attempt < 12 and (base + (attempt % 3 - 1) * 2) % 32 or attempt * 5
        local x, y, z, dx, dz = colossus.surface(h, ter + ups[attempt % 6 + 1] * 3, turn)
        if x then
            local fx, fz = x - dx * 0.6, z - dz * 0.6
            local tf = colossus.terrain(h, fx, fz)
            if tf and y - tf >= 0.9 and y - tf <= 2.6 then
                local yaw = math.deg(math.atan(dx, dz))
                tried, aids.ground = tried + 1, aids.ground + 1
                press("", 0)
                for _ = 1, 8 do
                    colossus.place_player(fx, tf + 1.0, fz, yaw)
                    coroutine.yield()
                end
                wait(40)
                press("triangle", 6)
                wait(8)
                press("r1", 200000)
                for _ = 1, 240 do
                    coroutine.yield()
                    if held(h) then
                        wait(30)
                        if held(h) then return true end
                    end
                end
                press("", 0)
                wait(60)
            end
        end
    end
    if tried == 0 then
        return fail("out of reach: no body surface 0.9 to 2.6 above the ground round the body")
    end
    return fail("no grip: %d jumps with grab held at a body surface in reach caught nothing", tried)
end

-- Climbs toward the node of one of `groups` with grab held, by the left stick only: up or down by the height left
-- to go, and sideways (the player's own right) toward it. Logs where a climb stops and why.
local function climbTo(h, groups, budget)
    budget = budget or 6000
    local start = player()
    local bestY, bestAt, side = start.y, 0, 1
    local path = {}
    for t = 0, budget, 10 do
        if not fightOn(h) then return false end
        local g = held(h)
        local p = player()
        if not g then
            say("climb to %s: let go after %d ticks at height %.1f (from %.1f), mode %s, grip %.1f, last groups %s",
                table.concat(groups, ","), t, p.y, start.y, p.mode, p.grip, table.concat(path, " "))
            return lostHold(p, string.format("at height %.1f, %.1f up, on the way to group %s", p.y, p.y - start.y,
                tostring(path[#path])))
        end
        if path[#path] ~= g then path[#path + 1] = g end
        if inList(g, groups) then
            say("climbed onto group %d in %d ticks, %.1f up, via groups %s", g, t, p.y - start.y,
                table.concat(path, " "))
            return true
        end
        local nx, ny, nz = colossus.node(h, groups[1])
        local dy = ny - p.y
        local yaw = math.rad(p.yaw)
        local lateral = (nx - p.x) * math.cos(yaw) - (nz - p.z) * math.sin(yaw)
        if p.y > bestY + 0.3 then bestY, bestAt = p.y, t end
        if t - bestAt >= 900 then
            -- No height gained for 15 s: try the other way round once, then give up.
            if side == 1 then side, bestAt = -1, t else
                say("climb to %s: stuck at height %.1f (from %.1f, target %.1f), group %d, mode %s, grip %.1f, groups %s",
                    table.concat(groups, ","), p.y, start.y, ny, g, p.mode, p.grip, table.concat(path, " "))
                return fail("stuck window ended: no height gained for 900 ticks either way, on group %d at %.1f " ..
                    "(target %.1f)", g, p.y, ny)
            end
        end
        if t % 600 == 0 then
            say("climbing: t %d group %d height %.1f target %.1f lateral %.1f mode %s grip %.1f", t, g, p.y, ny,
                lateral, p.mode, p.grip)
        end
        local lx = math.abs(lateral) > 2 and (lateral > 0 and side or -side) or 0
        local ly = dy > 1 and -1 or (dy < -1 and 1 or 0)
        -- A leg is a pole: pushing sideways on it circles it, so plan.up_first climbs straight up while the target
        -- is well above.
        if plan.up_first and dy > 3 and t - bestAt < 300 then lx = 0 end
        if lx == 0 and ly == 0 then lx = side end
        colossus.sticks { lx = lx, ly = ly, ticks = 10 }
        wait(10)
    end
    say("climb to %s: out of time on group %s", table.concat(groups, ","), tostring(held(h)))
    return fail("out of time: %d ticks, still on group %s", budget, tostring(held(h)))
end

-- A charged stab while holding grab: attack held raises the sword and charges it (the attack power fills while the
-- raise motion plays, at the game clock's pace), its release thrusts. A stab's damage scales with the charge
-- (calcDamageClassWeightOutput: the point's weight times getNowPowerRatio), so a tap takes almost nothing.
-- plan.charge: the most ticks to hold (default 150); the release comes once the charge is full.
local function stab(h, i)
    local rem0 = colossus.weak_state(h, i)
    for _ = 1, 200 do
        if gripMode(player().mode) then break end
        coroutine.yield()
    end
    if plan.wait_calm then
        for _ = 1, 900 do
            -- A calm just begun (the whole of it for the stab), or no shaking cycle at all.
            local ok, mode, secs = pcall(colossus.brain_state, h)
            mode = ok and mode and tostring(mode) or ""
            if mode == "" or (mode:find("calm") and secs < 0.5) or not (mode:find("shake") or mode:find("calm")) then
                break
            end
            coroutine.yield()
        end
    end
    -- Hanging by the hands, the raise drops back into the hang: the stick climbs for footing first, up, then to
    -- either side, while the hold stays on the point.
    if plan.attach_top and player().mode:find("HANG") then
        local start = held(h)
        for _, s in ipairs({ { 0, -1 }, { 1, 0 }, { -1, 0 }, { 0, -1 } }) do
            for _ = 1, 4 do
                if not player().mode:find("HANG") or held(h) ~= start then break end
                colossus.sticks { lx = s[1], ly = s[2], ticks = 10 }
                wait(10)
            end
            if not player().mode:find("HANG") or held(h) ~= start then break end
        end
        say("footing on point %d: mode %s, held %s (from %s)", i, player().mode, tostring(held(h)), tostring(start))
    end
    stabCount = stabCount + 1
    if plan.freeze then colossus.motion(h, "stand", { rate = 0 }) end -- a test: the body held still
    local variant = plan.stab_variants and plan.stab_variants[(stabCount - 1) % #plan.stab_variants + 1] or "charged"
    local modes = {}
    local charged
    if variant == "charged" then
        -- A tap raises the sword; held raised (grab only) the attack power fills; a second tap thrusts.
        for _ = 1, 300 do
            if player().mode == "GRIP2" or player().mode == "GRIP1" then break end
            coroutine.yield()
        end
        press("r1+square", 6)
        wait(6)
        press("r1", 200000)
        charged = 0
        for _ = 1, plan.charge or 150 do
            coroutine.yield()
            local m = player().mode
            if modes[#modes] ~= m then modes[#modes + 1] = m end
            charged = math.max(charged, game.call.getNowPowerRatio())
            if charged >= 0.999 then break end
        end
        press("r1+square", 6)
        wait(6)
        press("r1", 200000)
    elseif variant == "tap_hold" then
        -- A tap first (raises the sword), then the held charge.
        press("r1+square", 6)
        wait(6)
        press("r1", 200000)
        for _ = 1, 60 do
            coroutine.yield()
            local m = player().mode
            if modes[#modes] ~= m then modes[#modes + 1] = m end
        end
    elseif variant == "tap2" then
        -- The 5b pilot's two taps.
        press("r1+square", 6)
        wait(6)
        press("r1", 200000)
        wait(60)
        press("r1+square", 6)
        wait(6)
    end
    local raised, power = 0, 0
    if variant:sub(1, 5) == "timed" then
        -- From a steady grip (GRIP2, feet on the body): attack held until the raise begins, then `n` ticks more.
        local n = tonumber(variant:sub(6)) or 4
        for _ = 1, 300 do
            if player().mode == "GRIP2" then break end
            coroutine.yield()
        end
        press("r1+square", 200000)
        local left = nil
        for _ = 1, 120 do
            coroutine.yield()
            local m = player().mode
            if modes[#modes] ~= m then modes[#modes + 1] = m end
            if m == "GRIP1_ATTACK" or m == "GRIP2_ATTACK" then
                raised = raised + 1
                left = left or n
            end
            power = math.max(power, game.call.getNowPowerRatio())
            if left then
                left = left - 1
                if left <= 0 then break end
            end
        end
    elseif variant ~= "tap2" and variant ~= "charged" then
        press("r1+square", 200000)
    end
    for _ = 1, (variant == "tap2" or variant == "charged" or variant:sub(1, 5) == "timed") and 1 or plan.charge or 150 do
        coroutine.yield()
        local m = player().mode
        if modes[#modes] ~= m then modes[#modes + 1] = m end
        if m == "GRIP1_ATTACK" or m == "GRIP2_ATTACK" then raised = raised + 1 end
        power = game.call.getNowPowerRatio()
        if power >= 0.999 then break end
    end
    press("r1", 200000)
    for _ = 1, 40 do
        coroutine.yield()
        local m = player().mode
        if modes[#modes] ~= m then modes[#modes + 1] = m end
    end
    if plan.trace_stab then
        local parts = {}
        for _, name in ipairs(STAB_TRACE) do parts[#parts + 1] = string.format("%s %d", name, stabCalls[name] or 0) end
        say("stab %d (%s) modes %s; calls %s", stabCount, variant, table.concat(modes, " "), table.concat(parts, ", "))
        stabCalls = {}
    end
    if raised == 0 then
        say("stab on point %d: no raise; modes %s, weapon %d, hoisting %d", i, table.concat(modes, " "),
            game.call.getSelectWeapon(), colossus.sword_light().hoisting)
    end
    for _ = 1, 200 do
        coroutine.yield()
        if colossus.weak_state(h, i) < rem0 - 0.001 or colossus.state(h) == "defeated" then break end
    end
    local rem1 = colossus.weak_state(h, i)
    say("stab on point %d (raised %d ticks, charge %.2f): %.2f -> %.2f, held %s, point %d", i, raised,
        charged or power, rem0, rem1, tostring(held(h)), heldPoint(h))
    local hung = false
    for _, m in ipairs(modes) do hung = hung or m:find("HANG") ~= nil or m == "FLOAT" end
    return rem0 - rem1, hung
end

-- From the ground, `dist` units out, facing the node of `group` (an open point): the sword raised with the camera
-- behind the player, then tilted up a step at a time with the right stick, the light's hits counted at each tilt.
local function swordLight(h, group, dist)
    local nx, ny, nz = colossus.node(h, group)
    local px, _, pz = colossus.player()
    local dx, dz = px - nx, pz - nz
    local d = math.sqrt(dx * dx + dz * dz)
    local tx, tz = nx + dx / d * dist, nz + dz / d * dist
    local ty = colossus.terrain(h, tx, tz) or 0
    local yaw = math.deg(math.atan(-dx, -dz))
    press("", 0)
    for _ = 1, 10 do
        colossus.place_player(tx, ty + 1.5, tz, yaw)
        coroutine.yield()
    end
    wait(60)
    local total0 = colossus.sword_light()
    local hitsAt = {}
    -- The light's walk gets the frame computeCollisionLerp built: +0 the sword point, +0x10 the reach, +0xB0 the
    -- marker direction. Logged against the direction to the point once per tilt step.
    local beam
    local watch = hook.observe("bossWeakPointHitDetection", function(calls)
        local f = calls[1].hitRecord
        f = type(f) == "number" and f or struct.address(f)
        beam = { mem.read_f32(f), mem.read_f32(f + 4), mem.read_f32(f + 8), mem.read_f32(f + 0x10),
            mem.read_f32(f + 0xB0), mem.read_f32(f + 0xB4), mem.read_f32(f + 0xB8) }
    end, 1)
    press("circle", 100000)
    wait(60)
    -- With the sword raised the sight is aimed by the left stick (updateWeaponSightState): steered by the beam's own
    -- heading and pitch error, a step at a time, the hits counted at each step.
    local sx, sy, prevHead, prevPitch = 1, -1, nil, nil
    for k = 0, 23 do
        local before = colossus.sword_light()
        wait(12)
        local after = colossus.sword_light()
        hitsAt[#hitsAt + 1] = string.format("%d", after.hits - before.hits)
        if beam then
            local qx, qy, qz = nx - beam[1], ny - beam[2], nz - beam[3]
            local ql = math.sqrt(qx * qx + qy * qy + qz * qz)
            local cosA = (qx * beam[5] + qy * beam[6] + qz * beam[7]) / math.max(ql, 0.001)
            local headErr = math.deg(math.atan(qx, qz) - math.atan(beam[5], beam[7]))
            while headErr > 180 do headErr = headErr - 360 end
            while headErr < -180 do headErr = headErr + 360 end
            local pitchErr = math.deg(math.atan(qy, math.sqrt(qx * qx + qz * qz)) - math.asin(math.max(-1,
                math.min(1, beam[6]))))
            say("beam step %d: reach %.1f, point %.1f away, %.1f degrees off (heading %.1f, pitch %.1f), hits %d", k,
                beam[4], ql, math.deg(math.acos(math.max(-1, math.min(1, cosA)))), headErr, pitchErr,
                after.hits - before.hits)
            -- The stick's sense is not assumed: an error that grew after a step flips that axis.
            if prevHead and math.abs(headErr) > math.abs(prevHead) + 0.5 then sx = -sx end
            if prevPitch and math.abs(pitchErr) > math.abs(prevPitch) + 0.5 then sy = -sy end
            prevHead, prevPitch = headErr, pitchErr
            local function steer(e) return math.max(-1, math.min(1, e / 15)) end
            colossus.sticks { lx = sx * steer(headErr), ly = sy * steer(pitchErr), ticks = 10 }
        end
    end
    hook.remove(watch)
    local after = colossus.sword_light()
    say("sword light at group %d (%.1f up, %.0f out): hoisting %d, entries %d, proximity entries %d, light hits %d " ..
        "(by tilt step: %s), glow %s", group, ny - ty, dist, after.hoisting, after.entries - total0.entries,
        after.prox_entries - total0.prox_entries, after.hits - total0.hits, table.concat(hitsAt, " "),
        tostring(plan.glow ~= false))
    press("", 0)
    wait(60)
end

-- The left stick toward a world place, through the camera: up on the stick is away from the camera. The sideways
-- sense is learned (`sense`, flipped when a push takes the player further off). `turn` (radians) turns the push
-- about the vertical first: walkTo's correction for the way the player actually moves.
local stickSense = 1
local function stickToward(x, z, ticks, turn)
    local cam = cell.gcGlobalVar.cameraPos
    local p = player()
    local fx, fz = p.x - cam[0], p.z - cam[2]
    local fl = math.max(0.001, math.sqrt(fx * fx + fz * fz))
    fx, fz = fx / fl, fz / fl
    local dx, dz = x - p.x, z - p.z
    if turn and turn ~= 0 then
        local c, s = math.cos(turn), math.sin(turn)
        dx, dz = dx * c - dz * s, dx * s + dz * c
    end
    local fwd = dx * fx + dz * fz
    local side = (dx * fz - dz * fx) * stickSense
    local m = math.max(0.001, math.abs(fwd), math.abs(side))
    colossus.sticks { lx = side / m, ly = -fwd / m, ticks = ticks }
    return math.sqrt(dx * dx + dz * dz)
end

-- A body-local place (model units, x y z from the root, times plan.scale) in the world; `at` may instead be a
-- function giving the world place.
local function bodyPoint(h, at)
    if type(at) == "function" then return at() end
    local s = plan.scale or 1
    local rx, ry, rz, ryaw = colossus.position(h)
    local a = math.rad(ryaw)
    local c, sn = math.cos(a), math.sin(a)
    local lx, lz = at[1] * s, at[3] * s
    return rx + c * lx + sn * lz, ry + at[2] * s, rz - sn * lx + c * lz
end

-- Walks (stick through the camera) to within `near` of a world place on the level; false if the player falls off.
-- A WALK line at each mode change and each flip of the stick's sense: the player's body-local place (model units).
-- The push is turned by the angle the last pushes moved the player off their aim (a camera that does not look the
-- way it stands from the player turns every push), so a walk along a narrow top keeps to its line.
local function walkTo(h, tx, tz, near, tries)
    local last = player().mode
    local turn, grew = 0, 0
    for i = 1, tries or 60 do
        local p0 = player()
        local aim = math.atan(tz - p0.z, tx - p0.x)
        local before = stickToward(tx, tz, 10, turn)
        wait(10)
        local p = player()
        local mx, mz = p.x - p0.x, p.z - p0.z
        if mx * mx + mz * mz > 0.04 and (p.mode:find("RUN") or p.mode:find("WALK")) then
            local off = math.atan(mz, mx) - aim
            off = math.atan(math.sin(off), math.cos(off))
            -- only while heading about the aim: a turn toward a new place moves off it by itself
            if math.abs(off) < 0.8 then turn = math.max(-0.8, math.min(0.8, turn - 0.5 * off)) end
        end
        local after = math.sqrt((tx - p.x) ^ 2 + (tz - p.z) ^ 2)
        grew = after > before + 0.05 and grew + 1 or 0
        local flip = grew >= 2
        if flip then stickSense, turn, grew = -stickSense, 0, 0 end
        if flip or p.mode ~= last or i % 6 == 0 then
            local lx, ly, lz = colossus.player_local(h)
            say("WALK mode %s at body-local (%.2f, %.2f, %.2f), %.2f to go, turn %.2f%s", p.mode, lx, ly, lz, after,
                turn, flip and ", stick sense flipped" or "")
            last = p.mode
        end
        if after < near then return true end
        if not held(h) then return false end
    end
    return false
end

-- From a hold on the body below a plate, onto the plate by its ledge (plan.route's "ledge" step). `at` is a place on
-- the plate's top (body-local, model units). Holding on: the stick climbs toward it until the hands find the plate's
-- edge (a HANG mode), and Triangle pulls up; standing well below it, grab again and climb on. Standing about level
-- with it: walk at the plate and jump at its rim with grab held.
local function ledgeUp(h, groups, at, budget, noHang)
    budget = budget or 3000
    local hung, path = nil, {}
    local function note(m)
        if path[#path] ~= m then path[#path + 1] = m end
    end
    -- On the plate: standing on one of `groups`, neither holding nor hanging nor in the air.
    local function onTop()
        local g, p = held(h), player()
        local m = p.mode
        return g and inList(g, groups) and not m:find("HANG") and not m:find("JUMP") and not m:find("GRIP")
            and not m:find("FALL") and m ~= "FLOAT"
    end
    local function edgeHang(m)
        return m:find("HANG") and m ~= "HANG2_GRIP2" and m ~= "HANG2_GRIP2_START" and m ~= "HANG_AFTER_FALL"
    end
    local function pull(how)
        local p = player()
        hung = hung or { mode = p.mode, group = held(h), y = p.y, how = how }
        say("ledge: %s on group %s at height %.1f (%s); Triangle", p.mode, tostring(held(h)), p.y, how)
        -- Up on the stick first (grab held), then Triangle with the stick at rest.
        for k = 1, 4 do
            if k % 2 == 1 then
                colossus.sticks { ly = -1, ticks = 90 }
            else
                colossus.sticks { ticks = 1 }
                press("r1+triangle", 6)
            end
            for _ = 1, 120 do
                coroutine.yield()
                note(player().mode)
            end
            press("r1", 200000)
            if onTop() then return true end
            if not player().mode:find("HANG") then break end
        end
        return onTop()
    end
    local jumps = 0
    local bestY, bestAt, side, stalls, sideUntil = -1e9, 0, 1, 0, 0
    for t = 0, budget, 10 do
        if not fightOn(h) then return false end
        local p = player()
        note(p.mode)
        if edgeHang(p.mode) and pull("climbing") then break end
        if onTop() then break end
        if not held(h) then break end
        local tx, ty, tz = bodyPoint(h, at)
        local level = ty - p.y < 4 -- about level with the plate's top: let go, walk at its rim and jump
        if (gripMode(p.mode) or p.mode:find("HANG")) and not level then
            -- Straight up; after 10 s with no height, 5 s sideways (each time the other way), and every third
            -- time a jump up off the hold (Triangle, grab held) to catch the edge above.
            local yaw = math.rad(p.yaw)
            local lateral = (tx - p.x) * math.cos(yaw) - (tz - p.z) * math.sin(yaw)
            local lx, ly = math.abs(lateral) > 1.5 and (lateral > 0 and 0.5 or -0.5) or 0, -1
            if p.y > bestY + 0.3 then bestY, bestAt = p.y, t end
            if t - bestAt >= 600 then
                stalls, bestAt, sideUntil, side = stalls + 1, t, t + 300, -side
                if stalls % 3 == 0 then
                    colossus.sticks { ly = -1, ticks = 20 }
                    press("r1+triangle", 6)
                    for _ = 1, 60 do
                        coroutine.yield()
                        note(player().mode)
                        if edgeHang(player().mode) then break end
                    end
                    press("r1", 200000)
                    sideUntil = t
                end
            end
            if t < sideUntil then lx, ly = side, 0 end
            colossus.sticks { lx = lx, ly = ly, ticks = 10 }
            wait(10)
        elseif ty - p.y > 4 then
            press("r1", 200000) -- standing on the body below the plate: hold on again and climb
            wait(20)
        elseif level and jumps < 4 then
            -- About level with the plate: walk at it and jump at its rim with grab held.
            jumps = jumps + 1
            press("", 0)
            wait(20)
            walkTo(h, tx, tz, 4, 30)
            stickToward(tx, tz, 30)
            press("triangle", 6)
            wait(6)
            press("r1", 200000)
            for _ = 1, 90 do
                coroutine.yield()
                note(player().mode)
                if edgeHang(player().mode) then
                    pull("jumped")
                    break
                end
                if onTop() then break end
            end
        else
            break
        end
    end
    local p = player()
    local lx, ly, lz = colossus.player_local(h)
    say("ledge to %s: %s, hung %s, now group %s mode %s at height %.1f, body-local (%.2f, %.2f, %.2f); modes %s",
        table.concat(groups, ","), onTop() and "on top" or "not on top", hung and string.format(
        "%s on group %s at %.1f (%s)", hung.mode, tostring(hung.group), hung.y, hung.how) or "never",
        tostring(held(h)), p.mode, p.y, lx, ly, lz, table.concat(path, " ", math.max(1, #path - 12)))
    if onTop() and (hung ~= nil or noHang) then return true end
    if not held(h) then return lostHold(p, "below the plate") end
    if onTop() then return fail("on the plate without a ledge hang (a reach, not a ledge)") end
    if hung then return fail("hung from the edge (%s) but never stood on the plate", hung.mode) end
    return fail("out of reach: the hands never found the plate's edge (group %s, mode %s)", tostring(held(h)), p.mode)
end

-- Onto weak point i (plan.route's "onto" step, and before each route stab): done only when the grip record names one
-- of the point's own triangles (heldPoint) for 30 ticks running; a hold on the surface beside it is not the point.
-- `at` is the point's place (body-local, model units). Holding the body: the stick climbs toward it in short pushes,
-- the held point read every tick. Standing on the body: a walk to it, then grab. With st.drop_aid (a test aid): the
-- player is set above it and spots around it and dropped with grab held.
local ONTO_SPOTS = { { 0, 0 }, { 0.3, 0 }, { -0.3, 0 }, { 0, 0.3 }, { 0, -0.3 }, { 0.5, 0.3 }, { -0.5, -0.3 } }
local function ontoPoint(h, i, at, st)
    st = st or {}
    local s = plan.scale or 1
    -- The point's centre as the game poses it (weak_state), else `at` on the body's root.
    local function place()
        local ok, _, _, _, x, y, z = pcall(colossus.weak_state, h, i)
        if ok and x then return x, y, z end
        return bodyPoint(h, at)
    end
    local function settled()
        for _ = 1, 30 do
            coroutine.yield()
            if heldPoint(h) ~= i then return false end
        end
        return true
    end
    local how = "held already"
    local done = heldPoint(h) == i and settled()
    -- On the body: crawl (holding) or walk and grab (standing) toward the point, at most `budget` ticks.
    local function approach(budget)
        local t, walks = 0, 0
        while not done and t < budget and held(h) and fightOn(h) do
            local p = player()
            local tx, ty, tz = place()
            if gripMode(p.mode) or p.mode:find("HANG") then
                how = how == "dropped" and how or "climbed"
                local yaw = math.rad(p.yaw)
                local lateral = (tx - p.x) * math.cos(yaw) - (tz - p.z) * math.sin(yaw)
                local dy = ty - p.y
                local lx = math.abs(lateral) > 0.3 and (lateral > 0 and 1 or -1) or 0
                local ly = dy > 0.3 and -1 or (dy < -0.3 and 1 or 0)
                if lx == 0 and ly == 0 then ly = -1 end
                if st.level and math.abs(dy) < st.level * s then
                    -- on a top about level with the point: the stick toward it across the ground, as a walk steers
                    stickToward(tx, tz, 4)
                else
                    colossus.sticks { lx = lx, ly = ly, ticks = 4 }
                end
                for _ = 1, 4 do
                    coroutine.yield()
                    if heldPoint(h) == i then break end
                end
                t = t + 4
                if heldPoint(h) == i then
                    colossus.sticks { ticks = 1 }
                    done = settled()
                end
            elseif walks < 4 then
                how = how == "dropped" and how or "walked"
                walks = walks + 1
                press("", 0)
                wait(20)
                local reached = walkTo(h, tx, tz, 0.3 * s, 90)
                local wx, wy, wz = colossus.player_local(h)
                press("r1", 200000)
                wait(20)
                t = t + 120
                done = heldPoint(h) == i and settled()
                local gx, gy, gz = colossus.player_local(h)
                say("onto point %d: walk %d %s at body-local (%.2f, %.2f, %.2f), grab: point %d, group %s, mode %s, " ..
                    "(%.2f, %.2f, %.2f)", i, walks, reached and "reached" or "stopped", wx, wy, wz, heldPoint(h),
                    tostring(held(h)), player().mode, gx, gy, gz)
            else
                break
            end
        end
    end
    approach(st.budget or 1800)
    if not done and st.drop_aid then
        how = "dropped"
        aids.drops = aids.drops + 1
        for k, sp in ipairs(ONTO_SPOTS) do
            if not fightOn(h) then break end
            for _, up in ipairs({ 1.0, 2.0 }) do
                press("", 0)
                local x, y, z = place()
                x, z = x + sp[1] * s, z + sp[2] * s
                press("r1", 200000)
                for _ = 1, 4 do
                    colossus.place_player(x, y + up * s, z, 0)
                    coroutine.yield()
                end
                local px, py, pz = colossus.player_local(h)
                local modes, touched = {}, {}
                for _ = 1, 300 do
                    coroutine.yield()
                    local m = player().mode
                    if modes[#modes] ~= m then modes[#modes + 1] = m end
                    local g = held(h)
                    if g and touched[#touched] ~= g .. "/" .. heldPoint(h) then
                        touched[#touched + 1] = g .. "/" .. heldPoint(h)
                    end
                    if heldPoint(h) == i then break end
                end
                done = heldPoint(h) == i and settled()
                if not done and held(h) then
                    -- Landed on the body beside the point: on to it from there.
                    approach(600)
                    modes[#modes + 1] = "then:" .. player().mode
                    touched[#touched + 1] = tostring(held(h)) .. "/" .. heldPoint(h)
                end
                local lx, ly, lz = colossus.player_local(h)
                say("onto point %d: drop at spot %d, %.1f up from (%.2f, %.2f, %.2f): held point %d, group %s, mode %s, " ..
                    "now (%.2f, %.2f, %.2f); modes %s; held group/point %s", i, k, up, px, py, pz, heldPoint(h),
                    tostring(held(h)), player().mode, lx, ly, lz, table.concat(modes, " ", math.max(1, #modes - 8)),
                    table.concat(touched, " "))
                if done then break end
            end
            if done then break end
        end
    end
    local lx, ly, lz = colossus.player_local(h)
    say("onto point %d (%s): %s, held point %d, group %s, mode %s, body-local (%.2f, %.2f, %.2f)", i, how,
        done and "ON ITS TRIANGLES" or "not on it", heldPoint(h), tostring(held(h)), player().mode, lx, ly, lz)
    if done then return true end
    if not held(h) then return lostHold(player(), "on the way to the point") end
    return fail("out of reach: holding group %s, not the point's own triangles", tostring(held(h)))
end

-- plan.route: a way up the body from the ground, step by step, each logged as a ROUTE line:
--   {"ground": [groups]}  a grip from the ground near those groups;  {"climb": [groups], "budget": ticks}
--   {"ledge": [groups], "at": [x, y, z]}  onto a plate by its ledge, "at" a place on its top ("point": i instead aims
--   at weak point i's posed centre, the body-local frame turning with the root only); "reach" the same,
--   standing there without a ledge; {"drop": [groups], "at": [...]} a test aid: dropped onto the body there; a step
--   with "optional": true lets the route go on when it fails;  {"stab": i, "tries": n}  stabs at point i until it is spent,
--   only while the grip is on the point's own triangles; with "at": [x, y, z] (the point's body-local place, model
--   units; plan.scale the spawn scale) a lost hold goes back onto it first;  {"onto": i, "at": [...]}  onto point i's
--   own triangles, by the stick or a walk ("drop_aid": true adds drops onto it, a test aid; "level": d crawls across a top
--   toward it while it is within d of the hold's height, model units);
--   {"wait_motion": name, "budget": ticks}  on the ground until the colossus plays a motion whose name holds `name`;
--   {"dodge": distance, "ticks": n}  a run straight away from the colossus's root for n ticks (or that far);
--   {"grab_walk": [nodes], "ticks": n}  a walk at the first node's place until the body blocks it, then jump and grab;
--   {"top": y, "at": [x, y, z], "side": d}  holding on, a crawl toward "at" until the hold is y above the root and
--   within d of its middle (body-local, model units), then let go to stand there;
--   {"walk": [[x, y, z], ...], "near": d}  standing on the body, a walk through those body-local places in turn (model
--   units), each to within d (default 0.25): round the towers on a back;
--   {"board": [nodes], "ticks": n}  a walk at the node on the ground until standing on the body (a jump when blocked);
--   {"rest": g, "ticks": n, "grab": true}  standing on the body, hands off until the grip is back to g (at most n
--   ticks, default 1800); with "grab", grab held after it to take hold of the surface underfoot;
--   {"touch": [nodes], "ticks": n, "grab": true, "near": d, "jump": j}  a probe: a walk at the node on the ground, TOUCH lines
--   at every mode change and every 30 ticks (what a push wall does on contact);
--   {"fall": [x, y, z], "toward": [x, y, z], "ticks": n}  a probe, a test aid: placed in the air at the body-local
--   place, the stick toward the other one, FALL lines every 5 ticks until standing (with plan.trace_walls, the push
--   and fly wall checks of those ticks)

-- plan.trace_walls: collisionSlideExceptionCheck's calls on ACTION 25 / 26 surfaces (push_wall, fly_wall), counted by
-- action and result (1 the surface collides, 0 the character passes through it).
local wallTally = {}
local function wallTallyText()
    local keys = {}
    for k in pairs(wallTally) do keys[#keys + 1] = k end
    table.sort(keys)
    local out = {}
    for _, k in ipairs(keys) do out[#out + 1] = k .. "=" .. wallTally[k] end
    wallTally = {}
    return #out > 0 and table.concat(out, " ") or "none"
end
if plan.trace_walls then
    local ok, err = pcall(hook.observe, "collisionSlideExceptionCheck", function(calls)
        for i = 1, #calls do
            local c = calls[i]
            local okA, adr = pcall(game.call.GetCollisionDBAttributeAdr, c.collResult)
            if okA and adr and adr ~= 0 then
                local action = (mem.read_u32(adr) >> 26) & 31
                if action == 25 or action == 26 then
                    -- cfg is the filter record on the host stack, not readable by address: the result only.
                    local k = string.format("a%d/ret%d", action, c.ret)
                    wallTally[k] = (wallTally[k] or 0) + 1
                end
            end
        end
    end, 4096)
    if not ok then say("cannot observe collisionSlideExceptionCheck: %s", tostring(err)) end
end

local routeBody -- the colossus a route is on, for the GROUND lines
local function route(h)
    routeBody = h
    local start = player()
    local ok = true
    for k, st in ipairs(plan.route) do
        if not fightOn(h) then ok = false break end
        local what, done
        why = nil
        gripTally, gripLast = {}, nil
        if st.ground then
            what = "ground " .. table.concat(st.ground, ",")
            -- The body standing first: its root `stand` above the ground (the host's ground follow under the game's
            -- leg IK can leave the body sunk for a while after a motion change).
            for t = 1, 6000 do
                local nx, ny, nz = colossus.position(h)
                local ty = colossus.terrain(h, nx, nz)
                if ty and ny - ty > (st.stand or 5) then
                    if t > 1 then say("route: the body stands after %d ticks", t) end
                    break
                end
                coroutine.yield()
            end
            if held(h) then
                done = true
                what = what .. " (already on the body)"
            else
                done = gripFromGround(h, st.ground)
            end
        elseif st.climb then
            what = "climb " .. table.concat(st.climb, ",")
            done = climbTo(h, st.climb, st.budget)
        elseif st.ledge then
            what = "ledge " .. table.concat(st.ledge, ",")
            -- "point": i aims at that weak point's posed centre instead of "at".
            local at = st.at
            if st.point then
                at = function()
                    local ok, _, _, _, x, y, z = pcall(colossus.weak_state, h, st.point)
                    if ok and x then return x, y, z end
                    return bodyPoint(h, st.at or { 0, 0, 0 })
                end
            end
            done = ledgeUp(h, st.ledge, at, st.budget)
        elseif st.drop then
            -- A test aid, as attach is: the player set 3 above a body-local place and dropped with grab held.
            what = "drop " .. table.concat(st.drop, ",")
        elseif st.wait_motion then
            what = "wait for " .. st.wait_motion
            for t = 1, st.budget or 6000 do
                local name = colossus.motion_state(h)
                if name and name:find(st.wait_motion, 1, true) then
                    done = true
                    what = what .. string.format(" (%d ticks)", t)
                    break
                end
                if not fightOn(h) then break end
                coroutine.yield()
            end
            if not done then fail("out of time: the colossus never played it in %d ticks", st.budget or 6000) end
        elseif st.grab_walk then
            -- No placement: a walk at the first node's place on the ground until the body stops the player, then a
            -- jump with grab held.
            what = "walk to " .. table.concat(st.grab_walk, ",") .. " and grab"
            press("", 0)
            local tries = 0
            for _ = 1, (st.ticks or 1200) // 10 do
                if not fightOn(h) or tries >= 6 then break end
                local nx, _, nz = colossus.node(h, st.grab_walk[1])
                local before = stickToward(nx, nz, 10)
                wait(10)
                local p = player()
                local after = math.sqrt((nx - p.x) ^ 2 + (nz - p.z) ^ 2)
                if after > before + 0.5 then
                    stickSense = -stickSense
                elseif math.abs(after - before) < 0.15 and after < (st.near or 25) then
                    tries = tries + 1
                    press("triangle", 6)
                    wait(8)
                    press("r1", 200000)
                    -- holding on (standing on the body, as on a rest spot, is not a grab)
                    local function holding() return held(h) and player().mode:find("GRIP") ~= nil end
                    for _ = 1, 120 do
                        coroutine.yield()
                        if holding() then break end
                    end
                    if holding() then wait(30) end
                    if holding() then
                        done = true
                        what = what .. string.format(" (group %d after %d jumps, %.1f from the node)", held(h), tries,
                            after)
                        break
                    end
                    press("", 0)
                    wait(20)
                end
            end
            if not done then
                local nx, ny, nz = colossus.node(h, st.grab_walk[1])
                local p = player()
                what = what .. string.format(" (%d jumps; the node %.1f across and %.1f above, mode %s)", tries,
                    math.sqrt((nx - p.x) ^ 2 + (nz - p.z) ^ 2), ny - p.y, p.mode)
                fail(tries == 0 and "out of reach: the walk never came up against the body" or
                    "out of reach: %d jumps with grab held caught nothing", tries)
            end
        elseif st.top then
            -- Holding on, crawl toward "at" (body-local, model units; the stick as walkTo steers it) until the hold is
            -- `top` above the root (body-local y) and within `side` of its middle (|x|, default 0.8), then let go and
            -- stand there. Well below the top (a hold on a flank or under the rump) the stick climbs up, sideways
            -- toward "at" as a climb steers.
            what = "onto the top " .. st.top
            local tx, _, tz = bodyPoint(h, st.at or { 0, 0, 0 })
            local ly, up = -1e9, false
            for t = 1, (st.budget or 3000) // 10 do
                if not held(h) or not fightOn(h) then break end
                local lx0
                lx0, ly = colossus.player_local(h)
                up = ly >= st.top and math.abs(lx0) <= (st.side or 0.8)
                if up then break end
                if t % 12 == 0 then
                    local lx, _, lz = colossus.player_local(h)
                    say("top: body-local (%.2f, %.2f, %.2f), group %s, mode %s, grip %.1f", lx, ly, lz, tostring(held(h)),
                        player().mode, player().grip)
                end
                tx, _, tz = bodyPoint(h, st.at or { 0, 0, 0 })
                if ly < st.top - 0.5 then
                    local p = player()
                    local yaw = math.rad(p.yaw)
                    local lateral = (tx - p.x) * math.cos(yaw) - (tz - p.z) * math.sin(yaw)
                    colossus.sticks { lx = math.abs(lateral) > 2 and (lateral > 0 and 1 or -1) or 0, ly = -1, ticks = 10 }
                else
                    stickToward(tx, tz, 10)
                end
                wait(10)
            end
            if held(h) and up then
                press("", 0)
                colossus.sticks { ticks = 1 }
                wait(60)
                local lx, y2, lz = colossus.player_local(h)
                done = held(h) ~= nil and not gripMode(player().mode)
                what = what .. string.format(" (let go at body-local y %.2f, now (%.2f, %.2f, %.2f))", ly, lx, y2, lz)
                if not done then
                    if held(h) then fail("let go on the top but still holding (mode %s)", player().mode)
                    else lostHold(player(), "on letting go at the top") end
                end
            elseif not held(h) then
                lostHold(player(), string.format("below the top, at body-local y %.2f", ly))
            else
                fail("stuck window ended: never %.2f above the root within %.2f of its middle (at body-local y %.2f)",
                    st.top, st.side or 0.8, ly)
            end
        elseif st.walk then
            -- "grab": true walks with grab held (crouched on the body), as a person keeps their footing on a slope.
            what = "walk through " .. #st.walk .. " places" .. (st.grab and " (grab held)" or "")
            press(st.grab and "r1" or "", st.grab and 200000 or 0)
            done = true
            for k, at in ipairs(st.walk) do
                local tx, _, tz = bodyPoint(h, at)
                if not fightOn(h) or not walkTo(h, tx, tz, (st.near or 0.25) * (plan.scale or 1), 60) then
                    done = false
                    what = what .. string.format(" (stopped before place %d)", k)
                    if held(h) then fail("out of time: 600 ticks did not bring the player to place %d", k)
                    else lostHold(player(), string.format("walking to place %d (off the body)", k)) end
                    break
                end
            end
            if st.grab then press("", 0) end
            local lx, ly, lz = colossus.player_local(h)
            what = what .. string.format(" (now body-local (%.2f, %.2f, %.2f))", lx, ly, lz)
        elseif st.board then
            -- No grab and no placement: a walk at the first node's place on the ground (the stick only) until the
            -- player stands on the body, as onto a tail lying on the ground.
            what = "walk onto " .. table.concat(st.board, ",")
            press("", 0)
            local p0, modes, last = player(), {}, nil
            for _ = 1, (st.ticks or 1200) // 10 do
                if not fightOn(h) then break end
                local nx, _, nz = colossus.node(h, st.board[1])
                local before = stickToward(nx, nz, 10)
                wait(10)
                local p = player()
                if p.mode ~= last then modes[#modes + 1], last = p.mode, p.mode end
                local after = math.sqrt((nx - p.x) ^ 2 + (nz - p.z) ^ 2)
                if after > before + 0.5 then stickSense = -stickSense end
                -- Blocked against a low edge: a jump (Triangle) with the stick still on, as a person steps up.
                if math.abs(after - before) < 0.15 and not held(h) then
                    stickToward(nx, nz, 30)
                    press("triangle", 6)
                    wait(30)
                    p = player()
                end
                local function standing(q)
                    return held(h) and (q.mode == "DEFAULT" or q.mode == "RUN" or q.mode:find("WALK") ~= nil)
                end
                if standing(p) then
                    press("", 0)
                    colossus.sticks { ticks = 1 }
                    wait(30)
                    if standing(player()) then
                        done = true
                        break
                    end
                end
            end
            local p = player()
            local lx, ly, lz = colossus.player_local(h)
            what = what .. string.format(" (on group %s at body-local (%.2f, %.2f, %.2f), %.1f above the start; modes %s)",
                tostring(held(h)), lx, ly, lz, p.y - p0.y, table.concat(modes, " "))
            if not done then fail("out of reach: the walk never stood on the body (mode %s)", p.mode) end
        elseif st.rest then
            -- Standing on the body (not holding), the stick and buttons let go until the grip is back to `rest` or
            -- `ticks` (default 1800) pass; with "grab": true, grab held after it to take hold of the surface underfoot.
            what = "rest " .. st.rest
            press("", 0)
            colossus.sticks { ticks = 1 }
            local g0, t = player().grip, 0
            while t < (st.ticks or 1800) and fightOn(h) and held(h) and not gripMode(player().mode)
                and player().grip < st.rest do
                coroutine.yield()
                t = t + 1
            end
            local p = player()
            done = held(h) ~= nil and p.grip >= st.rest
            what = what .. string.format(" (grip %.1f -> %.1f in %d ticks)", g0, p.grip, t)
            if done and st.grab then
                press("r1", 200000)
                for _ = 1, 120 do
                    coroutine.yield()
                    if gripMode(player().mode) then break end
                end
                done = gripMode(player().mode)
                if not done then fail("grab after the rest caught nothing (mode %s)", player().mode) end
            elseif not done then
                if not held(h) then lostHold(p, "resting (off the body)")
                elseif gripMode(p.mode) then fail("holding on, not standing (mode %s)", p.mode)
                else fail("out of time: the grip reached %.1f of %.1f in %d ticks", p.grip, st.rest, t) end
            end
        elseif st.touch then
            -- A probe, not a way up: a walk at the first node's place on the ground for `ticks` (grab held with
            -- "grab": true). Every mode change, and every 30 ticks, is logged as a TOUCH line: the tick, the player's
            -- body-local place, height above the start, distance across from the node, the root's distance, the hp.
            -- Done once the walk came within "near" (default 6) of the node.
            what = "touch " .. table.concat(st.touch, ",")
            press(st.grab and "r1" or "", st.grab and 200000 or 0)
            local p0, t0, last, nearest, modes = player(), tick, nil, 1e9, {}
            for t = 1, (st.ticks or 1200) // 5 do
                if not fightOn(h) then break end
                local nx, _, nz = colossus.node(h, st.touch[1])
                local before = stickToward(nx, nz, 5)
                wait(5)
                local p = player()
                local across = math.sqrt((nx - p.x) ^ 2 + (nz - p.z) ^ 2)
                nearest = math.min(nearest, across)
                -- "jump": d, a running jump (Triangle) at the node every second once within d of it.
                if st.jump and across < st.jump and t % 12 == 0 then press(st.grab and "r1+triangle" or "triangle", 6) end
                if across > before + 0.5 and across > (st.near or 6) then stickSense = -stickSense end
                if p.mode ~= last or t % 6 == 0 then
                    local lx, ly, lz = colossus.player_local(h)
                    local rx, _, rz = colossus.position(h)
                    say("TOUCH t %d mode %s body-local (%.2f, %.2f, %.2f) height %.1f across %.1f root %.1f hp %.0f " ..
                        "held %s walls %s", tick - t0, p.mode, lx, ly, lz, p.y - p0.y, across,
                        math.sqrt((rx - p.x) ^ 2 + (rz - p.z) ^ 2), p.hp, tostring(held(h)), wallTallyText())
                    if p.mode ~= last then modes[#modes + 1] = p.mode .. "@" .. (tick - t0) end
                    last = p.mode
                end
            end
            press("", 0)
            local p = player()
            done = nearest < (st.near or 6)
            what = what .. string.format(" (nearest %.1f; modes %s; now %.1f above the start, hp %.0f)", nearest,
                table.concat(modes, " "), p.y - p0.y, p.hp)
            if not done then fail("out of reach: the walk came no nearer than %.1f to the node", nearest) end
        elseif st.fall then
            -- A probe and a test aid: placed in the air at a body-local place, the stick held toward another, FALL
            -- lines every 5 ticks (mode, body-local place, height above the ground below, wall checks) until standing.
            what = string.format("fall from (%.2f, %.2f, %.2f)", st.fall[1], st.fall[2], st.fall[3])
            press("", 0)
            local fx, fy, fz = bodyPoint(h, st.fall)
            for _ = 1, 4 do
                colossus.place_player(fx, fy, fz, 0)
                coroutine.yield()
            end
            aids.drops = aids.drops + 1
            say("FALL wall checks before it: %s", wallTallyText())
            local t0, modes, last, minX = tick, {}, nil, 1e9
            for t = 1, (st.ticks or 300) // 5 do
                local tx, _, tz = bodyPoint(h, st.toward)
                stickToward(tx, tz, 5)
                wait(5)
                local p = player()
                local lx, ly, lz = colossus.player_local(h)
                local ground = colossus.terrain(h, p.x, p.z)
                minX = math.min(minX, math.abs(lx))
                say("FALL t %d mode %s body-local (%.2f, %.2f, %.2f) above ground %.1f hp %.0f walls %s", tick - t0,
                    p.mode, lx, ly, lz, ground and p.y - ground or -1, p.hp, wallTallyText())
                if p.mode ~= last then modes[#modes + 1] = p.mode .. "@" .. (tick - t0) end
                last = p.mode
                if t > 4 and not p.mode:find("FALL") and not p.mode:find("JUMP") then break end
            end
            press("", 0)
            done = true
            what = what .. string.format(" (modes %s; nearest |x| to the centre %.2f)", table.concat(modes, " "), minX)
        elseif st.dodge then
            what = "dodge " .. st.dodge
            local p0 = player()
            local rx, _, rz = colossus.position(h)
            local dx, dz = p0.x - rx, p0.z - rz
            local l = math.max(0.001, math.sqrt(dx * dx + dz * dz))
            local tx, tz = p0.x + dx / l * st.dodge, p0.z + dz / l * st.dodge
            press("", 0)
            for _ = 1, (st.ticks or 240) // 10 do
                if stickToward(tx, tz, 10) < 1 then break end
                wait(10)
            end
            local p1 = player()
            done = true
            what = what .. string.format(" (ran %.1f)", math.sqrt((p1.x - p0.x) ^ 2 + (p1.z - p0.z) ^ 2))
        end
        if st.drop and held(h) and inList(held(h), st.drop) then
            done = true -- already there: no drop
            what = what .. " (already on it)"
        elseif st.drop then
            press("", 0)
            local tx, ty, tz = bodyPoint(h, st.at)
            press("r1", 200000)
            for _ = 1, 4 do
                colossus.place_player(tx, ty + 3, tz, 0)
                coroutine.yield()
            end
            local lx, ly, lz = colossus.player_local(h)
            for _ = 1, 300 do
                coroutine.yield()
                if held(h) then wait(30) break end
            end
            local ax, ay, az = colossus.player_local(h)
            say("drop: placed at body-local (%.2f, %.2f, %.2f), now (%.2f, %.2f, %.2f) on group %s, mode %s", lx, ly, lz,
                ax, ay, az, tostring(held(h)), player().mode)
            aids.drops = aids.drops + 1
            done = held(h) and inList(held(h), st.drop) or false
            if not done then fail("the drop landed on group %s, mode %s", tostring(held(h)), player().mode) end
        elseif st.reach then
            what = "reach " .. table.concat(st.reach, ",")
            done = ledgeUp(h, st.reach, st.at, st.budget, true)
        elseif st.onto then
            what = "onto " .. st.onto
            done = ontoPoint(h, st.onto, st.at, st)
        elseif st.stab then
            -- A stab is charged only while the grip is on the point's own triangles ("at" its place: a lost hold
            -- goes back onto it first, as the "onto" step does).
            what = "stab " .. st.stab
            local struck, n = 0, 0
            for _ = 1, st.tries or 8 do
                if not fightOn(h) then break end
                if heldPoint(h) ~= st.stab and not (st.at and ontoPoint(h, st.stab, st.at, st)) then
                    say("stab on point %d: not held (point %d, group %s, mode %s), no stab", st.stab, heldPoint(h),
                        tostring(held(h)), player().mode)
                    if not why then fail("not on the point: point %d, group %s", heldPoint(h), tostring(held(h))) end
                    break
                end
                n = n + 1
                local took, hung = stab(h, st.stab)
                struck = struck + took
                if colossus.weak_state(h, st.stab) <= 0.01 or colossus.state(h) ~= "ready" then break end
                if took <= 0.001 and hung and st.at then
                    -- Hanging by the hands the raise drops back into the hang: let go and take the point again.
                    press("", 0)
                    wait(30)
                end
            end
            done = struck > 0
            if not done and not why then fail("%d stabs on the point took no life", n) end
            what = what .. string.format(" (%d stabs, %.2f life taken, %.2f left)", n, struck,
                colossus.state(h) == "ready" and colossus.weak_state(h, st.stab) or 0)
        end
        local p = player()
        if not done and not why and not fightOn(h) then why = "the fight ended" end
        say("ROUTE step %d (%s): %s; %.1f above the start, group %s, mode %s, grip %.1f%s", k, what,
            done and "done" or "FAILED", p.y - start.y, tostring(held(h)), p.mode, p.grip,
            done and "" or ("; why: " .. (why or "not recorded")))
        local modes = {}
        for m, e in pairs(gripTally) do
            if e[1] >= 10 then modes[#modes + 1] = { m, e[1], e[2] } end
        end
        table.sort(modes, function(a, b) return a[2] > b[2] end)
        local parts = {}
        for _, e in ipairs(modes) do
            parts[#parts + 1] = string.format("%s %d ticks %+.1f (%+.2f a second)", e[1], e[2], e[3], e[3] / e[2] * 60)
        end
        say("GRIP step %d: %s", k, #parts > 0 and table.concat(parts, ", ") or "no mode held 10 ticks")
        gripTally = nil
        if not done and not st.optional then
            ok = false
            break
        end
    end
    say("ROUTE %s", ok and "complete" or "stopped")
    return ok
end

-- plan.hold_test: before the fight, the first point is held for that many ticks without a stab (dropped onto again
-- whenever the player is off it); the feet-off losses (GRIP2 -> a hang) and the reattaches are counted.
local function holdTest(h, ticks)
    local groups = POINT_GROUPS[plan.hold_point or 1]
    local losses, reattaches, onTicks, last = 0, 0, 0, nil
    local t = 0
    while t < ticks and fightOn(h) do
        if not held(h) or not inList(held(h), groups) then
            press("", 0)
            wait(20)
            reattaches = reattaches + 1
            if not dropOn(h, groups, reattaches) then attach(h, groups) end
            t = t + 60
        end
        local m = player().mode
        if last and last:sub(1, 5) == "GRIP2" and m:sub(1, 4) == "HANG" then losses = losses + 1 end
        if held(h) then onTicks = onTicks + 1 end
        last = m
        if plan.hold_move then
            -- colossus.move walks the body at hold_move units a second, ahead and back by turns of 300 ticks.
            local x, _, z, yaw = colossus.position(h)
            local v = plan.hold_move / 60 * ((t // 300) % 2 == 0 and 1 or -1)
            colossus.move(h, x + math.sin(math.rad(yaw)) * v, z + math.cos(math.rad(yaw)) * v, yaw)
        end
        coroutine.yield()
        t = t + 1
    end
    say("hold test on colossus %d: %d ticks held, %d feet-off losses, %d reattaches", h, onTicks, losses, reattaches)
    press("", 0)
    wait(60)
end

local function win(h)
    topUp = plan.top_up ~= false -- plan.top_up false: life, grip and death as a person has them
    if plan.hold_test then holdTest(h, plan.hold_test) end
    local weapon = game.call.getSelectWeapon()
    say("selected weapon %d", weapon)
    if weapon ~= 1 then game.call.setSelectWeapon(1) end -- the sword (a loaded game may hold the bow)
    wait(60)
    local routed
    if plan.route then
        press("square", 6) -- on the ground: draws the sword
        wait(60)
        routed = route(h)
    end
    local lightDone = {}
    local stabs, attaches, falls, climbs = 0, 0, 0, 0
    -- A grab that leaves the player hanging by the hands drops every raise back into the hang: after two stabs in a
    -- row that strike nothing and pass through a hang or a float, the player lets go and grabs again elsewhere.
    local missed, regrabs = 0, 0
    local climbedStage = {}
    while not plan.route_only and fightOn(h) and stabs < (plan.max_stabs or 80) and
        attaches < 2 * (plan.max_stabs or 80) do
        local target
        for i = 1, #POINT_GROUPS do
            local ok, rem, _, open = pcall(colossus.weak_state, h, i)
            if ok and open and rem > 0.01 then target = i break end
        end
        if not target then
            wait(30)
        else
            if not held(h) or not inList(held(h), POINT_GROUPS[target]) then
                press("", 0)
                wait(20)
                if not held(h) and not plan.no_draw then
                    press("square", 6) -- on the ground: draws the sword, or a stab does nothing
                    wait(60)
                end
                attaches = attaches + 1
                -- Each stage's first point is climbed to from the ground; a failed climb, and the later reaches,
                -- are placements beside the point (attach), so the fight can still be finished.
                local stage = math.floor((target + 1) / 2)
                -- The sword light from the ground on the first open point, high (stage 1) and low (stage 3).
                if (stage == 1 or stage == 3) and not lightDone[stage] and not held(h) and not plan.no_light then
                    lightDone[stage] = true
                    for _, dist in ipairs({ 30, 45 }) do swordLight(h, POINT_GROUPS[target][1], dist) end
                end
                local climbed = false
                if not climbedStage[stage] and not plan.no_climb then
                    climbedStage[stage] = "tried"
                    for try = 1, 3 do
                        if not fightOn(h) then break end
                        local on = held(h) or gripFromGround(h, POINT_GROUPS[target])
                        say("climb try %d to point %d (stage %d): %s", try, target, stage,
                            on and ("on group " .. tostring(held(h))) or "no grip from the ground")
                        if on and climbTo(h, POINT_GROUPS[target]) then
                            climbed = true
                            break
                        end
                        press("", 0)
                        wait(120)
                    end
                    if climbed then
                        climbs = climbs + 1
                        climbedStage[stage] = "climbed"
                    end
                end
                -- A regrab tries the side placements first every other time.
                if not climbed and plan.attach_top and regrabs % 2 == 1 and attach(h, POINT_GROUPS[target], regrabs) then
                    climbed = true
                end
                if not climbed and plan.attach_top and dropOn(h, POINT_GROUPS[target], regrabs) then
                    climbed = true
                end
                -- No side placement held (a part that sways or a body that stomps): a drop from above.
                if not climbed and not attach(h, POINT_GROUPS[target], regrabs) and
                    (plan.attach_top or not dropOn(h, POINT_GROUPS[target], regrabs)) then
                    say("could not attach to point %d", target)
                    wait(120)
                end
                -- Caught beside the point: a stab there strikes a closed surface, so let go and reach again.
                if plan.attach_top and held(h) and not inList(held(h), POINT_GROUPS[target]) then
                    regrabs = regrabs + 1
                    say("regrab %d: caught group %d beside point %d", regrabs, held(h), target)
                    press("", 0)
                    wait(90)
                end
            end
            if held(h) and (not plan.attach_top or inList(held(h), POINT_GROUPS[target])) and fightOn(h) then
                local struck, hung = stab(h, target)
                stabs = stabs + 1
                if not held(h) then falls = falls + 1 end
                -- A thrust that strikes nothing twice, hanging or held still on a spot where the blade meets no
                -- surface of the point: let go and reach the point again from another spot.
                missed = struck > 0.001 and 0 or missed + 1
                if missed >= 2 and held(h) and fightOn(h) then
                    regrabs = regrabs + 1
                    say("regrab %d: %d stabs in a row struck nothing on group %d, mode %s", regrabs, missed,
                        held(h), player().mode)
                    missed = 0
                    press("", 0)
                    wait(90)
                end
            end
        end
    end
    say("win: %d stabs, %d tries to reach a point, %d of them by climbing, %d falls, %d regrabs, state %s; climbs " ..
        "by stage %s %s %s", stabs, attaches, climbs, falls, regrabs, colossus.state(h), tostring(climbedStage[1]),
        tostring(climbedStage[2]), tostring(climbedStage[3]))
    -- One line a tool reads: the route's verdict, felled or not, and every test aid that ran.
    say("RESULT route %s, felled %s, aids: placements %d, drops %d, hp topped up %.1f, grip topped up %.1f, " ..
        "largest loss in a tick %.1f (death off), ground placements %d",
        routed == nil and "none" or (routed and "complete" or "stopped"),
        colossus.state(h) == "defeated" and "yes" or "no", aids.placed, aids.drops, aids.hp, aids.grip, aids.worst,
        aids.ground)
    press("", 0)
    topUp = false
    mem.write_u32(mem.cell_info("playerEnableDeath").address, 1)
    -- plan.route_only and the colossus still up: the player falls, so the mod's own ending runs and the run goes on
    -- to its results.
    if plan.route_only and fightOn(h) then
        say("route only: the colossus still up; the player gives up (life set to 0)")
        game.call.setPlayerHp(0)
    end
end

-- Standing where Dormin will come to strike, low on life (or, with plan.lethal, struck by the lethal sheet type).
local function die(h)
    wait(120)
    if plan.lethal then
        -- The lethal sheet type (2) at full life: a host blow at the player's own place, damage 1.
        local lx, ly, lz = colossus.player_local(h)
        colossus.hurt_player(h, { at = { lx, ly, lz }, radius = 2, damage = 1, type = 2 })
        say("lethal blow sent at full life")
    end
    local last = nil
    for t = 1, 9000 do
        local p = player()
        if p and t % 300 == 0 then say("waiting for the blow: hp %.1f mode %s", p.hp, p.mode) end
        if not p or p.hp <= 0 or p.mode == "DEATH" then
            say("died: hp %s mode %s", p and tostring(p.hp) or "?", p and p.mode or "?")
            return
        end
        if p and last and p.hp < last - 0.5 then
            say("a blow landed: hp %.1f -> %.1f", last, p.hp)
        end
        -- Held at 10 life (a test aid; the life regenerates): one landed blow of 18 or more ends it.
        if p and not plan.lethal and p.hp > 10 then
            game.call.setPlayerHp(10)
            p.hp = 10
        end
        if p then last = p.hp end
        coroutine.yield()
    end
    say("still alive after 9000 ticks")
end

-- ------------------------------------------------------------------ the run

local function chooseOnTitle()
    waitTitle()
    step("title")
    -- R1 opens the list over the title's own; when the attract scene has taken the title, Start brings it back.
    local open
    for n = 1, 20 do
        local f0 = titleFrames()
        press("r1")
        wait(12)
        _, _, _, open = colossus.results_open()
        if open then break end
        wait(60)
        if titleFrames() == f0 then press("start") wait(120) end
    end
    say("custom colossi list open: %s", tostring(open))
    press("cross")
    wait(30)
    if plan.entry == "save" then
        -- The list opened the title's Load Game: cross until play begins (the card's slot and its prompts); no title
        -- frame and no load running is the attract scene's Press Start screen, which takes Start.
        for n = 1, 40 do
            local f0 = titleFrames()
            wait(150)
            local busy, done = cellU32("titleLoadBusy"), cellU32("titleLoadFileDoneFlag")
            local drawn = titleFrames() > f0
            say("load: try %d, title frames %d (%s), load busy %d done %d, in play %s", n, titleFrames(),
                drawn and "drawn" or "none", busy, done, tostring(inPlay()))
            if not drawn and inPlay() then break end -- the load-busy cell stays 1 into play
            press((drawn or busy ~= 0 or done ~= 0) and "cross" or "start")
        end
    end
end

-- colossus.place on h: held in the air at a given y, then back on the ground where it was.
local function placeProbe(h)
    local x, y, z, yaw = colossus.position(h)
    colossus.place(h, { x = x + 6, z = z + 6, y = y + 25, yaw = yaw + 90 })
    wait(60)
    local ax, ay, az, ayaw = colossus.position(h)
    say("place probe %d: asked (%.2f, %.2f, %.2f) yaw %.1f, held at (%.2f, %.2f, %.2f) yaw %.1f after 60 ticks", h,
        x + 6, y + 25, z + 6, yaw + 90, ax, ay, az, ayaw)
    colossus.place(h, { x = x, z = z, yaw = yaw })
    wait(120)
    local bx, by, bz = colossus.position(h)
    local ground = colossus.terrain(h, bx, bz)
    say("place probe %d: back on the ground at (%.2f, %.2f, %.2f), was (%.2f, %.2f, %.2f), terrain %.2f", h, bx, by,
        bz, x, y, z, ground or -999)
end

-- Blows at the player's own place: the strong one alone, then a strong and a weak one from two colossi in the same
-- tick, in both orders; the life each set took is logged. The game keeps a hit while its lock lasts and lets only a
-- stronger one through (setDamageSheetFromObj), so a set takes the strong blow's life in either order. Life is reset
-- between them and death is off.
local STRONG, WEAK = { damage = 25, power = 2 }, { damage = 10, power = 1 }
local function doubleBlow()
    local hs = colossus.list()
    table.sort(hs)
    if #hs < 2 then return end
    mem.write_u32(mem.cell_info("playerEnableDeath").address, 0)
    local function blows(list)
        game.call.setPlayerHp(game.call.getPlayerMaxHp())
        wait(120)
        local hp0 = player().hp
        for _, b in ipairs(list) do
            local lx, ly, lz = colossus.player_local(b[1])
            colossus.hurt_player(b[1], { at = { lx, ly + 1, lz }, radius = 3, damage = b[2].damage,
                power = b[2].power, type = 1 })
        end
        local low = hp0
        for _ = 1, 120 do
            coroutine.yield()
            low = math.min(low, player().hp)
        end
        return hp0 - low
    end
    local one = blows({ { hs[1], STRONG } })
    local weak = blows({ { hs[1], WEAK } })
    local strongFirst = blows({ { hs[1], STRONG }, { hs[2], WEAK } })
    local weakFirst = blows({ { hs[1], WEAK }, { hs[2], STRONG } })
    say("double blow: the strong blow alone took %.2f life, the weak alone %.2f; in one tick, strong then weak %.2f, " ..
        "weak then strong %.2f", one, weak, strongFirst, weakFirst)
    game.call.setPlayerHp(game.call.getPlayerMaxHp())
    mem.write_u32(mem.cell_info("playerEnableDeath").address, 1)
end

-- The camera's boss view, on the ground: each candidate key held for 90 ticks, the interest calls it made counted.
local function interestProbe(h)
    press("", 0)
    wait(60)
    for _, key in ipairs({ "l1", "l2", "r2" }) do
        local n0 = interest.total
        press(key, 90)
        wait(100)
        say("boss view %s held on colossus %d (focus %s, key cell %s): %d interest calls", key, h,
            tostring(colossus.focus()), tostring(game.call.getBossInterestKey()), interest.total - n0)
    end
end

-- Every colossus up, in handle order, fought to its fall.
local function winAll()
    local hs = colossus.list()
    table.sort(hs, plan.reverse and function(a, b) return a > b end or nil)
    say("colossi up: %d (handles %s), focus %s", #hs, table.concat(hs, ","), tostring(colossus.focus()))
    for _, h in ipairs(hs) do
        if colossus.state(h) == "ready" then
            local life, max = colossus.life(h)
            say("fighting colossus %d: life %.2f/%.2f, focus %s", h, life, max, tostring(colossus.focus()))
            if plan.trace_interest and h ~= hs[1] then interestProbe(h) end
            fighting = h
            win(h)
            fighting = nil
            say("colossus %d: state %s, life %.2f", h, colossus.state(h), (colossus.life(h)))
        end
        local p = player()
        if not p or p.hp <= 0 or colossus.results_open() then break end
    end
    local felled = 0
    for _, h in ipairs(hs) do felled = felled + (colossus.state(h) == "defeated" and 1 or 0) end
    say("felled %d of %d", felled, #hs)
end

local function main()
    for n, kind in ipairs(plan.fights) do
        chooseOnTitle()
        assert(waitPlay(), "never reached play")
        step("in-play-" .. n)
        local hash0 = colossus.story_hash()
        local h
        repeat
            coroutine.yield()
            h = colossus.list()[1]
        until h
        step("spawned-" .. n)
        if plan.trigger then
            -- The mod's trigger zone {x, z, r}: walked into with the stick, then the intro the mod plays waited out.
            local tx, tz, tr = plan.trigger[1], plan.trigger[2], plan.trigger[3] or 4
            local d
            for _ = 1, 360 do
                if cutscene.active() then break end
                d = stickToward(tx, tz, 10)
                if d < tr * 0.3 then break end
                wait(10)
            end
            colossus.sticks { ticks = 1 }
            local p = player()
            say("TRIGGER walked to (%.1f, %.1f): %.1f from the zone's centre, cutscene %s", p.x, p.z,
                math.sqrt((p.x - tx) ^ 2 + (p.z - tz) ^ 2), tostring(cutscene.active()))
            for _ = 1, 120 do -- the intro starts within a tick or two of the walk-in
                if cutscene.active() then break end
                coroutine.yield()
            end
            local ticks = 0
            while cutscene.active() do
                coroutine.yield()
                ticks = ticks + 1
            end
            say("TRIGGER intro over after %d ticks", ticks)
            step("triggered-" .. n)
        end
        repeat
            coroutine.yield()
            local _, _, open = colossus.weak_state(h, 1)
        until open
        step("fight-on-" .. n)
        local _, shown0 = colossus.results_open()
        if plan.multi then
            local n0 = #colossus.list()
            for _ = 1, 600 do
                if #colossus.list() > n0 then n0 = #colossus.list() end
                coroutine.yield()
            end
            if plan.place_probe then
                local hs = colossus.list()
                table.sort(hs)
                placeProbe(hs[#hs])
            end
            if plan.double_blow then doubleBlow() end
        end
        if kind == "win" and plan.multi then
            winAll()
        elseif kind == "win" then
            win(h)
        else
            die(h)
        end
        step("fight-over-" .. n)
        repeat
            coroutine.yield()
            local _, shown = colossus.results_open()
        until shown > shown0
        step("results-" .. n)
        -- A cross every half second until it closes: the popup takes one after it has shown for a second of its own
        -- clock (the frame time, which a slow headless run stretches).
        while colossus.results_open() do
            press("cross", 6)
            wait(30)
        end
        -- The story bytes once the colossus is gone, against the ones at the start of play.
        for _ = 1, 3000 do
            local ok, st = pcall(colossus.state, h)
            if not ok or st == "gone" then break end
            coroutine.yield()
        end
        local hash1 = colossus.story_hash()
        say("STORY hash %08x at the start of play, %08x once the colossus is gone (%s)", hash0, hash1,
            hash0 == hash1 and "same" or "DIFFERS")
        if plan.entry == "save" then
            -- Back once Reminiscence's end (st_gameflow state 5) has run its checkpoint restart.
            local seen = false
            for _ = 1, 20000 do
                local st = cellU32("gameflowState")
                if st == 5 then seen = true elseif seen then break end
                coroutine.yield()
            end
            waitPlay()
            local p = player()
            step("returned-" .. n)
            say("back in play at (%.2f, %.2f, %.2f) hp %.1f mode %s", p.x, p.y, p.z, p.hp, p.mode)
            wait(plan.idle)
            p = player()
            say("%d ticks later: (%.2f, %.2f, %.2f) hp %.1f mode %s", plan.idle, p.x, p.y, p.z, p.hp, p.mode)
            if n < #plan.fights then colossus.to_title() end
        else
            waitTitle()
            step("returned-" .. n)
            wait(plan.idle)
            say("%d ticks at the title", plan.idle)
            if plan.attract_start then
                -- Start while the attract scene has the screen (no title frame for 60 ticks): the title comes back.
                local f0, still = titleFrames(), 0
                for _ = 1, 6000 do
                    still = titleFrames() == f0 and still + 1 or 0
                    f0 = titleFrames()
                    if still >= 60 then break end
                    coroutine.yield()
                end
                press("start")
                local t0 = tick
                while titleFrames() == f0 and tick - t0 < 6000 do coroutine.yield() end
                say("start in the attract scene: the title back after %d ticks", tick - t0)
            end
        end
    end
    step("done")
end

-- plan.trace_damage: what the damage path does with the colossus's blows, once a tick.
if plan.trace_damage then
    for _, name in ipairs({ "SendDamageLetter", "testDamageLetterSphere", "setDamageSheetFromObj", "addPlayerHp" }) do
        local ok, err = pcall(hook.observe, name, function(calls)
            if name == "addPlayerHp" and calls[1].delta >= 0 then return end
            local rets = {}
            for i = 1, math.min(#calls, 6) do
                rets[#rets + 1] = name == "addPlayerHp" and string.format("%.2f", calls[i].delta) or tostring(calls[i].ret)
            end
            say("%s: %d calls, results %s", name, #calls, table.concat(rets, " "))
        end, 16)
        if not ok then say("cannot observe %s: %s", name, tostring(err)) end
    end
    local function dmgLine(tag, d)
        local sh = mem.read_u32(d + 0x50)
        say("%s: dmg %08x kind %d sheet %08x lock %d %.2f f5c %.2f f64 %.2f f68 %.2f", tag, d, mem.read_u32(d),
            sh, mem.read_u32(d + 0x54), mem.read_f32(d + 0x58), mem.read_f32(d + 0x5C), mem.read_f32(d + 0x64),
            mem.read_f32(d + 0x68))
    end
    local ok2, err2 = pcall(hook.observe, "CheckDamageLetter", function(calls)
        for i = 1, #calls do
            local okc, d = pcall(game.call.GetDamageClass, calls[i].obj)
            local ld = calls[i].letterData
            local lw = type(ld) == "number" and ld or struct.address(ld)
            if okc and d then dmgLine(string.format("letter to %08x [%d, %08x, %08x, %08x, %.2f]", calls[i].obj, mem.read_u32(lw), mem.read_u32(lw + 0x10), mem.read_u32(lw + 0x14), mem.read_u32(lw + 0x18), mem.read_f32(lw + 0x18)), type(d) == "number" and d or struct.address(d)) end
        end
    end, 8)
    if not ok2 then say("cannot observe CheckDamageLetter twice: %s", tostring(err2)) end
    local okp, errp = pcall(hook.observe, "processCharacterActionDamage", function(calls)
        if #calls > 1 then say("processCharacterActionDamage: %d calls", #calls) end
    end, 8)
    if not okp then say("cannot observe processCharacterActionDamage: %s", tostring(errp)) end
    local okg, errg = pcall(hook.observe, "GetDamagerClassDamageSheetType", function(calls)
        local d = calls[1].damagerClass
        local sh = mem.read_u32(d + 0x50)
        local tt = mem.read_u32(mem.cell_info("damageTableTypeCell").address)
        say("sheet type %s: dmg %08x sheet %08x lock %d %.2f f64 %.2f f68 %.2f table %d; sheet power %d type %d/%d dmg %.1f/%.1f",
            tostring(calls[1].ret), d, sh, mem.read_u32(d + 0x54), mem.read_f32(d + 0x58), mem.read_f32(d + 0x64),
            mem.read_f32(d + 0x68), tt, sh ~= 0 and mem.read_u16(sh + 8) or -1, sh ~= 0 and mem.read_u32(sh + 0x10) or -1,
            sh ~= 0 and mem.read_u32(sh + 0x18) or -1, sh ~= 0 and mem.read_f32(sh + 0x14) or -1,
            sh ~= 0 and mem.read_f32(sh + 0x1C) or -1)
    end, 4)
    if not okg then say("cannot observe GetDamagerClassDamageSheetType: %s", tostring(errg)) end
end

-- plan.trace_interest: the camera's boss interest, counted between reports.
if plan.trace_interest then
    for _, name in ipairs({ "GAMEUTIL_get_boss_interest_position", "getBossOrDefaultPosition" }) do
        local ok, err = pcall(hook.observe, name, function(calls)
            for _, c in ipairs(calls) do
                if name == "getBossOrDefaultPosition" then
                    interest.other = interest.other + 1
                else
                    interest.n = interest.n + 1
                    interest.total = interest.total + 1
                    interest.hits = interest.hits + (c.ret == 1 and 1 or 0)
                end
            end
        end, 64)
        if not ok then say("cannot observe %s: %s", name, tostring(err)) end
    end
end

-- plan.trace_stab: how far each stab gets down the sword's hit path, counted between stabs.
STAB_TRACE = { "updatePowerWork", "handleCollisionTwoBoneRayWeapon", "SendCharaAttackMsg",
    "SCRGetBossPartsDamageFromColAttr", "updateAttackPowerDecay" }
stabCalls = {}
if plan.trace_stab then
    STAB_TRACE[#STAB_TRACE + 1] = "CheckDamageLetter"
    for _, name in ipairs(STAB_TRACE) do
        local ok, err = pcall(hook.observe, name, function(calls)
            stabCalls[name] = (stabCalls[name] or 0) + #calls
            if name == "SendCharaAttackMsg" and stabCount > 0 then
                for _, c in ipairs(calls) do
                    say("attack msg %.1f from %08x to %08x (%s)", c.attackParam, c.attackObj, c.targetObj,
                        tostring(c.param5))
                end
            end
        end, 64)
        if not ok then say("cannot observe %s: %s", name, tostring(err)) end
    end
end

local co = coroutine.create(main)

-- plan.trace_state: the game's flow cells and the player, every 120 ticks.

-- The ground under the player as the game holds it (read-only): GROUND lines during a route, at each mode change and
-- every 30 ticks on the body, with the parent plane's slope (ParentPlaneSlope), its average, the upward angle, the
-- plane and the surface attribute. On a change into a tumble, slip, slide or fall: the player's control-row sets
-- that passed on the two ticks before (CheckControlDef, the motion graph's transitions). Each mode's own table
-- (collisionSubtaskDispatch's rows on cc.controlMode) once, the first time the mode runs: a row's conditions all
-- hold for its transition; "lo..hi" is the range (-99999 open), "not" a row that holds outside it (invert 0).
local KIND = {
    [0x02] = "ParentPlaneSlope", [0x03] = "ParentPlaneSlopeAverage", [0x04] = "ParentColAttr",
    [0x16] = "ParentPlaneUpwardEdgeSlope", [0x17] = "ParentPlaneUpperPlaneSlope", [0x18] = "ParentUpperPlaneAttr",
    [0x1C] = "UpperPlaneSlope", [0x25] = "VColPlaneSlope", [0x26] = "HColFound", [0x27] = "HColAttr",
    [0x28] = "HColSlope", [0x2E] = "NipPlaneSlope", [0x36] = "ControlMode", [0x3A] = "LostGround",
    [0x40] = "StickLength", [0x54] = "CurAnimation",
}
-- The orientation-kind records a row's handler can be (collisionSubtaskDispatch compares against these).
local groundKinds = {}
for _, k in ipairs({ "CTRLCHANGE", "SLIP", "NOCLIMBABLESLIP" }) do
    local ok, c = pcall(mem.cell_info, "MotOriKind_" .. k)
    if ok and c then
        local okv, v = pcall(mem.read_u32, c.address)
        if okv then groundKinds[v] = " " .. k end
    end
end
local ground = { cc = nil, mode = nil, passed = {}, tables = {}, lastTick = 0 }
local function groundClass()
    if ground.cc == nil or tick % 30 == 0 then
        local ok, c = pcall(function()
            local obj = game.call.SCRGetFirstObj(struct.address(cell.gcGlobalVar, "playerGroup"))
            if obj == nil or obj == 0 then return nil end
            return struct.ScriptCharObj(obj).scriptCharacter20.character70
        end)
        ground.cc = ok and c or nil
    end
    return ground.cc
end
local function backRef(ref, dataAt)
    local w = mem.read_u32(ref)
    local back, index = w & 0x3FFFF, (w >> 18) & 0xFFF
    if back == 0 then return nil end
    local head = mem.read_u32(ref - back)
    if head == 0 or head == 0xFFFFFFFF then return nil end
    local size = dataAt and 0x30 or mem.read_u32(mem.read_u32(head + 8) + 0xC)
    return mem.read_u32(head + 0x10) + index * size, head, index
end
local function condText(row)
    local out = {}
    for _ = 1, 16 do
        local kind = mem.read_u32(row)
        if kind == 1 then break end
        local lo, hi = mem.read_f32(row + 4), mem.read_f32(row + 0xC)
        local m = string.format("%x%08x", mem.read_u32(row + 0x1C), mem.read_u32(row + 0x18))
        local cmp = string.format("%x%08x", mem.read_u32(row + 0x24), mem.read_u32(row + 0x20))
        local attr = m ~= "ffffffffffffffff" and string.format(" mask %s cmp %s", m, cmp) or ""
        out[#out + 1] = string.format("%s%s %.1f..%.1f%s", mem.read_u32(row + 0x28) == 0 and "not " or "",
            KIND[kind] or string.format("kind%02x", kind), lo, hi, attr)
        row = row + 0x30
    end
    return table.concat(out, ", ")
end
local function groundText(c)
    local ok, s = pcall(function()
        local pl = c.parentPlane
        return string.format("slope %.1f avg %.1f upward %.1f turnY %.1f plane (%.3f, %.3f, %.3f) attr %x limit %d",
            c.parentPlaneSlopeDegree, c.parentPlaneSlopeAverage, c.slopeUpwardAngleAverage, c.parentPlaneTurnYAngle,
            pl[0], pl[1], pl[2], c.parentColAttr & 0xFFFFFFFF, c.slopeLimitEnable)
    end)
    local okv, v = pcall(function()
        local d = c.controlDef
        return string.format(" ground velocity change (%.1f, %.1f, %.1f)", d.groundVelocityDeltaDirX,
            d.groundVelocityDeltaDirY, d.groundVelocityDeltaDirZ)
    end)
    return (ok and s or ("ground unread: " .. tostring(s))) .. (okv and v or "")
end
pcall(hook.observe, "CheckControlDef", function(calls)
    if not gripTally then return end
    local c = ground.cc
    if not c then return end
    local me = struct.address(c)
    local now = {}
    for i = 1, #calls do
        local k = calls[i]
        if k.cc == me and k.ret ~= nil and k.ret ~= 0 and k.ret ~= false then now[#now + 1] = k.childRef end
    end
    ground.passed[tick % 3] = now
end, 4096)
pcall(hook.observe, "collisionSubtaskDispatch", function(calls)
    if not gripTally then return end
    local c = ground.cc
    if not c then return end
    local me = struct.address(c)
    for i = 1, #calls do
        if calls[i].charClass == me then
            local p = player()
            local name = p and p.mode or "?"
            if ground.tables[name] then return end
            ground.tables[name] = true
            local ok, err = pcall(function()
                local headRec = mem.read_u32(struct.address(c, "controlMode"))
                if headRec == 0 then return end
                local rows, head = backRef(headRec)
                if not rows then return end
                local n = math.min(mem.read_u32(head + 0xC), 200)
                say("TABLE %s: head ref %08x, rows %08x, %d rows", name, headRec, rows, n)
                for r = 0, n - 1 do
                    local row = rows + r * 16
                    local cond = backRef(row, true)
                    local hrec = backRef(row + 8)
                    local okd, dest = pcall(backRef, row + 12)
                    say("TABLE %s[%d] handler %08x%s%s: %s", name, r, hrec or 0, groundKinds[hrec or 0] or "",
                        okd and dest and string.format(" to %08x", dest) or "", cond and condText(cond) or "-")
                end
            end)
            if not ok then say("TABLE %s read failed: %s", name, tostring(err)) end
            return
        end
    end
end, 64)
local function watchGround()
    if not gripTally then
        ground.mode = nil
        return
    end
    local c = groundClass()
    local p = player()
    if not c or not p then return end
    local h = fighting or routeBody
    local on = h and held(h)
    local changed = p.mode ~= ground.mode
    if changed or (on and tick % 30 == 0) then
        local lx, ly, lz = 0, 0, 0
        if h then lx, ly, lz = colossus.player_local(h) end
        say("GROUND %s%s on %s at body-local (%.2f, %.2f, %.2f) grip %.1f: %s", p.mode,
            changed and (" (from " .. tostring(ground.mode) .. ")") or "", tostring(on), lx, ly, lz, p.grip,
            groundText(c))
        if changed and ground.mode and (p.mode:find("TUMBLE") or p.mode == "SLOPE" or p.mode:find("SLIP") or p.mode:find("SLIDE")
            or p.mode:find("FALL")) then
            local seen = {}
            for d = 1, 2 do
                for _, ref in ipairs(ground.passed[(tick - d) % 3] or {}) do
                    local ok, row = pcall(backRef, ref, true)
                    if ok and row and not seen[row] then
                        seen[row] = true
                        say("GROUND   passed before %s: %s", p.mode, condText(row))
                    end
                end
            end
        end
        ground.mode = p.mode
    end
end

-- Every 300 ticks of a fight: how far the body moved, and the gap between each knee and foot and the ground under
-- it (a body that stands on the wrong nodes or on a slope shows gaps of several units).
-- The root's height too: its range and its largest change in one tick (a body that steps under the player throws
-- them into a hang).
local watchAt
local rootY = {}
local function watchBody()
    local h = fighting or colossus.list()[1]
    if not h or colossus.state(h) ~= "ready" then
        watchAt, rootY = nil, {}
        return
    end
    local x, y, z = colossus.position(h)
    if rootY.last then
        rootY.step = math.max(rootY.step or 0, math.abs(y - rootY.last))
    end
    rootY.last, rootY.lo, rootY.hi = y, math.min(rootY.lo or y, y), math.max(rootY.hi or y, y)
    if watchAt and tick % 300 ~= 0 then return end
    local gaps = {}
    for _, n in ipairs({ 2, 4, 6, 8 }) do
        local nx, ny, nz = colossus.node(h, n)
        local ty = colossus.terrain(h, nx, nz)
        gaps[#gaps + 1] = ty and string.format("%d:%.1f", n, ny - ty) or (n .. ":-")
    end
    say("body %d: moved %.1f in 300 ticks, root height %.2f..%.2f (most in a tick %.3f), knee and foot gaps %s", h,
        watchAt and math.sqrt((x - watchAt[1]) ^ 2 + (z - watchAt[2]) ^ 2) or 0, rootY.lo, rootY.hi, rootY.step or 0,
        table.concat(gaps, " "))
    watchAt = { x, z }
    rootY = { last = y }
end

mod.on_tick(function()
    tick = tick + 1
    pcall(watchBody)
    local okg, errg = pcall(watchGround)
    if not okg and tick % 600 == 0 then say("GROUND watch failed: %s", tostring(errg)) end
    if plan.trace_interest and tick % 600 == 0 and (interest.n > 0 or interest.other > 0) then
        say("boss interest: %d calls (%d found a position), %d sight-on calls; focus %s", interest.n, interest.hits,
            interest.other, tostring(colossus.focus()))
        interest.n, interest.hits, interest.other = 0, 0, 0
    end
    if plan.trace_state and tick % 120 == 0 then
        local p = player()
        say("state: gameflow %d mode %08x gametime %d loadbusy %d titleframes %d weapon %d player %s", cellU32("gameflowState"),
            cellU32("__gameMode"), cellU32("vschedGameTimeExec"), cellU32("titleLoadBusy"), titleFrames(),
            game.call.getSelectWeapon(), p and string.format("%s hp %.1f", p.mode, p.hp) or "none")
    end
    if gripTally then
        local p = player()
        if p then
            if gripLast and gripLast.mode == p.mode then
                local e = gripTally[p.mode] or { 0, 0 }
                e[1], e[2] = e[1] + 1, e[2] + (p.grip - gripLast.grip)
                gripTally[p.mode] = e
            end
            gripLast = p
        end
    end
    if topUp then
        local ok = pcall(function()
            local hp, mhp = game.call.getPlayerHp(), game.call.getPlayerMaxHp()
            local grip, mgrip = game.call.getPlayerGrip(), game.call.getPlayerMaxGrip()
            if hp < mhp then
                aids.hp, aids.worst = aids.hp + (mhp - hp), math.max(aids.worst, mhp - hp)
            end
            if grip < mgrip then aids.grip = aids.grip + (mgrip - grip) end
            game.call.setPlayerHp(mhp)
            game.call.setPlayerGrip(mgrip)
            -- A placed grab that misses falls from up to 35 units: no death while the pilot wins.
            mem.write_u32(mem.cell_info("playerEnableDeath").address, 0)
        end)
        if not ok then topUp = false end
    end
    if coroutine.status(co) ~= "suspended" then return end
    local ok, err = coroutine.resume(co)
    if not ok then
        say("FAILED: %s", tostring(err))
        step("failed")
    end
end)
