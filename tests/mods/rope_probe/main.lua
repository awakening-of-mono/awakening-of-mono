-- The rope probe, headless from a New Game. The rope (mods_examples/shrine_rope's
-- model, built into groups/rope by make_group.py) is spawned hanging from the tree on the cliff east of the shrine
-- square, its group cloth chain given the player's weight (cloth.chain_set weight), and:
--   still   with no player on it, the rope hangs straight down from its anchor and does not move;
--   grab    the player runs at it from the cliff top and jumps with grab held (the real pad); if no jump catches it,
--           the rope is moved nearer the lip and the jumps tried again; last, a placement in the air beside it;
--   hang    the grab's push (the node's speed against the player's), the swing (the held node's offset from the
--           anchor's vertical along the push, its turns), the grip point against the bones' line as the cloth laid
--           it and against the motion's line, every tick;
--   settle  after letting go, the rope's swing dying away until it hangs still again.
-- Test aids, all listed in the write-up: colossus.place_player (to the cliff top before each run-up, and the last
-- resort beside the rope), playerEnableDeath 0 (the drop below the rope), colossus.place (the rope moved between
-- tries, if needed).
local tick = 0
local plan = json.load("plan.json") or {}
local fails = 0

local function say(fmt, ...)
    log.info(string.format("[rope] " .. fmt, ...))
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
        steady = (playing and p and p.mode == "DEFAULT" and p.hp > 0) and steady + 1 or 0
        coroutine.yield()
    end
end
-- The player held over (x, z) until the ground there answers above minY, then put on it.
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
-- The shrine square's outer ground pieces stand only in its outer segment variation, which its event asks for while
-- the player stands on the north plain: go there first.
local function toPlateau(x, z, yaw)
    local y = goTo(x, z, yaw, 120, -5)
    if y then return y end
    goTo(-287, -190, 0, 3600, -20)
    steadyPlay(90)
    return goTo(x, z, yaw, 3600, -5)
end
local function sub(a, b) return { a[1] - b[1], a[2] - b[2], a[3] - b[3] } end
local function len(v) return math.sqrt(v[1] * v[1] + v[2] * v[2] + v[3] * v[3]) end
local function hlen(v) return math.sqrt(v[1] * v[1] + v[3] * v[3]) end
local function fmt3(v) return v and string.format("(%.3f, %.3f, %.3f)", v[1], v[2], v[3]) or "-" end

