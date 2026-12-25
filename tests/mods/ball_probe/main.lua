-- The ball probe, headless from a New Game, on the plateau of the shrine cliff by
-- the rope's tree. A ball (mods_examples/beach_ball's model, built into groups/ball by make_group.py) is added on the
-- flattest ground found near plan.site, and:
--   drop    let fall from a height, it bounces lower each time and comes to rest a radius over the ground;
--   slope   let go on a ramp (groups/ramp, BALL_RAMP: a 16.7 degree wedge), it rolls down, turning as it rolls, and
--           stops on the flat beyond;
--   wall    rolled at the ramp's vertical back, it bounces back off it and never passes into it;
--   push    the player runs, then walks, into it: it is pushed ahead and he is not stopped;
--   sword   a swing of the sword knocks it;
--   arrow   an arrow knocks it;
--   water   in a mod water body with a current it sinks a little, bobs, settles at its float depth and drifts;
--   air     struck off the ground (ball.push, the player's run, off him standing, the sword, an arrow, another ball) its
--           drawn object turns the way the hit sends it and its flight is a free fall's; let fall, it gains no turn;
--           landed, it rolls.
-- Test aids, all listed in the write-up: colossus.place_player (onto the plateau through the north plain, then beside
-- each test), playerEnableDeath 0, ball.set (the ball put in place and given its start speed before each test),
-- placed.add (the ramp), water.add (the pool), and for the arrow, when the shot misses the ball on the ground, the
-- ball put on the flying arrow's line; for `air`, the ball held in the air until each hit.
local tick = 0
local plan = json.load("plan.json") or {}
local fails = 0
local B = "probe"
local R = plan.radius or 0.6
local G = 14.7

local function say(fmt, ...)
    log.info(string.format("[ball] " .. fmt, ...))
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
    return { x = x, y = y, z = z, yaw = yaw, mode = mode, hp = hp, grip = grip }
end
local function u32(name) return mem.read_u32(mem.cell_info(name).address) end
local function steadyPlay(n)
    local steady = 0
    while steady < n do
        local p = pl()
        local playing = u32("vschedGameTimeExec") == 1 and u32("__gameMode") & 1 == 0
        steady = (playing and p and p.hp > 0 and (p.mode == "DEFAULT" or p.mode == "WEAPON")) and steady + 1 or 0
        coroutine.yield()
    end
end
local function goTo(x, z, yaw, maxTicks, minY)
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
-- The plateau's ground stands only in the shrine square's outer segment variation, asked for while the player is on
-- the north plain: go there first.
local function toPlateau(x, z, yaw)
    local y = goTo(x, z, yaw, 120, -5)
    if y then return y end
    goTo(-287, -190, 0, 3600, -20)
    steadyPlay(90)
    return goTo(x, z, yaw, 3600, -5)
end
local function put(x, z, yaw)
    local y = placed.ground(x, z, 30)
    colossus.place_player(x, (y or 1.5) + 0.2, z, yaw)
    wait(30)
end
local function fmt3(x, y, z) return string.format("(%.3f, %.3f, %.3f)", x, y, z) end
local function st() return ball.state(B) end
local function hdist(ax, az, bx, bz) return math.sqrt((ax - bx) ^ 2 + (az - bz) ^ 2) end
local function yawTo(dx, dz) return math.deg(math.atan(dx, dz)) end

-- The part of the ball under water at depth d below its lowest point (as the host computes it), and the depth that
-- floats it: the share 1 / buoyancy under.
local function submerged(d)
    d = math.max(0, math.min(2 * R, d))
    return d * d * (3 * R - d) / (4 * R ^ 3)
end
local function floatDepth(buoy)
    local lo, hi = 0, 2 * R
    for _ = 1, 60 do
        local mid = (lo + hi) / 2
        if submerged(mid) < 1 / buoy then lo = mid else hi = mid end
    end
    return (lo + hi) / 2
end

-- The ball put at (x, z), its centre r over the ground there (+ up), with a velocity.
local function place(x, z, up, vx, vz, vy)
    local gy = placed.ground(x, z, 30) or 0
    ball.set(B, { x = x, y = gy + R + (up or 0), z = z, vx = vx or 0, vy = vy or 0, vz = vz or 0 })
    return gy
end
-- Waits until the ball sleeps (or n ticks), calling f(state, i) each tick.
local function follow(n, f)
    for i = 1, n do
        coroutine.yield()
        local s = st()
        if f then f(s, i) end
        if s.asleep then return i, s end
    end
    return nil, st()
end

-- ---------------------------------------------------------------- the left stick, camera-relative (rope probe)
local stickSense = 1
local function stickToward(x, z, ticks, mag)
    local cam = cell.gcGlobalVar.cameraPos
    local p = pl()
    local fx, fz = p.x - cam[0], p.z - cam[2]
    local fl = math.max(0.001, math.sqrt(fx * fx + fz * fz))
    fx, fz = fx / fl, fz / fl
    local dx, dz = x - p.x, z - p.z
    local fwd = dx * fx + dz * fz
    local side = (dx * fz - dz * fx) * stickSense
    local m = math.max(0.001, math.abs(fwd), math.abs(side)) / (mag or 1)
    colossus.sticks { lx = side / m, ly = -fwd / m, ticks = ticks }
end
local function calibrate(F, perp)
    put(F.x + perp[1] * 7, F.z + perp[2] * 7, 0)
    steadyPlay(20)
    local tx, tz = F.x + perp[1] * 7 + 6, F.z + perp[2] * 7
    local p0 = pl()
    for _ = 1, 3 do stickToward(tx, tz, 10); wait(10) end
    local p1 = pl()
    if hdist(p1.x, p1.z, tx, tz) > hdist(p0.x, p0.z, tx, tz) then stickSense = -stickSense end
    say("calibrate: %.2f -> %.2f to go, stick sense %d", hdist(p0.x, p0.z, tx, tz), hdist(p1.x, p1.z, tx, tz),
        stickSense)
    colossus.sticks { ticks = 1 }
    wait(20)
end

-- ---------------------------------------------------------------- the site
local function survey()
    local site = plan.site or { -90, -247 }
    local n, win = plan.survey or 12, plan.window or 5
    local p = pl()
    local top = p.y + 4
    local H = {}
    local rows = {}
    for j = -n, n do
        H[j] = {}
        local row = {}
        for i = -n, n do
            local y = placed.ground(site[1] + i, site[2] + j, top)
            H[j][i] = y
            row[#row + 1] = y and string.format("%.2f", y) or "-"
        end
        rows[#rows + 1] = string.format("z %.0f: %s", site[2] + j, table.concat(row, " "))
        if j % 4 == 0 then coroutine.yield() end
    end
    say("survey: ground every 1 from x %.0f to %.0f (columns), from y top %.2f", site[1] - n, site[1] + n, top)
    for _, r in ipairs(rows) do say("  %s", r) end
    local best
    for j = -n + win, n - win do
        for i = -n + win, n - win do
            local lo, hi, ok = 1e9, -1e9, true
            for b = -win, win do
                for a = -win, win do
                    local y = H[j + b][i + a]
                    if not y then ok = false else lo, hi = math.min(lo, y), math.max(hi, y) end
                end
            end
            local x, z = site[1] + i, site[2] + j
            -- west of the trunk and the cliff's lip (x -76.3), so nothing rolls over it
            if ok and x + win <= -79 then
                local spread = hi - lo + 0.01 * hdist(x, z, site[1], site[2])
                if not best or spread < best.spread then
                    best = { x = x, z = z, y = H[j][i], spread = spread, lo = lo, hi = hi }
                end
            end
        end
    end
    return best
end

-- ---------------------------------------------------------------- drop
local function drop(F)
    local h = plan.drop or 3
    local gy = place(F.x, F.z, h)
    local apex, lastVy, prevY = {}, 0, nil
    local first
    local restAt, s = follow(1200, function(s, i)
        if lastVy > 0 and s.vy <= 0 then apex[#apex + 1] = s.y - R - (s.ground or gy) end
        if not first and s.bounces >= 1 then first = { i = i, vy = s.vy } end
        lastVy = s.vy
        prevY = s.y
    end)
    local list = {}
    local falling = true
    for k, a in ipairs(apex) do
        list[#list + 1] = string.format("%.3f", a)
        if k > 1 and a >= apex[k - 1] then falling = false end
    end
    say("drop: from %.2f over the ground (%.3f); %d bounces, apexes %s; %s at %s, %d ticks", h, gy, s.bounces,
        table.concat(list, " "), s.asleep and "at rest" or "moving", fmt3(s.x, s.y, s.z), restAt or -1)
    check("dropped, it bounces lower each time", #apex >= 2 and falling,
        string.format("%d bounces, the bottom's height at each apex %s (from %.2f)", s.bounces, table.concat(list, " "), h))
    check("and comes to rest a radius over the ground", restAt ~= nil and math.abs(s.y - R - (s.ground or gy)) < 0.02,
        string.format("asleep after %s ticks, centre %.3f over the ground %.3f (radius %.2f), spin %.3f",
            tostring(restAt), s.y - (s.ground or gy), s.ground or gy, R, s.spin))
end

-- ---------------------------------------------------------------- slope and wall
local function addedOf(id)
    for _, a in ipairs(placed.added()) do
        if a.id == id then return a end
    end
end
local function slopeAndWall(F)
    -- turned so the ball rolls off its foot up the plateau's gentle rise (the ground falls to -x and -z here)
    local id, err = placed.add { object = "BALL_RAMP", group = "ramp", x = F.x, y = F.y, z = F.z,
        rot = { 0, plan.ramp_turn or 180, 0 } }
    if not id then
        check("the ramp is placed", false, tostring(err))
        return
    end
    for _ = 1, 1800 do
        local a = addedOf(id)
        if a and a.placed then break end
        coroutine.yield()
    end
    wait(30)
    -- which way it rises: the ground along z through its middle
    local prof = {}
    local hiZ, loZ = nil, nil
    for k = -5, 5 do
        local y = placed.ground(F.x, F.z + k, F.y + 6)
        prof[#prof + 1] = string.format("%d:%.2f", k, y or -99)
        if k == -3 then loZ = y end
        if k == 3 then hiZ = y end
    end
    say("ramp %s at %s: the ground along z through it %s", id, fmt3(F.x, F.y, F.z), table.concat(prof, " "))
    if not (loZ and hiZ) or math.abs(hiZ - loZ) < 0.5 then
        check("the ramp stands", false, "no slope along z")
        placed.restore(id)
        return
    end
    local up = hiZ > loZ and 1 or -1  -- the high end along z
    -- slope: let go 1.0 up the slope (3.33 from its foot), on its middle line
    local footZ = F.z - up * 4
    local startZ = footZ + up * 3.33
    local sy = placed.ground(F.x, startZ, F.y + 6)
    ball.set(B, { x = F.x, y = sy + R / math.cos(math.atan(0.3)) + 0.02, z = startZ, vx = 0, vy = 0, vz = 0 })
    local maxV, spinErr, rolled, onRamp, path = 0, 0, 0, 0, {}
    local restAt, s = follow(1500, function(s, i)
        maxV = math.max(maxV, s.speed)
        if s.on_ground and s.speed > 0.5 then
            rolled = rolled + 1
            spinErr = math.max(spinErr, math.abs(s.spin - s.speed / R) / (s.speed / R))
        end
        if s.on_ground and (s.slope or 0) > 10 then onRamp = onRamp + 1 end
        if i % 10 == 0 then path[#path + 1] = string.format("%d:%.2f/%.2f/%.1f", i, (s.z - footZ) * -up, s.speed, s.slope or -1) end
    end)
    local past = (s.z - footZ) * -up
    say("slope: let go at z %.2f (foot %.2f, rising along %s); path (past the foot / speed / slope) %s", startZ, footZ,
        up > 0 and "+z" or "-z", table.concat(path, " "))
    local down = (s.z - startZ) * -up
    check("on a slope it rolls down", maxV > 1.0 and onRamp > 5 and down > 3.0,
        string.format("fastest %.2f a second, %d ticks on the ramp's slope, %.2f down from where it was let go (%.2f past the foot)",
            maxV, onRamp, down, past))
    check("turning as it rolls", rolled > 5 and spinErr < 0.05,
        string.format("spin = speed / radius within %.1f %% on %d rolling ticks", spinErr * 100, rolled))
    -- it rests where the ground's gradient is under its rolling friction (0.15: 8.5 degrees)
    check("and stops", restAt ~= nil and math.tan(math.rad(s.slope or 90)) < 0.15,
        string.format("at rest after %s ticks at %s, %.2f past the foot, on ground of slope %.1f (gradient %.3f)",
            tostring(restAt), fmt3(s.x, s.y, s.z), past, s.slope or -1, math.tan(math.rad(s.slope or 90))))
    -- wall: from 2.5 behind the ramp's vertical back, rolled at it at 5 a second
    local backZ = F.z + up * 4
    local wz = backZ + up * 2.5
    local hx, hy, hz = placed.ray(F.x, F.y + R, wz, F.x, F.y + R, backZ - up * 1)
    say("wall: the ramp's back met by a ray at %s", hx and fmt3(hx, hy, hz) or "nothing")
    local faceZ = hz or backZ
    place(F.x, wz, 0, 0, -up * 5)
    local w0 = st().walls
    local minGap, vIn, vOut, hitAt = 1e9, 0, nil, nil
    follow(240, function(s, i)
        minGap = math.min(minGap, (s.z - faceZ) * up)
        if s.walls > w0 and not hitAt then hitAt = i end
        if not hitAt then vIn = -s.vz * up end
        if hitAt and i == hitAt + 2 then vOut = s.vz * up end
    end)
    s = st()
    say("wall: walls %d -> %d at tick %s; in %.2f, out %s; nearest the face %.3f (radius %.2f); ends at %s", w0, s.walls,
        tostring(hitAt), vIn, vOut and string.format("%.2f", vOut) or "-", minGap, R, fmt3(s.x, s.y, s.z))
    check("it bounces off a wall", hitAt ~= nil and vOut ~= nil and vOut > 0 and minGap > R - 0.06,
        string.format("into the face at %.2f a second, back out at %s (bounce %.2f); its centre never nearer than %.3f",
            vIn, vOut and string.format("%.2f", vOut) or "-", vOut and vIn > 0 and vOut / vIn or 0, minGap))
    placed.restore(id)
    wait(30)
end

-- ---------------------------------------------------------------- push
-- One approach along d from `back` before F at stick `mag` for n ticks: the player's place along the run each tick,
-- and the tick the ball counted a push (nil for none).
local function approach(F, d, mag, back, n, p0s)
    put(F.x - d[1] * back, F.z - d[2] * back, yawTo(d[1], d[2]))
    steadyPlay(20)
    local tx, tz = F.x + d[1] * 8, F.z + d[2] * 8
    local along, contact, track = {}, nil, {}
    for i = 1, n do
        stickToward(tx, tz, 2, mag)
        coroutine.yield()
        local p, s = pl(), st()
        along[i] = (p.x - F.x) * d[1] + (p.z - F.z) * d[2]
        if not contact and s.pushes > p0s then contact = i end
        if i % 15 == 0 then
            track[#track + 1] = string.format("%d:%s p%.2f b%.2f v%.2f", i, p.mode, along[i],
                (s.x - F.x) * d[1] + (s.z - F.z) * d[2], s.speed)
        end
    end
    colossus.sticks { ticks = 1 }
    wait(20)
    return along, contact, track
end
-- The player runs (or walks) at the ball: first a control with the ball out of his way, then the same approach at it.
-- Agro is put aside first (an aid), so the ball meets only the player.
local function push(F, d, mag, label, back, n)
    local p = pl()
    pcall(agro.place, F.x + 25, p.y + 2, F.z + 15, 0)
    place(F.x - d[2] * 10, F.z + d[1] * 10, 0)  -- the control: the ball 10 off the run's line
    follow(60)
    local ctrl = approach(F, d, mag, back, n, 1e9)
    place(F.x, F.z, 0)
    follow(60)
    local s0 = st()
    local along, contact, track = approach(F, d, mag, back, n, s0.pushes)
    local s = st()
    local moved = (s.x - s0.x) * d[1] + (s.z - s0.z) * d[2]
    local dev, devAt = 0, 0
    for i = 1, n do
        if math.abs(along[i] - ctrl[i]) > dev then dev, devAt = math.abs(along[i] - ctrl[i]), i end
    end
    local function v(t, i) return t[i] and t[i - 10] and (t[i] - t[i - 10]) * 6 or 0 end  -- units a second over 10 ticks
    local cAt = contact or 1
    say("push (%s): contact at tick %s; the player %.2f a second at the contact, %.2f 10 ticks on (control %.2f, %.2f); trace %s",
        label, tostring(contact), v(along, cAt), v(along, math.min(n, cAt + 10)), v(ctrl, cAt),
        v(ctrl, math.min(n, cAt + 10)), table.concat(track, " "))
    check(label .. ": the player running into it pushes it", contact ~= nil and moved > 1.0,
        string.format("pushes %d -> %d, the ball moved %.2f along the run at stick %.2f", s0.pushes, s.pushes, moved, mag))
    check(label .. ": and is not stopped by it", contact ~= nil and dev < 0.5 and along[n] > 0.5,
        string.format("his place along the run never more than %.3f from the same run with the ball out of the way (tick %d); he ends %.2f past where it stood (control %.2f)",
            dev, devAt, along[n], ctrl[n]))
end

-- ---------------------------------------------------------------- sword and arrow
local function selectWeapon(w)
    for _ = 1, 8 do
        if game.call.getSelectWeapon() == w then break end
        colossus.press("right", 2)
        wait(60)
    end
    return game.call.getSelectWeapon()
end
local function sword(F, d)
    local w = selectWeapon(1)
    place(F.x, F.z, 0)
    follow(60)
    local k0 = st().knocks
    local hit
    for _, gap in ipairs({ 1.5, 1.2, 1.8 }) do
        put(F.x - d[1] * gap, F.z - d[2] * gap, yawTo(d[1], d[2]))
        place(F.x, F.z, 0)
        local b0 = st()
        local modes, order = {}, {}
        local function seen()
            local m = pl().mode
            if not modes[m] then order[#order + 1] = m end
            modes[m] = (modes[m] or 0) + 1
        end
        colossus.press("square", 6)  -- draws the sword
        for _ = 1, 60 do coroutine.yield(); seen() end
        for _ = 1, 3 do
            colossus.press("square", 6)
            for _ = 1, 70 do
                coroutine.yield()
                seen()
                if st().knocks > k0 and not hit then hit = { gap = gap, b0 = b0, at = st() } end
            end
        end
        local p = pl()
        local ml = {}
        for _, m in ipairs(order) do ml[#ml + 1] = m .. " " .. modes[m] end
        say("sword (weapon %d) from %.1f away: player %s; modes in order %s; knocks %d", w, gap,
            fmt3(p.x, p.y, p.z), table.concat(ml, ", "), st().knocks)
        if hit then break end
    end
    local s = st()
    check("a sword hit knocks it", hit ~= nil and s.knocks > k0,
        hit and string.format("from %.1f away: knocks %d -> %d, the ball %.2f from where it stood, speed %.2f just after",
            hit.gap, k0, s.knocks, hdist(s.x, s.z, hit.b0.x, hit.b0.z), hit.at.speed) or "no knock")
    colossus.press("square", 0)
    wait(60)
end

local function arrowOf(before)
    for _, a in ipairs(player.arrows()) do
        local old = false
        for _, b in ipairs(before) do
            if math.abs(a.x - b.x) < 0.01 and math.abs(a.z - b.z) < 0.01 then old = true end
        end
        if not old and a.state == 0 and a.age < 0.3 then return a end
    end
end
-- One shot: square held to draw; `onShot(arrow)` when the arrow leaves. The arrow followed until it stops.
local function shoot(onShot)
    local before = player.arrows()
    colossus.press("square", 60)
    local arrow
    for _ = 1, 150 do
        coroutine.yield()
        arrow = arrowOf(before)
        if arrow then break end
    end
    if not arrow then return nil end
    if onShot then onShot(arrow) end
    wait(60)
    return arrow
end
local function arrow(F, d)
    local w = selectWeapon(4)
    local P = { F.x - d[1] * 6, F.z - d[2] * 6 }
    -- the aiming shot, the ball out of the way
    place(F.x + d[2] * 8, F.z - d[1] * 8, 0)
    put(P[1], P[2], yawTo(d[1], d[2]))
    wait(60)
    local aim = shoot()
    if not aim then
        check("an arrow knocks it", false, "no arrow (weapon " .. tostring(w) .. ")")
        return
    end
    local hs = math.sqrt(aim.vx ^ 2 + aim.vz ^ 2)
    local ux, uz = aim.vx / hs, aim.vz / hs
    say("arrow: the aiming shot from %s heading (%.3f, %.3f) pitch %.1f, %.1f a second", fmt3(aim.x, aim.y, aim.z), ux,
        uz, math.deg(math.atan(aim.vy, hs)), math.sqrt(hs ^ 2 + aim.vy ^ 2))
    -- shot 1: the ball on the ground on that line 5 out
    local bx, bz = aim.x + ux * 5, aim.z + uz * 5
    local gy = place(bx, bz, 0)
    follow(40)
    local k0 = st().knocks
    local b0 = st()
    shoot()
    local how = "the ball on the ground on the aiming shot's line, 5 out"
    if st().knocks == k0 then
        -- shot 2 (aid): the ball put on the flying arrow's line, 3 out, as it leaves
        say("arrow: the ball on the ground was missed (the line %.2f over its ground, its top %.2f)",
            aim.y + 5 * aim.vy / hs - gy, 2 * R)
        local ax
        place(bx, bz, 0)
        follow(40)
        b0 = st()
        shoot(function(a)
            local h2 = math.sqrt(a.vx ^ 2 + a.vz ^ 2)
            ax = a
            ball.set(B, { x = a.x + a.vx / h2 * 3, y = a.y + a.vy / h2 * 3, z = a.z + a.vz / h2 * 3, vx = 0, vy = 0, vz = 0 })
            b0 = st()
        end)
        how = "the ball put on the flying arrow's line 3 out (aid)"
    end
    local s = st()
    local moved = (s.x - b0.x) * ux + (s.z - b0.z) * uz
    say("arrow: %s: knocks %d -> %d, the ball moved %.2f along the arrow's heading, at %s", how, k0, s.knocks, moved,
        fmt3(s.x, s.y, s.z))
    check("an arrow knocks it", s.knocks > k0 and moved > 0.5,
        string.format("%s; knocks %d -> %d, moved %.2f along the shot", how, k0, s.knocks, moved))
    selectWeapon(1)
end

-- ---------------------------------------------------------------- water
local function waterTest(F)
    local r = plan.pool_r or 3.5
    local hi = -1e9
    for a = -r, r do
        for b = -r, r do
            if a * a + b * b <= r * r then hi = math.max(hi, placed.ground(F.x + a, F.z + b, F.y + 6) or hi) end
        end
    end
    local surf = hi + (plan.pool_depth or 1.2)
    local cur = plan.current or { 0.3, 0 }
    water.add("probe_pool", { x = F.x, z = F.z, r = r, y = surf, current = cur })
    wait(30)
    local buoy = 8
    local dstar = floatDepth(buoy)
    local sx, sz = F.x - cur[1] / math.max(0.01, math.abs(cur[1]) + math.abs(cur[2])) * 1.5,
        F.z - cur[2] / math.max(0.01, math.abs(cur[1]) + math.abs(cur[2])) * 1.5
    -- laid on the water, its lowest point just over the surface and still (run 2 dropped it from 1.5 over: it sank
    -- 0.77 and bounced out twice before it floated)
    ball.set(B, { x = sx, y = surf + R + (plan.float_drop or 0.02), z = sz, vx = 0, vy = 0, vz = 0 })
    local deepest, crossings, lastSign, entries0 = 0, 0, 0, st().entries
    local depths, xs, trace = {}, {}, {}
    for i = 1, 600 do
        coroutine.yield()
        local s = st()
        if s.in_water then
            deepest = math.max(deepest, s.depth)
            local sign = s.depth > dstar + 0.005 and 1 or s.depth < dstar - 0.005 and -1 or 0
            if sign ~= 0 and lastSign ~= 0 and sign ~= lastSign then crossings = crossings + 1 end
            if sign ~= 0 then lastSign = sign end
        end
        depths[i] = s.in_water and s.depth or -1
        xs[i] = { s.x, s.z }
        if i % 15 == 0 then trace[#trace + 1] = string.format("%d:%.3f", i, depths[i]) end
    end
    local s = st()
    local lo, hi2, sum = 1e9, -1e9, 0
    for i = 541, 600 do
        lo, hi2, sum = math.min(lo, depths[i]), math.max(hi2, depths[i]), sum + depths[i]
    end
    local mean = sum / 60
    local dx = (xs[600][1] - xs[361][1]) * cur[1] + (xs[600][2] - xs[361][2]) * cur[2]
    local cl = math.sqrt(cur[1] ^ 2 + cur[2] ^ 2)
    local drift = dx / cl / 4  -- along the current, a second, over the last 4 s
    say("water: surface %.3f (ground up to %.3f), current (%.2f, %.2f); float depth %.3f for buoyancy %d; depth by quarter second %s",
        surf, hi, cur[1], cur[2], dstar, buoy, table.concat(trace, " "))
    check("in water it sinks a little", s.entries == entries0 + 1 and deepest > dstar + 0.05 and deepest < R,
        string.format("in once (entries %d -> %d), its lowest point at most %.3f under, float depth %.3f (radius %.2f)",
            entries0, s.entries, deepest, dstar, R))
    check("bobs", crossings >= 2, string.format("%d crossings of its float depth", crossings))
    check("settles at its float depth", math.abs(mean - dstar) < 0.03 and hi2 - lo < 0.03,
        string.format("the last second: depth %.3f .. %.3f, mean %.3f", lo, hi2, mean))
    check("and drifts with the water", drift > 0.1 and drift < cl * 1.2,
        string.format("%.3f a second along the current (%.2f) over the last 4 s", drift, cl))
    water.remove("probe_pool")
    wait(30)
end

-- ---------------------------------------------------------------- air: struck off the ground, it turns
local function cross(a, b)
    return { a[2] * b[3] - a[3] * b[2], a[3] * b[1] - a[1] * b[3], a[1] * b[2] - a[2] * b[1] }
end
local function dot3(a, b) return a[1] * b[1] + a[2] * b[2] + a[3] * b[3] end
local function unit(a)
    local l = math.sqrt(dot3(a, a))
    return l > 1e-9 and { a[1] / l, a[2] / l, a[3] / l } or { 0, 0, 0 }
end
-- The turn from q1 to q2 (q2 = d q1) as a vector: its axis times its angle.
local function turned(a, b)
    local q = { -a[1], -a[2], -a[3], a[4] }
    local d = { b[4] * q[1] + b[1] * q[4] + b[2] * q[3] - b[3] * q[2], b[4] * q[2] - b[1] * q[3] + b[2] * q[4] + b[3] * q[1],
        b[4] * q[3] + b[1] * q[2] - b[2] * q[1] + b[3] * q[4], b[4] * q[4] - b[1] * q[1] - b[2] * q[2] - b[3] * q[3] }
    if d[4] < 0 then d = { -d[1], -d[2], -d[3], -d[4] } end
    local u = unit(d)
    local ang = 2 * math.atan(math.sqrt(dot3(d, d)), d[4])
    return { u[1] * ang, u[2] * ang, u[3] * ang }
end
local function stepTime()
    local dt = cell.gcGlobalVar.gameDelta
    return dt > 0 and dt <= 0.1 and dt or 1 / 60
end
-- The free flight from state s a tick on: gravity and the air's drag, in the host's parts of a tick.
local function flown(f, dt)
    local n = math.max(1, math.min(8, math.ceil(math.sqrt(f.vx ^ 2 + f.vy ^ 2 + f.vz ^ 2) * dt / (0.4 * R))))
    local h = dt / n
    for _ = 1, n do
        f.vy = f.vy - G * h
        local k = 1 - 0.1 * h
        f.vx, f.vy, f.vz = f.vx * k, f.vy * k, f.vz * k
        f.x, f.y, f.z = f.x + f.vx * h, f.y + f.vy * h, f.z + f.vz * h
    end
end
-- Follows ball `name` from now, just after a hit, while it is off the ground (at most n ticks): its mean drawn turn (a
-- vector, radians a second) and how far it strays from the free flight at the speed the hit gave it.
local function flight(label, name, n)
    local dt = stepTime()
    local prev = ball.state(name)
    local f = { x = prev.x, y = prev.y, z = prev.z, vx = prev.vx, vy = prev.vy, vz = prev.vz }
    local sum, ticks, off, path = { 0, 0, 0 }, 0, 0, { string.format("%.4f,%.4f,%.4f", f.x, f.y, f.z) }
    for _ = 1, n do
        coroutine.yield()
        local s = ball.state(name)
        if s.on_ground or s.pushes ~= prev.pushes or s.meets ~= prev.meets or s.walls ~= prev.walls then break end
        flown(f, dt)
        off = math.max(off, math.sqrt((s.x - f.x) ^ 2 + (s.y - f.y) ^ 2 + (s.z - f.z) ^ 2))
        local t = turned(prev.turn, s.turn)
        for k = 1, 3 do sum[k] = sum[k] + t[k] end
        ticks = ticks + 1
        path[#path + 1] = string.format("%.4f,%.4f,%.4f", s.x, s.y, s.z)
        prev = s
    end
    local w = { 0, 0, 0 }
    if ticks > 0 then for k = 1, 3 do w[k] = sum[k] / (ticks * dt) end end
    local rate = math.sqrt(dot3(w, w))
    say("air %s: %d ticks off the ground, drawn turn %s, %.3f a second; path %s", label, ticks, fmt3(w[1], w[2], w[3]),
        rate, table.concat(path, " "))
    return { w = w, rate = rate, ticks = ticks, off = off }
end
local function checkPath(label, r)
    check(label .. ": and flies as it did", r.ticks >= 5 and r.off < 0.002,
        string.format("%d ticks off the ground, never more than %.5f from the free flight", r.ticks, r.off))
end
-- At rest first, so nothing it did before is left in its turn; then in the air, still.
local function hang(name, x, y, z)
    ball.set(name, { x = x, y = y, z = z, vx = 0, vy = 0, vz = 0 })
end
local function calm(F, d)
    place(F.x - d[2] * 6, F.z + d[1] * 6, 0)
    follow(600)
end
local function airHits(F, d)
    local gy = placed.ground(F.x, F.z, 30) or F.y
    local up = { 0, 1, 0 }
    -- let fall, and pushed by nothing: no turn
    calm(F, d)
    hang(B, F.x, gy + R + 3, F.z)
    wait(2)
    ball.push(B, 0, 0, 0)
    local r = flight("untouched", B, 25)
    check("air: a ball let fall gains no turn", r.ticks >= 20 and r.rate < 0.001,
        string.format("%.5f radians a second over %d ticks, a push of nothing among them", r.rate, r.ticks))
    -- ball.push
    calm(F, d)
    hang(B, F.x, gy + R + 3, F.z)
    wait(3)
    ball.push(B, d[1] * 4, 1, d[2] * 4)
    r = flight("push", B, 25)
    local fwd = cross(up, { d[1], 0, d[2] })
    check("air: ball.push turns it forward", r.rate > 2.5 and r.rate < 4 / R and dot3(unit(r.w), fwd) > 0.99,
        string.format("%.3f radians a second (rolling at 4 a second: %.2f), along the axis across the push %.3f", r.rate,
            4 / R, dot3(unit(r.w), fwd)))
    checkPath("air: ball.push", r)
    -- a bounce's own tick aside, whose speed is mostly up
    local rolls, worst, grounded = 0, 0, false
    local restAt = follow(1500, function(s)
        local was = grounded
        grounded = s.on_ground
        if was and s.on_ground and s.speed > 0.5 then
            rolls = rolls + 1
            worst = math.max(worst, math.abs(s.spin - s.speed / R) / (s.speed / R))
        end
    end)
    check("air: it lands and rolls on", restAt ~= nil and rolls >= 5 and worst < 0.05, string.format(
        "%d ticks on the ground over 0.5 a second, spin = speed / radius within %.1f %%, at rest after %s", rolls,
        worst * 100, tostring(restAt)))
    -- the player running into it, straight and to one side
    for _, across in ipairs({ 0, 0.45 }) do
        local label = across == 0 and "the player's run" or "the player's run, off centre"
        calm(F, d)
        put(F.x - d[1] * 5, F.z - d[2] * 5, yawTo(d[1], d[2]))
        steadyPlay(20)
        local bx, bz = F.x - d[2] * across, F.z + d[1] * across
        local hit
        local p0 = st().pushes
        for _ = 1, 200 do
            stickToward(F.x + d[1] * 8, F.z + d[2] * 8, 2)
            local p = pl()
            if (F.x - p.x) * d[1] + (F.z - p.z) * d[2] > (across == 0 and 1.15 or 0.95) then hang(B, bx, gy + R + 0.8, bz) end
            coroutine.yield()
            if st().pushes > p0 then hit = pl(); break end
        end
        local s = st()
        local n = hit and unit({ s.x - hit.x, 0, s.z - hit.z }) or { 0, 0, 0 }
        r = flight(label, B, 25)
        colossus.sticks { ticks = 1 }
        local ahead = dot3(r.w, cross(up, n))
        check("air: " .. label .. " turns it forward", hit ~= nil and not s.on_ground and ahead > 1 and r.rate < 25,
            string.format("%.3f radians a second round the axis across its way, sent at %.2f a second (rolling %.2f)", ahead,
                s.speed, math.sqrt(s.vx ^ 2 + s.vz ^ 2) / R))
        if across ~= 0 then
            local un = d[1] * n[1] + d[2] * n[3]
            local rub = cross({ -n[1], 0, -n[3] }, { d[1] - n[1] * un, 0, d[2] - n[3] * un })[2]
            check("air: his side rubbing it turns it round the up axis", math.abs(rub) > 0.2 and r.w[2] * rub > 0
                and math.abs(r.w[2]) > 0.5, string.format("%.3f radians a second round it (his side passes toward %s)",
                r.w[2], rub > 0 and "+" or "-"))
        end
        checkPath("air: " .. label, r)
        wait(30)
    end
    -- thrown at him standing still
    calm(F, d)
    put(F.x, F.z, yawTo(d[1], d[2]))
    steadyPlay(20)
    local p0 = st().pushes
    ball.set(B, { x = F.x + d[1] * 2, y = gy + R + 0.6, z = F.z + d[2] * 2, vx = -5 * d[1], vy = 2, vz = -5 * d[2] })
    for _ = 1, 40 do
        coroutine.yield()
        if st().pushes > p0 then break end
    end
    local s = st()
    r = flight("off the standing player", B, 25)
    check("air: off the player standing still it turns the way it goes back", s.pushes > p0
        and dot3(unit(r.w), cross(up, unit({ s.vx, 0, s.vz }))) > 0.9 and r.rate > 1,
        string.format("%.3f radians a second, sent back at %.2f a second", r.rate, s.speed))
    checkPath("air: off the standing player", r)
    -- the sword, from far enough that his body does not reach it
    selectWeapon(1)
    calm(F, d)
    put(F.x - d[1] * 1.9, F.z - d[2] * 1.9, yawTo(d[1], d[2]))
    local k0 = st().knocks
    p0 = st().pushes
    for _ = 1, 4 do
        colossus.press("square", 6)
        for _ = 1, 70 do
            hang(B, F.x, gy + R + 0.7, F.z)
            coroutine.yield()
            if st().knocks > k0 then break end
        end
        if st().knocks > k0 then break end
    end
    s = st()
    r = flight("the sword", B, 25)
    -- the knock: 6 along the tip's move and 3 up; a moment is square to it
    local h = unit({ s.vx, 0, s.vz })
    local knock = unit({ h[1] * 6, 3, h[3] * 6 })
    check("air: a sword hit turns it", s.knocks > k0 and s.pushes == p0 and r.rate > 1 and r.rate < 25
        and math.abs(dot3(unit(r.w), knock)) < 0.05, string.format(
        "%.3f radians a second, square to the knock (%.3f along it), %.3f of it forward", r.rate,
        dot3(unit(r.w), knock), dot3(r.w, cross(up, h))))
    checkPath("air: a sword hit", r)
    wait(60)
    -- an arrow over its centre
    selectWeapon(4)
    calm(F, d)
    put(F.x - d[1] * 6, F.z - d[2] * 6, yawTo(d[1], d[2]))
    wait(60)
    k0 = st().knocks
    colossus.press("square", 60)
    local before, a = player.arrows(), nil
    for _ = 1, 150 do
        coroutine.yield()
        a = arrowOf(before)
        if a then break end
    end
    if a then
        local hs = math.sqrt(a.vx ^ 2 + a.vz ^ 2)
        hang(B, a.x + a.vx / hs * 3, a.y + a.vy / hs * 3 - 0.2, a.z + a.vz / hs * 3)
        for _ = 1, 20 do
            coroutine.yield()
            if st().knocks > k0 then break end
        end
    end
    s = st()
    r = flight("an arrow", B, 25)
    fwd = a and cross(up, unit({ a.vx, 0, a.vz })) or up
    -- 0.2 over its centre at 6 a second: 1.5 x 0.2 x 6 / 0.6^2 = 5 at most
    check("air: an arrow over its centre turns it forward", s.knocks > k0 and r.rate > 3 and r.rate < 6.5
        and dot3(unit(r.w), fwd) > 0.95, string.format("%.3f radians a second, along the axis across the shot %.3f",
        r.rate, dot3(unit(r.w), fwd)))
    checkPath("air: an arrow", r)
    wait(60)
    selectWeapon(1)
    -- another ball, half a ball's width to one side
    put(F.x + 6, F.z, 270)
    ball.add("probe2", { x = F.x, y = gy + R + 0.1, z = F.z, radius = R, object = "BEACH_BALL", group = "ball" })
    for _ = 1, 900 do
        coroutine.yield()
        if ball.state("probe2").asleep then break end
    end
    calm(F, d)
    hang("probe2", F.x, gy + R + 3, F.z)
    ball.set(B, { x = F.x - d[1] * 2 - d[2] * 0.6, y = gy + R + 3, z = F.z - d[2] * 2 + d[1] * 0.6, vx = 5 * d[1], vy = 0,
        vz = 5 * d[2] })
    local m0 = st().meets
    local last = st()
    for _ = 1, 60 do
        coroutine.yield()
        if st().meets > m0 then break end
        last = st()
    end
    local met, o = st(), ball.state("probe2")
    local n = unit({ o.x - met.x, 0, o.z - met.z })
    local vn = last.vx * n[1] + last.vz * n[3]
    -- the other's surface drags this one's back at the contact
    local rub = cross(n, { -(last.vx - n[1] * vn), 0, -(last.vz - n[3] * vn) })[2]
    local prev = o.turn
    r = flight("another ball", B, 12)
    o = ball.state("probe2")
    local other = turned(prev, o.turn)
    check("air: two balls that meet off centre turn each other", met.meets > m0 and r.w[2] * rub > 0
        and math.abs(r.w[2]) > 0.5 and other[2] * rub > 0 and dot3(unit(r.w), up) ^ 2 > 0.9, string.format(
        "round the up axis: this one %.3f a second, the other %.3f in %d ticks, the slip's sense %s", r.w[2], other[2],
        r.ticks, rub > 0 and "+" or "-"))
    checkPath("air: another ball", r)
    ball.remove("probe2")
end

-- ---------------------------------------------------------------- main
local function main()
    local p0
    repeat
        steadyPlay(120)
        p0 = pl()
    until ((p0.x + 300) ^ 2 + (p0.z + 278) ^ 2) < 400 ^ 2
    say("STAGE in-play tick=%d", tick)
    mem.write_u32(mem.cell_info("playerEnableDeath").address, 0)
    local site = plan.site or { -90, -247 }
    local gy = toPlateau(site[1], site[2], 270)
    assert(gy, "no ground at the site")
    steadyPlay(30)
    local F = survey()
    assert(F, "no flat ground near the site")
    say("site: the flattest ground near %s: %s, spread %.3f (%.3f .. %.3f) within %d", fmt3(site[1], 0, site[2]),
        fmt3(F.x, F.y, F.z), F.hi - F.lo, F.lo, F.hi, plan.window or 5)
    local d = plan.push_dir or { -1, 0 }
    local perp = { d[2], -d[1] }
    -- where the player waits during the tests he takes no part in: off the ramp's and the pool's ground
    local park = plan.park or { 6, 0 }
    local function parkPlayer() put(F.x + park[1], F.z + park[2], 270) end
    parkPlayer()
    local ok, err = pcall(ball.add, B, { x = F.x, y = F.y + R + 3, z = F.z, radius = R, object = "BEACH_BALL",
        group = "ball" })
    check("the ball is added", ok, ok and "BEACH_BALL of group ball" or tostring(err))
    local drawn
    for i = 1, 900 do
        coroutine.yield()
        if st().drawn then drawn = i; break end
    end
    local s = st()
    check("its object is made", drawn ~= nil, string.format("placed id %s, made after %s ticks", tostring(s.object),
        tostring(drawn)))
    if not drawn then
        ball.add(B, { x = F.x, y = F.y + R + 3, z = F.z, radius = R })
        say("the ball added again without an object (its simulation only)")
    end
    follow(600)
    drop(F)
    slopeAndWall(F)
    calibrate(F, perp)
    push(F, d, 1.0, "run", 5, 150)
    push(F, d, plan.walk or 0.75, "walk", 3, 360)
    sword(F, d)
    arrow(F, d)
    parkPlayer()
    waterTest(F)
    airHits(F, d)
    local list = ball.list()
    say("list: %d ball(s); %s", #list, list[1] and (list[1].mod .. "/" .. list[1].name) or "-")
    check("ball.remove", ball.remove(B) and ball.state(B) == nil)
    wait(30)
    say("STAGE done tick=%d fails=%d", tick, fails)
end

local co = coroutine.create(main)
mod.on_tick(function()
    tick = tick + 1
    if coroutine.status(co) ~= "suspended" then return end
    local ok, err = coroutine.resume(co)
    if not ok then say("STAGE failed: %s", tostring(err)) end
end)
