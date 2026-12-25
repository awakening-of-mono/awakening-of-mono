-- The ball follow-up probe, headless from a New Game. Two balls (the beach ball's
-- model, built into groups/ball by make_group.py) on the shrine cliff's plateau, then one on the field east of the
-- shrine:
--   turn    a ball rolled along the ground: its drawn object's turn, read back from the game (ball.state().turn),
--           turns each tick by its travel over its radius, about the axis across its roll;
--   meet    a ball rolled into another at rest, head on and then off centre: they bounce apart, never pass into
--           each other, and the speed is shared as two balls' impact with the bounce 0.6;
--   arrow   an arrow that meets a ball glances off it there (the game's rebound state), never flying on past it,
--           and knocks it;
--   agro    the player rides Agro at a gallop into a ball: it is sent off ahead of her, and her travel each tick is
--           what it was before; a second ball in the air on her line is sent off turning forward.
-- Test aids, all listed in the write-up: colossus.place_player (onto the plateau through the north plain, beside each
-- test, onto the field), playerEnableDeath 0, ball.set (each test's ball put in place with its start speed), for the
-- arrow the ball on the flying arrow's line when a shot on the ground misses, agro.place (Agro put on the field, as
-- tests/mods/mount_followup_probe), and the ball put on her line ahead of her once she gallops.
local tick, fails = 0, 0
local plan = json.load("plan.json") or {}
local R = 0.6

local function say(fmt, ...)
    log.info(string.format("[ballf] " .. fmt, ...))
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
local function hdist(ax, az, bx, bz) return math.sqrt((ax - bx) ^ 2 + (az - bz) ^ 2) end
local function yawTo(dx, dz) return math.deg(math.atan(dx, dz)) end

-- The ball `name` put at (x, z), its centre its radius over the ground there (+ up), with a velocity.
local function place(name, x, z, up, vx, vz)
    local gy = placed.ground(x, z, 30) or 0
    local r = ball.state(name).radius
    ball.set(name, { x = x, y = gy + r + (up or 0), z = z, vx = vx or 0, vy = 0, vz = vz or 0 })
    return gy
end
local function waitDrawn(name, n)
    for i = 1, n or 900 do
        local s = ball.state(name)
        if s and s.drawn and s.turn then return i end
        coroutine.yield()
    end
end
local function settle(name, n)
    for _ = 1, n or 300 do
        coroutine.yield()
        if ball.state(name).asleep then return true end
    end
    return false
end

-- ---------------------------------------------------------------- turn: the drawn turn follows the roll
local function qmul(a, b)
    return { a[4] * b[1] + a[1] * b[4] + a[2] * b[3] - a[3] * b[2], a[4] * b[2] - a[1] * b[3] + a[2] * b[4] + a[3] * b[1],
        a[4] * b[3] + a[1] * b[2] - a[2] * b[1] + a[3] * b[4], a[4] * b[4] - a[1] * b[1] - a[2] * b[2] - a[3] * b[3] }
end
-- The turn from q1 to q2 (q2 = d q1): its angle and axis.
local function delta(q1, q2)
    local d = qmul(q2, { -q1[1], -q1[2], -q1[3], q1[4] })
    if d[4] < 0 then d = { -d[1], -d[2], -d[3], -d[4] } end
    local s = math.sqrt(d[1] ^ 2 + d[2] ^ 2 + d[3] ^ 2)
    local ang = 2 * math.atan(s, d[4])
    return ang, s > 1e-9 and { d[1] / s, d[2] / s, d[3] / s } or { 0, 0, 0 }
end
-- Follows ball `name` n ticks; on each rolling tick (on the ground, out of the water, moving over 0.5 a second, not
-- meeting anything) compares the drawn turn's change with its travel over its radius, and its axis with the axis
-- across its roll (the ground's normal crossed with the travel).
local function turnTrace(name, n, stopAt)
    local prev = ball.state(name)
    local rows, worst, axisWorst, total, rolled = 0, 0, 1, 0, 0
    local sample = {}
    for i = 1, n do
        coroutine.yield()
        local s = ball.state(name)
        if stopAt and stopAt(s) then break end
        if s.turn and prev.turn and s.on_ground and prev.on_ground and not s.in_water and s.speed > 0.5
            and s.meets == prev.meets then
            local dx, dz = s.x - prev.x, s.z - prev.z
            local travel = math.sqrt(dx * dx + dz * dz)
            local ang, ax = delta(prev.turn, s.turn)
            local want = travel / s.radius
            -- the axis across the roll: up x travel = (dz, 0, -dx)
            local ex, ez = dz / travel, -dx / travel
            local along = ax[1] * ex + ax[3] * ez
            rows = rows + 1
            total = total + ang
            rolled = rolled + want
            worst = math.max(worst, math.abs(ang - want) / want)
            axisWorst = math.min(axisWorst, along)
            if rows % 20 == 1 then
                sample[#sample + 1] = string.format("%d: turned %.4f, travel/r %.4f, axis.across %.3f", i, ang, want,
                    along)
            end
        end
        prev = s
    end
    say("turn %s: %d rolling ticks; drawn turn %.3f rad in all, travel over radius %.3f; %s", name, rows, total, rolled,
        table.concat(sample, "; "))
    return rows, worst, axisWorst, total, rolled
end

-- ---------------------------------------------------------------- meet: two balls
-- Rolled along -x, down the plateau's gentle westward fall (up it, rolling friction and the rise stop a ball rolled
-- at 4 a second before it has gone 3).
local DIRX = -1
local function meet(F, label, offset, speed)
    -- B at rest at F; A rolled at it along DIRX from 4 back, `offset` across (z)
    place("b", F.x, F.z, 0)
    place("a", F.x - 4 * DIRX, F.z + offset, 0)
    settle("b", 120)
    settle("a", 120)
    local a0 = ball.state("a")
    ball.set("a", { vx = speed * DIRX, vz = 0 })
    local minGap, hitAt, before, after = 1e9, nil, nil, nil
    local va, vb
    local m0 = a0.meets
    local rows, worst, axisWorst, total, rolled = turnTrace("a", 240, function(s)
        local b = ball.state("b")
        minGap = math.min(minGap, math.sqrt((s.x - b.x) ^ 2 + (s.y - b.y) ^ 2 + (s.z - b.z) ^ 2))
        if s.meets > m0 then
            hitAt = true
            return true
        end
        before = { vx = s.vx, vz = s.vz, speed = s.speed }
    end)
    -- 5 ticks after the meeting: both speeds
    for _ = 1, 5 do
        coroutine.yield()
        local s, b = ball.state("a"), ball.state("b")
        minGap = math.min(minGap, math.sqrt((s.x - b.x) ^ 2 + (s.y - b.y) ^ 2 + (s.z - b.z) ^ 2))
    end
    local s, b = ball.state("a"), ball.state("b")
    va, vb = { s.vx, s.vz, s.speed }, { b.vx, b.vz, b.speed }
    for _ = 1, 600 do
        coroutine.yield()
        local s2, b2 = ball.state("a"), ball.state("b")
        minGap = math.min(minGap, math.sqrt((s2.x - b2.x) ^ 2 + (s2.y - b2.y) ^ 2 + (s2.z - b2.z) ^ 2))
        if s2.asleep and b2.asleep then break end
    end
    local s3, b3 = ball.state("a"), ball.state("b")
    say("meet %s: a in at (%.2f, %.2f) %.2f a second; 5 ticks after: a (%.2f, %.2f) %.2f, b (%.2f, %.2f) %.2f; "
        .. "nearest centres %.3f (radii %.1f + %.1f); meets a %d b %d; at rest a %s b %s",
        label, before and before.vx or 0, before and before.vz or 0, before and before.speed or 0, va[1], va[2], va[3],
        vb[1], vb[2], vb[3], minGap, R, R, s3.meets, b3.meets, fmt3(s3.x, s3.y, s3.z), fmt3(b3.x, b3.y, b3.z))
    return hitAt, before, va, vb, minGap, { rows, worst, axisWorst, total, rolled }
end

-- ---------------------------------------------------------------- arrow
local function selectWeapon(w)
    for _ = 1, 8 do
        if game.call.getSelectWeapon() == w then break end
        colossus.press("right", 2)
        wait(60)
    end
    return game.call.getSelectWeapon()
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
-- One shot: square held to draw; onShot(arrow) when it leaves. Then the arrows followed 60 ticks: each tick, the
-- arrow nearest the shot's line (its place along the shot and its state).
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
    local hs = math.sqrt(arrow.vx ^ 2 + arrow.vz ^ 2)
    local ux, uz = arrow.vx / hs, arrow.vz / hs
    local track = {}
    for i = 1, 60 do
        coroutine.yield()
        local best
        for _, a in ipairs(player.arrows()) do
            local old = false
            for _, b in ipairs(before) do
                if math.abs(a.x - b.x) < 0.01 and math.abs(a.z - b.z) < 0.01 then old = true end
            end
            local across = math.abs((a.x - arrow.x) * uz - (a.z - arrow.z) * ux)
            if not old and across < 2 and (not best or across < best.across) then
                best = { across = across, along = (a.x - arrow.x) * ux + (a.z - arrow.z) * uz, state = a.state,
                    x = a.x, y = a.y, z = a.z }
            end
        end
        track[i] = best
    end
    return arrow, track, ux, uz
end
local function arrowTest(F, d)
    local w = selectWeapon(4)
    local P = { F.x - d[1] * 6, F.z - d[2] * 6 }
    -- the aiming shot, the balls out of the way
    place("a", F.x + d[2] * 8, F.z - d[1] * 8, 0)
    place("b", F.x + d[2] * 10, F.z - d[1] * 10, 0)
    put(P[1], P[2], yawTo(d[1], d[2]))
    wait(60)
    local aim = shoot()
    if not aim then
        check("an arrow that meets a ball glances off it there", false, "no arrow (weapon " .. tostring(w) .. ")")
        return
    end
    local hs = math.sqrt(aim.vx ^ 2 + aim.vz ^ 2)
    local ux, uz = aim.vx / hs, aim.vz / hs
    say("arrow: the aiming shot from %s heading (%.3f, %.3f) pitch %.1f, %.1f a second", fmt3(aim.x, aim.y, aim.z), ux,
        uz, math.deg(math.atan(aim.vy, hs)), math.sqrt(hs ^ 2 + aim.vy ^ 2))
    -- shot 1: ball a, made larger (0.9) so the level shot's line passes through it, on the ground 5 out on that line
    ball.set("a", { radius = 0.9 })
    waitDrawn("a", 300)
    local bx, bz = aim.x + ux * 5, aim.z + uz * 5
    local gy = place("a", bx, bz, 0)
    settle("a", 60)
    local how = "a ball of radius 0.9 on the ground on the aiming shot's line, 5 out"
    local b0 = ball.state("a")
    local k0 = b0.knocks
    local shot, track = shoot()
    if ball.state("a").knocks == k0 then
        say("arrow: the ball on the ground was missed (the line %.2f over its ground, its top %.2f)",
            aim.y + 5 * aim.vy / hs - gy, 1.8)
        place("a", bx, bz, 0)
        settle("a", 60)
        b0 = ball.state("a")
        shot, track = shoot(function(a)
            local h2 = math.sqrt(a.vx ^ 2 + a.vz ^ 2)
            ball.set("a", { x = a.x + a.vx / h2 * 3, y = a.y + a.vy / h2 * 3, z = a.z + a.vz / h2 * 3, vx = 0, vy = 0,
                vz = 0 })
            b0 = ball.state("a")
        end)
        how = "the ball put on the flying arrow's line 3 out (aid)"
    end
    local s = ball.state("a")
    -- the ball's surface along the shot, from the shot's start, when it was met
    local ballAlong = shot and ((b0.x - shot.x) * ux + (b0.z - shot.z) * uz) or 0
    local maxAlong, states, firstOff, stopAt = -1e9, {}, nil, nil
    for i, t in ipairs(track or {}) do
        if t then
            maxAlong = math.max(maxAlong, t.along)
            if t.state ~= 0 and not firstOff then
                firstOff = i
                stopAt = t
            end
            states[#states + 1] = string.format("%d:%d/%.2f", i, t.state, t.along)
        end
    end
    say("arrow: %s; knocks %d -> %d; the ball's centre %.2f along the shot (radius %.1f); the arrow's furthest %.2f; "
        .. "states (tick:state/along) %s", how, k0, s.knocks, ballAlong, s.radius, maxAlong,
        table.concat(states, " ", 1, math.min(#states, 30)))
    local moved = (s.x - b0.x) * ux + (s.z - b0.z) * uz
    check("an arrow that meets a ball glances off it there", s.knocks > k0 and stopAt ~= nil and stopAt.state == 1
        and maxAlong <= ballAlong + 0.1, string.format(
        "%s: state %s from tick %s at %.2f along the shot, the ball's centre at %.2f; furthest along %.2f (never past "
        .. "the ball's centre)", how, stopAt and tostring(stopAt.state) or "-", tostring(firstOff),
        stopAt and stopAt.along or -1, ballAlong, maxAlong))
    check("and still knocks it", s.knocks > k0 and moved > 0.5, string.format(
        "knocks %d -> %d, moved %.2f along the shot", k0, s.knocks, moved))
    ball.set("a", { radius = R })
    waitDrawn("a", 300)
    selectWeapon(1)
end

-- ---------------------------------------------------------------- agro
local function agroLine(label)
    local a = agro.state()
    if not a then
        say("%s: no Agro", label)
        return nil
    end
    local p = pl()
    say("%s: Agro at %s yaw %.1f speed %.3f riding %s | player %s %s", label, fmt3(a.x, a.y, a.z), a.yaw, a.speed,
        tostring(a.riding), a.player_mode, fmt3(p.x, p.y, p.z))
    return a
end
local function mountUp()
    for _, side in ipairs({ -1.1, 1.1, -0.8, 0.8, -1.4, 1.4 }) do
        local a = agro.state()
        local yaw = math.rad(a.yaw)
        local rx, rz = math.cos(yaw), -math.sin(yaw)
        local px, pz = a.x + side * rx, a.z + side * rz
        local face = math.deg(math.atan(a.x - px, a.z - pz))
        colossus.place_player(px, pl().y + 0.5, pz, face)
        wait(20)
        colossus.press("triangle", 4)
        for _ = 1, 8 do
            wait(30)
            local s = agro.state()
            if s and s.riding then return true end
        end
    end
    return false
end
local function agroTest()
    local fx, fz = plan.field and plan.field[1] or 110, plan.field and plan.field[2] or -230
    colossus.place_player(fx, (colossus.terrain(0, fx, fz) or pl().y) + 1.5, fz, 90)
    wait(300)
    local best, bestYaw = 1e9, 90
    for k = 0, 15 do
        local ang = k * math.pi / 8
        local y0 = colossus.terrain(0, fx, fz)
        local worst = 0
        for dd = 10, 160, 10 do
            local y1 = colossus.terrain(0, fx + dd * math.sin(ang), fz + dd * math.cos(ang))
            if not y0 or not y1 then worst = 1e9 break end
            worst = math.max(worst, math.abs(y1 - y0))
            y0 = y1
        end
        if worst < best then best, bestYaw = worst, math.deg(ang) end
    end
    local fy = colossus.terrain(0, fx, fz) or pl().y
    agro.place(fx, fy + 1, fz, bestYaw)
    wait(90)
    agroLine("on the field")
    if not mountUp() then
        check("Agro at a gallop runs into the ball", false, "not mounted")
        return
    end
    -- the ball for this test is added on the field, so its object is placed with the field's area
    local gy0 = placed.ground(fx, fz - 30, fy + 20) or fy
    local ok, err = pcall(ball.add, "g", { x = fx, y = gy0 + R + 0.5, z = fz - 30, radius = R, object = "BEACH_BALL",
        group = "ball" })
    if not ok then
        check("Agro at a gallop runs into the ball", false, tostring(err))
        return
    end
    waitDrawn("g", 600)
    colossus.sticks { lx = 0, ly = 0, ticks = 120 }
    wait(150)
    colossus.sticks { ly = -1, ticks = 3000 }
    colossus.press("cross", 4)
    wait(140)
    for _ = 1, 12 do
        colossus.press("cross", 4)
        wait(20)
    end
    -- galloping: her travel a tick over 20 ticks
    local a0 = agro.state()
    for _ = 1, 3 do
        colossus.press("cross", 4)
        wait(20)
    end
    local a1 = agro.state()
    say("gallop: %.4f a tick over 60 ticks, controller speed %.3f, yaw %.1f", hdist(a0.x, a0.z, a1.x, a1.z) / 60,
        a1.speed, a1.yaw)
    -- the ball put on the ground on her line 14 ahead (an aid), at rest
    local yr = math.rad(a1.yaw)
    local bx, bz = a1.x + math.sin(yr) * 14, a1.z + math.cos(yr) * 14
    local gy = placed.ground(bx, bz, a1.y + 10) or colossus.terrain(0, bx, bz) or a1.y
    ball.set("g", { x = bx, y = gy + R, z = bz, vx = 0, vy = 0, vz = 0 })
    local s0 = ball.state("g")
    local travel, contact, sent, track = {}, nil, 0, {}
    local prev = agro.state()
    for i = 1, 150 do
        if i % 20 == 0 then colossus.press("cross", 4) end
        coroutine.yield()
        local a, s = agro.state(), ball.state("g")
        travel[i] = hdist(a.x, a.z, prev.x, prev.z)
        prev = a
        if not contact and s.pushes > s0.pushes then contact = i end
        if contact and i - contact <= 6 then sent = math.max(sent, s.speed) end
        if i % 10 == 0 or (contact and i - contact <= 3) then
            track[#track + 1] = string.format("%d: agro %.3f/tick, ball %s %.2f a second, %.2f from her", i, travel[i],
                fmt3(s.x, s.y, s.z), s.speed, hdist(a.x, a.z, s.x, s.z))
        end
    end
    local function mean(from, to)
        local sum, n = 0, 0
        for i = math.max(1, from), math.min(#travel, to) do sum, n = sum + travel[i], n + 1 end
        return n > 0 and sum / n or 0
    end
    local c = contact or 75
    local pre, post = mean(c - 20, c - 1), mean(c + 1, c + 20)
    local s = ball.state("g")
    say("agro: the ball at %s on her line 14 ahead; contact at tick %s; trace %s", fmt3(bx, gy + R, bz),
        tostring(contact), table.concat(track, "; "))
    check("Agro at a gallop runs into the ball and it moves off", contact ~= nil and sent > pre * 60 and
        sent < pre * 60 + 2.5, string.format("her travel %.3f a tick (%.2f a second) before the contact; the ball sent "
        .. "at %.2f a second, %.2f from where it lay 150 ticks on", pre, pre * 60, sent, hdist(s.x, s.z, bx, bz)))
    check("and Agro is not stopped by it", contact ~= nil and post > pre * 0.9, string.format(
        "her travel %.3f a tick over the 20 ticks before the contact, %.3f over the 20 after", pre, post))
    -- a new ball (no turn of its own) held in the air 4 ahead of her until it is drawn, then let fall
    local function ahead()
        local a = agro.state()
        local yw = math.rad(a.yaw)
        local hx, hz = a.x + math.sin(yw) * 4, a.z + math.cos(yw) * 4
        return { x = hx, y = a.y + 1.6, z = hz, vx = 0, vy = 0, vz = 0,
            radius = R, object = "BEACH_BALL", group = "ball" }
    end
    ball.remove("g")
    ball.add("h", ahead())
    for _ = 1, 60 do
        coroutine.yield()
        local h = ball.state("h")
        if h.drawn and h.turn then break end
        local at = ahead()
        ball.set("h", { x = at.x, y = at.y, z = at.z, vx = 0, vy = 0, vz = 0 })
    end
    local h0, hit = ball.state("h"), nil
    for _ = 1, 40 do
        coroutine.yield()
        if ball.state("h").pushes > h0.pushes then hit = ball.state("h") break end
    end
    local turn, ticks, axis = 0, 0, 1
    local was, spins = hit, {}
    for _ = 1, hit and 12 or 0 do
        coroutine.yield()
        local now = ball.state("h")
        if now.on_ground or now.in_water or now.pushes ~= was.pushes then break end
        spins[#spins + 1] = string.format("%.2f", now.spin)
        local ang, ax = delta(was.turn, now.turn)
        local sp = math.sqrt(now.vx ^ 2 + now.vz ^ 2)
        axis = math.min(axis, (ax[1] * now.vz - ax[3] * now.vx) / sp)
        turn, ticks, was = turn + ang, ticks + 1, now
    end
    say("agro: the ball in the air sent from %s; spin each tick after %s", hit and fmt3(hit.x, hit.y, hit.z) or "-",
        table.concat(spins, " "))
    check("in the air, Agro sends it off turning forward", hit ~= nil and not hit.on_ground and not hit.in_water and ticks >= 3
        and h0.spin == 0 and turn / ticks > 0.1 and turn / ticks < 25 / 60 + 0.001 and axis > 0.7, string.format(
        "%.3f radians a tick over %d ticks off the ground, spin %.3f before, sent at %.2f a second; along the axis across its way at least "
        .. "%.3f", ticks > 0 and turn / ticks or 0, ticks, h0.spin, hit and hit.speed or 0, axis))
    colossus.sticks { ticks = 1 }
    ball.remove("h")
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
    local site = plan.site or { -90, -249 }
    local gy = toPlateau(site[1] + 6, site[2], 270)
    assert(gy, "no ground at the site")
    steadyPlay(30)
    local F = { x = site[1], z = site[2], y = placed.ground(site[1], site[2], 30) }
    say("site %s", fmt3(F.x, F.y, F.z))
    for _, n in ipairs({ "a", "b" }) do
        local ok, err = pcall(ball.add, n, { x = F.x + (n == "a" and 4 or 0), y = F.y + R + 1, z = F.z, radius = R,
            object = "BEACH_BALL", group = "ball" })
        check("ball " .. n .. " added", ok, ok and nil or tostring(err))
    end
    check("both drawn, their turn read back", waitDrawn("a") ~= nil and waitDrawn("b") ~= nil)
    settle("a", 300)
    settle("b", 300)
    say("STAGE meet tick=%d", tick)
    local hit, before, va, vb, gap, turn = meet(F, "head on", 0, 5)
    local rows, worst, axisWorst, total, rolled = table.unpack(turn)
    check("the drawn turn follows the roll", rows >= 20 and worst < 0.05 and axisWorst > 0.95, string.format(
        "%d rolling ticks: the turn read back from the drawn object each tick within %.1f %% of its travel over its "
        .. "radius, its axis along the axis across the roll (dot at least %.3f); %.3f rad in all against %.3f",
        rows, worst * 100, axisWorst, total, rolled))
    local inSpeed = before and before.speed or 0
    check("two balls meet and bounce off each other", hit and va[3] < inSpeed * 0.4 and vb[1] * DIRX > inSpeed * 0.6
        and gap > 2 * R - 0.1, string.format("a in at %.2f a second; after: a %.2f, b %.2f along -x (%.2f and %.2f for "
        .. "the bounce 0.6); nearest centres %.3f (2 x radius %.1f)", inSpeed, va[3], vb[1] * DIRX, inSpeed * 0.2,
        inSpeed * 0.8, gap, 2 * R))
    local hit2, before2, va2, vb2, gap2 = meet(F, "off centre", 0.7, 5)
    check("off centre, they part at an angle", hit2 and math.abs(vb2[2]) > 0.3 and math.abs(va2[2]) > 0.3 and
        vb2[2] * va2[2] < 0 and gap2 > 2 * R - 0.1, string.format(
        "a in at %.2f along -x, 0.7 across; after: a (%.2f, %.2f), b (%.2f, %.2f); nearest centres %.3f",
        before2 and before2.speed or 0, va2[1], va2[2], vb2[1], vb2[2], gap2))
    say("STAGE arrow tick=%d", tick)
    arrowTest(F, plan.shot_dir or { -1, 0 })
    say("STAGE agro tick=%d", tick)
    agroTest()
    say("STAGE done tick=%d fails=%d", tick, fails)
end

local co = coroutine.create(main)
mod.on_tick(function()
    tick = tick + 1
    if coroutine.status(co) ~= "suspended" then return end
    local ok, err = coroutine.resume(co)
    if not ok then say("STAGE failed: %s", tostring(err)) end
end)