local H, CH
local anchor
local stickSense = 1
-- The left stick toward a world place, camera-relative (the pilot's way: tests/mods/dormin_pilot).
local function stickToward(x, z, ticks)
    local cam = cell.gcGlobalVar.cameraPos
    local p = pl()
    local fx, fz = p.x - cam[0], p.z - cam[2]
    local fl = math.max(0.001, math.sqrt(fx * fx + fz * fz))
    fx, fz = fx / fl, fz / fl
    local dx, dz = x - p.x, z - p.z
    local fwd = dx * fx + dz * fz
    local side = (dx * fz - dz * fx) * stickSense
    local m = math.max(0.001, math.abs(fwd), math.abs(side))
    colossus.sticks { lx = side / m, ly = -fwd / m, ticks = ticks }
end
local function state() return cloth.chain_state(CH) end

-- ---------------------------------------------------------------- still
local function still(tol, label)
    wait(60)
    local s0 = state()
    local prev, moveMax, offMax = s0.nodes, 0, 0
    for _ = 1, 120 do
        coroutine.yield()
        local s = state()
        for i, n in ipairs(s.nodes) do
            moveMax = math.max(moveMax, len(sub(n, prev[i])))
            offMax = math.max(offMax, hlen(sub(n, anchor)))
        end
        prev = s.nodes
    end
    local s = state()
    local tip = s.nodes[#s.nodes]
    say("still: %d nodes, node 1 %s, tip %s, the anchor %s; joints %d", #s.nodes, fmt3(s.nodes[1]), fmt3(tip),
        fmt3(anchor), #s.joints)
    check(label or "the rope hangs straight down from its anchor", offMax < (tol or 0.01),
        string.format("largest sideways offset of a node from the anchor's vertical %.5f over 120 ticks", offMax))
    check("and is still", moveMax < 0.001, string.format("largest move of a node in a tick %.6f", moveMax))
    local ropeLen = plan.rope_length or 6.5
    check("its length", math.abs((anchor[2] - tip[2]) - (0.15 + ropeLen)) < 0.05,
        string.format("anchor to tip %.3f (the knot 0.15 and the rope %.2f)", anchor[2] - tip[2], ropeLen))
    local okb, boot = pcall(game.call.bossStatBootChk)
    say("no fight: bossStatBootChk %s (the life bar, boss camera and sword light are off below 0)",
        okb and tostring(boot) or "?")
    return offMax, moveMax
end

-- ---------------------------------------------------------------- grab
local function calibrate()
    -- A short walk on the flat west of the run-up: the stick's sense against the camera.
    local from = plan.run_from or { -80.5, -247.0 }
    toPlateau(from[1] - 5, from[2], 90)
    steadyPlay(30)
    local p0 = pl()
    for _ = 1, 3 do stickToward(from[1] - 9, from[2] - 2, 10); wait(10) end
    local p1 = pl()
    local d0 = math.sqrt((from[1] - 9 - p0.x) ^ 2 + (from[2] - 2 - p0.z) ^ 2)
    local d1 = math.sqrt((from[1] - 9 - p1.x) ^ 2 + (from[2] - 2 - p1.z) ^ 2)
    if d1 > d0 then stickSense = -stickSense end
    say("calibrate: %.2f -> %.2f to go, stick sense %d", d0, d1, stickSense)
    colossus.sticks { ticks = 1 }
    wait(20)
end

local function heldNow()
    local ok, s = pcall(state)
    return ok and s.held and s or nil
end

-- One run-up: from the run-up spot east along the cliff top toward the rope, the jump (triangle alone: with grab
-- held, triangle rolls) pressed at `lip`, before the game's cliff edge stop (DANGER) takes the player, then grab held.
local function runJump(lip, tag)
    local from = plan.run_from or { -80.5, -247.0 }
    colossus.press("", 0)
    local y = toPlateau(from[1], from[2], 90)
    steadyPlay(40)
    say("%s: run-up from (%.2f, %.2f, %.2f) at the rope %s, jump at x >= %.2f", tag, from[1], y or -1, from[2],
        fmt3(anchor), lip)
    local jumped, trace = false, {}
    for i = 1, 150 do
        local p = pl()
        -- aimed past the rope, and back onto its line when the run drifts off it
        local aimZ = anchor[3] + (anchor[3] - p.z) * 3
        if not jumped then
            stickToward(anchor[1] + 3, aimZ, 2)
            if p.x >= lip then
                colossus.press("triangle", 6)
                jumped = i
            end
        else
            if i - jumped < 14 then stickToward(anchor[1] + 3, aimZ, 2) end
            if i - jumped == 6 then colossus.press("r1", 100000) end
        end
        if i % 4 == 0 or jumped == i then
            trace[#trace + 1] = string.format("%d:%s(%.2f,%.2f,%.2f)", i, p.mode, p.x, p.y, p.z)
        end
        coroutine.yield()
        local s = heldNow()
        if s then
            say("%s: held at tick %d of the run (jump at %s): node %d, grip %s; trace %s", tag, i, tostring(jumped),
                s.held_node or -1, fmt3(s.grip), table.concat(trace, " "))
            return true
        end
        if jumped and i - jumped > 70 then break end
    end
    say("%s: no hold; trace %s", tag, table.concat(trace, " "))
    colossus.press("", 0)
    colossus.sticks { ticks = 1 }
    wait(30)
    return false
end

-- A jump forward from standing at the lip, the stick toward the rope, grab held once in the air.
local function standJump()
    toPlateau(anchor[1] - 1.5, anchor[3], 90)
    steadyPlay(40)
    local p0 = pl()
    say("stand jump: from (%.2f, %.2f, %.2f) at the rope %s", p0.x, p0.y, p0.z, fmt3(anchor))
    local trace = {}
    for i = 1, 100 do
        local p = pl()
        if i <= 16 then stickToward(anchor[1] + 3, anchor[3], 2) end
        if i == 3 then colossus.press("triangle", 6) end
        if i == 9 then colossus.press("r1", 100000) end
        if i % 4 == 0 then trace[#trace + 1] = string.format("%d:%s(%.2f,%.2f,%.2f)", i, p.mode, p.x, p.y, p.z) end
        coroutine.yield()
        if heldNow() then
            say("stand jump: held at tick %d; trace %s", i, table.concat(trace, " "))
            return true
        end
    end
    say("stand jump: no hold; trace %s", table.concat(trace, " "))
    colossus.press("", 0)
    wait(30)
    return false
end

-- The last resort (an aid): the player put in the air beside the rope, facing it, grab held, and moved toward it
-- 0.06 a tick until the hold catches, so the hold has a speed across to take.
local function placeGrab()
    for _, up in ipairs({ 3.2, 2.4, 4.0 }) do
        colossus.press("r1", 100000)
        local x0 = anchor[1] - 1.8
        for k = 0, 24 do
            colossus.place_player(x0 + 0.06 * k, anchor[2] - up, anchor[3], 90)
            coroutine.yield()
            if heldNow() then break end
        end
        for _ = 1, 60 do
            coroutine.yield()
            if heldNow() then
                say("placement: held, %.1f below the anchor", up)
                return true
            end
        end
        colossus.press("", 0)
        wait(30)
        toPlateau((plan.run_from or { -80.5 })[1], anchor[3], 90)
        steadyPlay(30)
    end
    return false
end

-- ---------------------------------------------------------------- hang
local function hang(how)
    local s = state()
    local p = pl()
    say("hang (%s): grabs %d, node %d, grip %s, player %s mode %s; push %s from the player's %s", how, s.grabs,
        s.held_node or -1, fmt3(s.grip), fmt3({ p.x, p.y, p.z }), p.mode, fmt3(s.push), fmt3(s.push_from))
    check("a grab of the rope", s.held and s.grabs >= 1, how)
    local pf = s.push_from or { 0, 0, 0 }
    local dir = { pf[1], 0, pf[3] }
    local dl = hlen(dir)
    if dl < 1e-3 then dir, dl = { 1, 0, 0 }, 1 end
    dir = { dir[1] / dl, 0, dir[3] / dl }
    if s.push then
        local w = s.weight
        check("the grab pushes the held node with the player's speed",
            hlen(pf) > 0.5 and hlen(s.push) > 0.5 * w / (1 + w) * hlen(pf),
            string.format("node speed %s, %.3f across; player %s, %.3f across; weight %.0f (share %.3f)",
                fmt3(s.push), hlen(s.push), fmt3(pf), hlen(pf), w, w / (1 + w)))
    end
    local ticks = plan.hang_ticks or 480
    local held, gripRopeMax, gripMotionMax, followN, apart, apartMax = 0, 0, 0, 0, 0, 0
    local offs, turns, last, peak, lastSign = {}, 0, nil, 0, 0
    local playerGrip = {}
    local modes = {}
    for i = 1, ticks do
        coroutine.yield()
        s = state()
        p = pl()
        modes[p.mode] = (modes[p.mode] or 0) + 1
        if not s.held then
            say("hang: let go by itself at tick %d (mode %s, grip %.1f)", i, p.mode, p.grip)
            break
        end
        held = held + 1
        local n = s.nodes[s.held_node]
        local off = sub(n, anchor)
        local along = off[1] * dir[1] + off[3] * dir[3]
        offs[#offs + 1] = along
        peak = math.max(peak, math.abs(along))
        local sign = along > 0.05 and 1 or along < -0.05 and -1 or 0
        if sign ~= 0 and lastSign ~= 0 and sign ~= lastSign then turns = turns + 1 end
        if sign ~= 0 then lastSign = sign end
        if s.grip_rope then
            gripRopeMax = math.max(gripRopeMax, s.grip_rope)
            if s.grip_rope < 0.5 then followN = followN + 1 end
        end
        if s.grip_motion then
            gripMotionMax = math.max(gripMotionMax, s.grip_motion)
            if s.grip_motion > 0.5 then apart = apart + 1 end
        end
        local pg = len(sub({ p.x, p.y, p.z }, s.grip))
        playerGrip[#playerGrip + 1] = pg
        apartMax = math.max(apartMax, hlen(off))
        if i <= 10 or i % 30 == 0 then
            say("hang %d: node %d at %s (%.3f along, %.3f off the vertical), grip %s rope %.3f motion %.3f, player %s %s",
                i, s.held_node, fmt3(n), along, hlen(off), fmt3(s.grip), s.grip_rope or -1, s.grip_motion or -1,
                fmt3({ p.x, p.y, p.z }), p.mode)
        end
    end
    local pgMin, pgMax = 1e9, 0
    for _, v in ipairs(playerGrip) do pgMin, pgMax = math.min(pgMin, v), math.max(pgMax, v) end
    local mlist = {}
    for m, c in pairs(modes) do mlist[#mlist + 1] = string.format("%s %d", m, c) end
    say("hang: %d ticks held, modes %s", held, table.concat(mlist, ", "))
    check("the held node swings out along the push and back", peak > 0.3 and turns >= 2,
        string.format("peak %.3f along the push, %d turns in %d ticks", peak, turns, held))
    check("the grip point follows the rope every tick", held > 0 and followN == held,
        string.format("within 0.5 of the bones' line as laid on %d of %d ticks (largest %.3f); off the motion's line by over 0.5 on %d (largest %.3f)",
            followN, held, gripRopeMax, apart, gripMotionMax))
    check("the player hangs on the grip", held > 0 and pgMax - pgMin < 1.0,
        string.format("player to grip %.3f .. %.3f", pgMin, pgMax))
    -- the swing over the hold: its amplitude by second
    local by = {}
    for k = 1, #offs, 60 do
        local m = 0
        for j = k, math.min(#offs, k + 59) do m = math.max(m, math.abs(offs[j])) end
        by[#by + 1] = string.format("%.3f", m)
    end
    say("hang: the swing's largest offset each second: %s", table.concat(by, " "))
    return held
end

-- ---------------------------------------------------------------- settle
local function settle()
    colossus.press("", 0)
    local released = false
    for _ = 1, 60 do
        coroutine.yield()
        if not state().held then released = true; break end
    end
    if not released then
        colossus.release_player()
        for _ = 1, 30 do coroutine.yield() end
    end
    local s = state()
    check("let go", not s.held, string.format("grabs %d", s.grabs))
    local ticks = plan.settle_ticks or 1500
    local quietAt, trace, first = nil, {}, nil
    local prev = s.nodes
    for i = 1, ticks do
        coroutine.yield()
        s = state()
        local offMax, moveMax = 0, 0
        for k, n in ipairs(s.nodes) do
            offMax = math.max(offMax, hlen(sub(n, anchor)))
            moveMax = math.max(moveMax, len(sub(n, prev[k])))
        end
        prev = s.nodes
        first = first or offMax
        if offMax < 0.05 and moveMax < 0.002 then
            quietAt = quietAt or i
        else
            quietAt = nil
        end
        if i % 60 == 0 then trace[#trace + 1] = string.format("%d:%.3f", i, offMax) end
        if quietAt and i - quietAt >= 120 then break end
    end
    say("settle: largest offset of a node from the vertical by second %s", table.concat(trace, " "))
    check("after letting go the rope swings back and settles", quietAt ~= nil,
        quietAt and string.format("offset %.3f at let-go; under 0.05 and still from tick %d", first or -1, quietAt)
        or "not still within the window")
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
    local anchors = plan.anchors or { { -74.9, 8.0, -247.0 } }
    anchor = anchors[1]
    local from = plan.run_from or { -80.5, -247.0 }
    local gy = toPlateau(from[1], from[2], 90)
    assert(gy, "no ground at the run-up")
    say("on the cliff top at (%.2f, %.2f, %.2f)", from[1], gy, from[2])
    steadyPlay(60)
    local err
    H, err = colossus.spawn { group = "rope", object = "SHRINEROPE_P", x = anchor[1], z = anchor[3], y = anchor[2],
        follow = false, scale = 1, points = 1, feet = { 10 } }
    assert(H, err)
    while true do
        local st, why = colossus.state(H)
        if st == "ready" then break end
        assert(st ~= "failed", "spawn failed: " .. tostring(why))
        coroutine.yield()
    end
    local rx, ry, rz = colossus.position(H)
    say("STAGE ready tick=%d: root (%.3f, %.3f, %.3f)", tick, rx, ry, rz)
    local ids = cloth.chains(H)
    check("the group's chain is on the rope", #ids == 1, string.format("%d chains", #ids))
    CH = ids[1]
    cloth.chain_set(CH, { weight = plan.weight or 40 })
    local s = state()
    say("chain %d: %d nodes, %d bones, pull %.3g gravity %.3g damping %.3g stiffness %.3g wind %.3g weight %.3g",
        CH, #s.nodes, #s.joints - 1, s.pull, s.gravity, s.damping, s.stiffness, s.wind, s.weight)
    still()
    calibrate()
    local how
    for ai, a in ipairs(anchors) do
        if ai > 1 then
            anchor = a
            colossus.place(H, { x = a[1], z = a[3], y = a[2] })
            wait(240)
            say("the rope moved to %s", fmt3(anchor))
        end
        for li, lip in ipairs(plan.lips or { -76.7 }) do
            if runJump(lip, string.format("jump %d.%d", ai, li)) then
                how = string.format("a running jump from the cliff top (rope at %s, jump at x %.2f)", fmt3(anchor), lip)
                break
            end
        end
        if how then break end
    end
    if not how and standJump() then
        how = string.format("a standing jump forward from the cliff's lip (rope at %s)", fmt3(anchor))
    end
    if not how and placeGrab() then how = "a placement in the air beside the rope (aid)" end
    if how then
        hang(how)
        settle()
    else
        check("a grab of the rope", false, "no jump and no placement caught it")
    end
    still(0.05, "after the settle it hangs straight down again (within the settle's 0.05)")
    colossus.despawn(H)
    wait(60)
    say("STAGE done tick=%d fails=%d", tick, fails)
end

local co = coroutine.create(main)
mod.on_tick(function()
    tick = tick + 1
    if coroutine.status(co) ~= "suspended" then return end
    local ok, err = coroutine.resume(co)
    if not ok then say("STAGE failed: %s", tostring(err)) end
end)
