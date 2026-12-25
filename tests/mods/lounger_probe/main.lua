-- The lounger probe, headless from a New Game, enabled with the example
-- mods_examples/beach_episode alone (its groups built by its make_mod.py):
--   stands   beach_episode's lounger placed on the pond's east shore (placed.near), its seat answering the ground;
--   away     the action button 4 from the lounger's rest spot: nothing new (mode, motion, place);
--   through  walking into the lounger at its head end and at its long side: never inside it under its seat's top;
--   rest     beside it, the action button: on the rest spot, ControlMode SLEEP, the game's sleep motion, held 300 ticks;
--   up       a stick push: the wake-up motion, then standing, and he walks away;
--   button   laid down again, a button (triangle) gets him up;
--   swim     a rest spot of the probe's own over the pond's water: the button while swimming within its reach does
--            nothing.
-- Each tick of a phase logs the player's place, yaw, mode, motion (player.get().motion) and player.resting().
-- Test aids, all listed in the write-up: colossus.place_player (the teleports, with playerEnableDeath 0 while one holds
-- him and during the walks into the lounger), the pad (colossus.press, colossus.sticks) and the rest spot over the
-- water (player.rest_spot, this probe's own).
local tick, fails = 0, 0
-- Its height is the plain's under it, read once it stands (stands()); its foot end faces west, toward the pond.
local LOUNGER = { x = -311.0, y = 0, z = 32.5, half_l = 0.95, half_w = 0.33, seat = 0.34 }
local SEAT = 0
local REST = { x = LOUNGER.x + 0.384, z = LOUNGER.z, yaw = 270 }
local BESIDE = { -310.6, 31.4, 0 } -- on the plain south of the lounger (the umbrella stands north), facing it
local AWAY = { -307.0, 32.5, 270 }   -- on the plain, 3.6 east of the rest spot
local WATER = { x = -321.0, y = -5.9, z = 36.0 }

local function say(fmt, ...)
    log.info(string.format("[lounger] " .. fmt, ...))
end
local function wait(n)
    for _ = 1, n do coroutine.yield() end
end
local function check(label, ok, detail)
    if not ok then fails = fails + 1 end
    say("%s: %s%s", label, ok and "PASS" or "FAIL", detail and (" (" .. detail .. ")") or "")
end
local function pl()
    local ok, x, y, z, yaw, hp, grip, mode = pcall(colossus.player)
    if not ok then return nil end
    local v = player.get()
    local name, phase = player.resting()
    return { x = x, y = y, z = z, yaw = yaw, mode = mode, hp = hp, grip = grip, motion = v.motion or "?",
        rest = name, phase = phase }
end
local function u32(name) return mem.read_u32(mem.cell_info(name).address) end
local function death(on) mem.write_u32(mem.cell_info("playerEnableDeath").address, on and 1 or 0) end
local function fmt3(v) return v and string.format("(%.2f, %.2f, %.2f)", v[1], v[2], v[3]) or "-" end
local function hdist(ax, az, bx, bz) return math.sqrt((ax - bx) ^ 2 + (az - bz) ^ 2) end
local function line(p)
    return string.format("%s yaw %.1f %s %s hp %.0f rest %s %s", fmt3({ p.x, p.y, p.z }), p.yaw, p.mode, p.motion,
        p.hp, tostring(p.rest), tostring(p.phase))
end
local function steadyPlay(n)
    local steady = 0
    while steady < n do
        local p = pl()
        local playing = u32("vschedGameTimeExec") == 1 and u32("__gameMode") & 1 == 0
        steady = (playing and p and p.mode == "DEFAULT" and p.hp > 0) and steady + 1 or 0
        coroutine.yield()
    end
end
-- The player held over (x, z) until the ground there answers above minY, then put on it (death off meanwhile).
local function goTo(x, z, yaw, maxTicks, minY)
    death(false)
    for i = 1, maxTicks or 900 do
        colossus.place_player(x, 400, z, yaw)
        coroutine.yield()
        local y = i >= 30 and placed.ground(x, z, 60)
        if y and y > (minY or -1e9) then
            for _ = 1, 30 do
                colossus.place_player(x, 400, z, yaw)
                coroutine.yield()
            end
            y = placed.ground(x, z, 60) or y
            colossus.place_player(x, y + 0.2, z, yaw)
            return y
        end
    end
    return nil
end
local function toPlateau(x, z, yaw)
    return goTo(x, z, yaw, 3600, -20)
end
-- Put beside a place and settled, death on again.
local function standAt(at)
    local y = toPlateau(at[1], at[2], at[3])
    steadyPlay(45)
    death(true)
    return y
end

local stickSense = 1
-- The left stick toward a world place, camera-relative (the pilot's way: tests/mods/dormin_pilot).
local function stickToward(x, z, ticks, scale)
    local cam = cell.gcGlobalVar.cameraPos
    local p = pl()
    local fx, fz = p.x - cam[0], p.z - cam[2]
    local fl = math.max(0.001, math.sqrt(fx * fx + fz * fz))
    fx, fz = fx / fl, fz / fl
    local dx, dz = x - p.x, z - p.z
    local fwd = dx * fx + dz * fz
    local side = (dx * fz - dz * fx) * stickSense
    local m = math.max(0.001, math.abs(fwd), math.abs(side)) / (scale or 1)
    colossus.sticks { lx = side / m, ly = -fwd / m, ticks = ticks }
end
local function calibrate()
    local p0 = pl()
    local tx, tz = p0.x - 9, p0.z - 2
    for _ = 1, 3 do stickToward(tx, tz, 10); wait(10) end
    local p1 = pl()
    if hdist(tx, tz, p1.x, p1.z) > hdist(tx, tz, p0.x, p0.z) then stickSense = -stickSense end
    say("calibrate: %.2f -> %.2f to go, stick sense %d", hdist(tx, tz, p0.x, p0.z), hdist(tx, tz, p1.x, p1.z),
        stickSense)
    colossus.sticks { ticks = 1 }
    wait(20)
end
-- The root's height over the ground under it while he stands.
local function rootLift(p)
    local g = placed.ground(p.x, p.z, p.y + 0.3)
    return g and p.y - g or nil, g
end
local function inside(p, margin)
    -- the lounger is long along x (its foot end west), across z its width
    return math.abs(p.x - LOUNGER.x) < LOUNGER.half_l - margin and math.abs(p.z - LOUNGER.z) < LOUNGER.half_w - margin
end

-- ---------------------------------------------------------------- stands
local function stands()
    local found
    for _ = 1, 600 do
        for _, o in ipairs(placed.near(LOUNGER.x, LOUNGER.z, 5)) do
            if o.object == "EPISODE_LOUNGER" and o.added and o.resident then found = o end
        end
        if found then break end
        coroutine.yield()
    end
    local mid = placed.ground(LOUNGER.x, LOUNGER.z, 3)
    local foot = placed.ground(LOUNGER.x - 0.8, LOUNGER.z + 0.25, 3)
    local north = placed.ground(LOUNGER.x, LOUNGER.z + 0.5, 3)
    local west = placed.ground(LOUNGER.x - 1.2, LOUNGER.z, 3)
    local east = placed.ground(LOUNGER.x + 1.2, LOUNGER.z, 3)
    -- the plain under it slopes about 0.03 to either side over 1.2: beside it within 0.05 of its own height
    LOUNGER.y = found and found.y or east or 0
    SEAT = LOUNGER.y + LOUNGER.seat
    check("the lounger stands on the pond's shore", found ~= nil and mid and math.abs(mid - SEAT) < 0.02 and foot and
        math.abs(foot - SEAT) < 0.02 and west and math.abs(west - LOUNGER.y) < 0.05 and east and
        math.abs(east - LOUNGER.y) < 0.05, string.format("%s %s at %s; the ground at its middle %.2f, its foot end "
        .. "%.2f; beside it north %.2f, west %.2f, east %.2f (its ground %.2f, the seat's top %.2f)",
        found and found.id or "not listed", found and found.kind or "", found and fmt3({ found.x, found.y, found.z })
        or "-", mid or -99, foot or -99, north or -99, west or -99, east or -99, LOUNGER.y, SEAT))
    return found ~= nil
end

-- ---------------------------------------------------------------- away
local function away()
    standAt(AWAY)
    local p0 = pl()
    local lift, g = rootLift(p0)
    say("away: %s; %.2f from the rest spot; root %.2f over the ground %.2f", line(p0), hdist(p0.x, p0.z, REST.x,
        REST.z), lift or -99, g or -99)
    colossus.press("circle", 2)
    local modes, motions, rested, moved = {}, {}, false, 0
    local lastM, lastMo
    for _ = 1, 90 do
        coroutine.yield()
        local p = pl()
        if p.mode ~= lastM then modes[#modes + 1] = p.mode; lastM = p.mode end
        if p.motion ~= lastMo then motions[#motions + 1] = p.motion; lastMo = p.motion end
        rested = rested or p.rest ~= nil or p.mode == "SLEEP"
        moved = math.max(moved, hdist(p.x, p.z, p0.x, p0.z))
    end
    check("the action button away from the lounger does nothing new", not rested and moved < 0.3,
        string.format("modes %s, motions %s, rest %s, moved %.2f", table.concat(modes, " "),
            table.concat(motions, " "), tostring(rested), moved))
    return lift
end

-- ---------------------------------------------------------------- through
local function walkInto(label, from, target, ticks, stop, lift)
    standAt(from)
    death(false)
    local deepest, insideN, onTop, last, modes = 1e9, 0, 0, nil, {}
    local p0 = pl()
    local p
    for i = 1, ticks do
        stickToward(target[1], target[2], 2)
        coroutine.yield()
        p = pl()
        if p.mode ~= last then
            modes[#modes + 1] = string.format("%d:%s%s", i, p.mode, fmt3({ p.x, p.y, p.z }))
            last = p.mode
        end
        if inside(p, 0.05) then
            insideN = insideN + 1
            deepest = math.min(deepest, p.y)
            if p.y >= SEAT + lift - 0.2 then onTop = onTop + 1 end
        end
        if i % 20 == 0 then say("%s %d: %s", label, i, line(p)) end
        if stop(p) then break end -- past the lounger
    end
    colossus.sticks { ticks = 1 }
    wait(20)
    p = pl()
    local heading = math.deg(math.atan(p.x - p0.x, p.z - p0.z))
    say("%s: modes %s; walked %s -> %s, heading %.1f, yaw %.1f", label, table.concat(modes, " "),
        fmt3({ p0.x, p0.y, p0.z }), fmt3({ p.x, p.y, p.z }), heading, p.yaw)
    check("walking into the lounger " .. label .. " does not go through it", insideN == onTop,
        string.format("%d ticks over its footprint, %d of them standing on its seat (root %.2f over the seat's top "
            .. "%.2f), lowest root there %s; ended %s %s", insideN, onTop, lift, SEAT,
            insideN > 0 and string.format("%.2f", deepest) or "-", fmt3({ p.x, p.y, p.z }), p.mode))
    death(true)
end

-- ---------------------------------------------------------------- rest
-- Beside the lounger, the action button; then `hold` ticks of the rest, each one checked.
local function layDown(label, hold)
    standAt(BESIDE)
    local p0 = pl()
    say("%s: beside it %s, %.2f from the rest spot", label, line(p0), hdist(p0.x, p0.z, REST.x, REST.z))
    colossus.press("circle", 2)
    local at, last
    for i = 1, 60 do
        coroutine.yield()
        local p = pl()
        local l = line(p)
        if l ~= last then say("%s +%d: %s", label, i, l) end
        last = l
        if p.mode == "SLEEP" and p.rest == "lounger" and p.phase == "lying" and p.motion == "player_A_sleep" then
            at = i
            break
        end
    end
    local p1 = pl()
    -- on the seat: his root about 0.15 over its top (the sleep pose sitting on it), not carried up while the sleep
    -- motion's animation was still loading
    check(label .. ": the action button beside the lounger lays him on it", at ~= nil and
        hdist(p1.x, p1.z, REST.x, REST.z) < 0.05 and math.abs(p1.y - SEAT) < 0.4, string.format(
            "lying at +%s: %s, %.3f from the rest spot, the root %.2f over the seat's top", tostring(at), line(p1),
            hdist(p1.x, p1.z, REST.x, REST.z), p1.y - SEAT))
    if not at then return nil end
    local drift, dy, hpMin, bad, motions = 0, 0, p1.hp, 0, {}
    for i = 1, hold do
        coroutine.yield()
        local p = pl()
        drift = math.max(drift, hdist(p.x, p.z, p1.x, p1.z))
        dy = math.max(dy, math.abs(p.y - p1.y))
        hpMin = math.min(hpMin, p.hp)
        if not (p.mode == "SLEEP" and p.motion == "player_A_sleep" and p.phase == "lying") then
            bad = bad + 1
            if bad <= 3 then say("%s hold +%d: %s", label, i, line(p)) end
        end
        if i % 60 == 0 then say("%s hold +%d: %s", label, i, line(p)) end
    end
    check(label .. ": he lies there with the sleep motion playing", bad == 0 and drift < 0.02 and dy < 0.02 and
        hpMin >= p1.hp, string.format("%d ticks: %d not lying in player_A_sleep; drift %.3f across, %.3f up or down; "
        .. "hp %.0f, lowest %.0f", hold, bad, drift, dy, p1.hp, hpMin))
    return p1
end

-- Woken by `wake` (a function run each tick until he stands): the motions and modes until then, and `after` ticks.
local function getUp(label, wake, after, p1)
    local motions, modes, lastMo, lastM, upAt, upP = {}, {}, nil, nil, nil, nil
    for i = 1, 600 do
        wake(i)
        coroutine.yield()
        local p = pl()
        if p.motion ~= lastMo then
            motions[#motions + 1] = string.format("%d:%s", i, p.motion)
            lastMo = p.motion
        end
        if p.mode ~= lastM then
            modes[#modes + 1] = string.format("%d:%s%s yaw %.1f", i, p.mode, fmt3({ p.x, p.y, p.z }), p.yaw)
            lastM = p.mode
        end
        if p.mode ~= "SLEEP" and not upAt then
            upAt, upP = i, p
            say("%s: up at +%d: %s", label, i, line(p))
        end
        if upAt and i - upAt >= after then break end
    end
    colossus.sticks { ticks = 1 }
    local p = pl()
    say("%s: motions %s", label, table.concat(motions, " "))
    say("%s: modes %s", label, table.concat(modes, " "))
    local woke = false
    for _, m in ipairs(motions) do woke = woke or m:find("player_A_wakeup") ~= nil end
    return upAt, upP, p, woke
end

local function upByStick(p1)
    local target = { -307.0, 31.8 }
    local upAt, upP, p, woke = getUp("stick", function() stickToward(target[1], target[2], 2) end, 150, p1)
    check("a stick push gets him up", upAt ~= nil and woke and (upP.mode == "DEFAULT" or upP.mode == "RUN"),
        string.format("standing at +%s %s, yaw %.1f (the spot faces %d)", tostring(upAt), upP and upP.mode or "-",
            upP and upP.yaw or -999, REST.yaw))
    local modesOk = p.mode == "DEFAULT" or p.mode == "RUN"
    check("and he walks away", upAt ~= nil and hdist(p.x, p.z, REST.x, REST.z) > 2 and modesOk and p.hp >= p1.hp,
        string.format("now %s, %.2f from the rest spot", line(p), hdist(p.x, p.z, REST.x, REST.z)))
end

local function upByButton(p1)
    local upAt, upP, p, woke = getUp("button", function(i) if i == 1 then colossus.press("triangle", 2) end end, 90,
        p1)
    check("a button gets him up", upAt ~= nil and woke and p.mode ~= "SLEEP",
        string.format("standing at +%s %s, yaw %.1f; now %s", tostring(upAt), upP and upP.mode or "-",
            upP and upP.yaw or -999, line(p)))
end

-- ---------------------------------------------------------------- swim
local function swim()
    player.rest_spot("probe_water", { x = WATER.x, y = WATER.y, z = WATER.z, yaw = 0, reach = 3 })
    death(false)
    colossus.place_player(WATER.x, WATER.y + 1, WATER.z, 0)
    local swimming
    for i = 1, 400 do
        coroutine.yield()
        local p = pl()
        if p.mode:find("^SWIM") then
            swimming = (swimming or 0) + 1
            if swimming >= 60 then break end
        end
    end
    death(true)
    local p0 = pl()
    say("swim: %s, %.2f from the probe's spot", line(p0), hdist(p0.x, p0.z, WATER.x, WATER.z))
    colossus.press("circle", 2)
    local modes, rested, lastM = {}, false, nil
    for _ = 1, 90 do
        coroutine.yield()
        local p = pl()
        if p.mode ~= lastM then modes[#modes + 1] = p.mode; lastM = p.mode end
        rested = rested or p.rest ~= nil or p.mode == "SLEEP"
    end
    player.rest_spot("probe_water", nil)
    check("the action button while swimming within a rest spot's reach does nothing new", swimming and
        p0.mode:find("^SWIM") ~= nil and not rested, string.format("modes %s, rest %s", table.concat(modes, " "),
            tostring(rested)))
end

-- ---------------------------------------------------------------- main
local function main()
    local p0
    repeat
        steadyPlay(120)
        p0 = pl()
    until ((p0.x + 300) ^ 2 + (p0.z + 278) ^ 2) < 400 ^ 2
    say("STAGE in-play tick=%d: %s", tick, line(p0))
    calibrate()
    say("STAGE stands tick=%d", tick)
    assert(toPlateau(AWAY[1], AWAY[2], AWAY[3]), "no ground on the plain")
    steadyPlay(30)
    assert(stands(), "no lounger")
    say("STAGE away tick=%d", tick)
    local lift = away() or 0.7
    say("STAGE through tick=%d", tick)
    walkInto("at its head end", { -308.4, 32.5, 270 }, { -314.0, 32.5 }, 240,
        function(p) return p.x < LOUNGER.x - LOUNGER.half_l - 0.6 end, lift)
    walkInto("at its long side", { -311.0, 31.2, 0 }, { -311.0, 34.0 }, 240,
        function(p) return p.z > LOUNGER.z + 0.45 end, lift)
    say("STAGE rest tick=%d", tick)
    local p1 = layDown("rest 1", 300)
    if p1 then
        say("STAGE up tick=%d", tick)
        upByStick(p1)
    end
    say("STAGE button tick=%d", tick)
    local p2 = layDown("rest 2", 120)
    if p2 then upByButton(p2) end
    say("STAGE swim tick=%d", tick)
    swim()
    say("STAGE done tick=%d fails=%d", tick, fails)
end

local co = coroutine.create(main)
mod.on_tick(function()
    tick = tick + 1
    if coroutine.status(co) ~= "suspended" then return end
    local ok, err = coroutine.resume(co)
    if not ok then say("STAGE failed: %s", tostring(err)) end
end)
