-- The cloth probe, headless from a New Game on the field:
--   measure  every cloth chain the game steps (cloth.list), and Wander's mantle while he stands, runs and stops: one
--            strand's nodes, how far its tip trails behind the root along his travel and hangs below it;
--   tune     the mantle's gravity and stiffness written (cloth.tune): the hang changes; cloth.reset: the values and the
--            hang come back;
--   chain    a chain on Dormin's bones (cloth.chain): built, its tip settles under the motion's tip, lags when the body
--            is moved and settles back, hangs further with more gravity and less stiffness, its bones lie along it;
--            removed.
-- Test aids, all listed in the write-up: colossus.place_player (to the spot), colossus.sticks (the run),
-- colossus.place (the body moved sideways at once).
local tick = 0
local plan = json.load("plan.json") or {}

local function say(fmt, ...)
    log.info(string.format("[cloth-probe] " .. fmt, ...))
end
local function wait(n)
    for _ = 1, n do coroutine.yield() end
end
local function pl()
    local ok, x, y, z, yaw, hp, grip, mode = pcall(colossus.player)
    if not ok then return nil end
    return { x = x, y = y, z = z, yaw = yaw, mode = mode, hp = hp }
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

local fails = 0
local function check(label, ok, detail)
    if not ok then fails = fails + 1 end
    say("%s: %s%s", label, ok and "PASS" or "FAIL", detail and (" (" .. detail .. ")") or "")
end
local function sub(a, b) return { a[1] - b[1], a[2] - b[2], a[3] - b[3] } end
local function len(v) return math.sqrt(v[1] ^ 2 + v[2] ^ 2 + v[3] ^ 2) end
local function fmt3(v) return string.format("(%.3f, %.3f, %.3f)", v[1], v[2], v[3]) end
local KEYS = { "pull", "gravity", "damping", "stiffness", "wind" }
local function values(c)
    local t = {}
    for _, k in ipairs(KEYS) do t[#t + 1] = string.format("%s %.4g", k, c[k]) end
    return table.concat(t, ", ")
end

-- ---------------------------------------------------------------- the game's chains
local function listAll(label)
    local all = cloth.list()
    say("%s: %d chains", label, #all)
    for _, c in ipairs(all) do
        say("  object 0x%08x chain %d '%s' type %d %dx%d segment %.4f %s%s%s", c.object, c.chain, c.name, c.type,
            c.strands, c.nodes, c.segment, values(c), c.custom and " custom" or "", c.tuned and " tuned" or "")
    end
    return all
end
-- The mantle: a grid of an object with a custom simulation whose nodes hang at the player's back.
local function findMantle(all, p)
    local best, bestD
    for _, c in ipairs(all) do
        if c.type == 0 and c.custom and c.strands > 1 then
            local n = cloth.nodes(c.object, c.chain, 1)
            local d = len(sub(n[1], { p.x, p.y, p.z }))
            if not bestD or d < bestD then best, bestD = c, d end
        end
    end
    return best, bestD
end
-- Over every strand of a chain: the tip's offset from the root node, along dir (horizontal) and down.
local function hang(c, dir)
    local trail, drop, n = 0, 0, 0
    for s = 1, c.strands do
        local nd = cloth.nodes(c.object, c.chain, s)
        local d = sub(nd[#nd], nd[1])
        if dir then trail = trail - (d[1] * dir[1] + d[3] * dir[3]) end
        drop = drop - d[2]
        n = n + 1
    end
    return trail / n, drop / n
end

local function measureMantle(mantles, p0)
    local m = mantles[1]
    local nd = cloth.nodes(m.object, m.chain, math.max(1, m.strands // 2))
    local parts = {}
    for i, q in ipairs(nd) do parts[#parts + 1] = string.format("%d%s", i, fmt3(q)) end
    say("mantle chain %d middle strand standing: %s", m.chain, table.concat(parts, " "))
    -- standing
    local _, dropStand = hang(m)
    say("standing: mean drop of the tips below their root %.4f", dropStand)
    -- running: the stick held forward; the travel direction from the player's own motion
    local last = pl()
    local trails, drops, speeds = {}, {}, {}
    local runTicks = 150
    for i = 1, runTicks do
        colossus.sticks { ly = -1, ticks = 2 }
        coroutine.yield()
        local p = pl()
        local v = { p.x - last.x, 0, p.z - last.z }
        local sp = len(v)
        if i % 10 == 0 and sp > 1e-3 then
            local dir = { v[1] / sp, 0, v[3] / sp }
            local tr, dr = 0, 0
            for _, mm in ipairs(mantles) do
                local a, b = hang(mm, dir)
                tr, dr = tr + a / #mantles, dr + b / #mantles
            end
            trails[#trails + 1], drops[#drops + 1], speeds[#speeds + 1] = tr, dr, sp
            say("running t=%d speed %.3f/tick mode %s: tips trail %.4f behind the root, drop %.4f", i, sp, p.mode, tr,
                dr)
            if i == 100 then
                local q = cloth.nodes(m.object, m.chain, math.max(1, m.strands // 2))
                local pp = {}
                for k, x in ipairs(q) do pp[#pp + 1] = string.format("%d%s", k, fmt3(x)) end
                say("mantle chain %d middle strand running: %s", m.chain, table.concat(pp, " "))
            end
        end
        last = p
    end
    local function mean(t)
        local s = 0
        for _, x in ipairs(t) do s = s + x end
        return #t > 0 and s / #t or 0
    end
    local runTrail, runDrop = mean(trails), mean(drops)
    -- stopped
    wait(120)
    local _, dropAfter = hang(m)
    say("stopped 120 ticks: drop %.4f", dropAfter)
    check("mantle trails behind while running", #trails >= 5 and runTrail > 0.02,
        string.format("mean trail %.4f over %d samples, mean speed %.3f/tick", runTrail, #trails, mean(speeds)))
    check("mantle hangs again after stopping", math.abs(dropAfter - dropStand) < 0.25 * math.abs(dropStand) + 0.02,
        string.format("drop standing %.4f, running %.4f, stopped %.4f", dropStand, runDrop, dropAfter))
end

local function tuneMantle(mantles)
    local function meanDrop()
        local s, n = 0, 0
        for _ = 1, 30 do
            coroutine.yield()
            for _, m in ipairs(mantles) do
                local _, d = hang(m)
                s, n = s + d, n + 1
            end
        end
        return s / n
    end
    wait(60)
    local base = meanDrop()
    local orig = {}
    for i, m in ipairs(mantles) do orig[i] = m end
    for _, m in ipairs(mantles) do cloth.tune(m.object, m.chain, { gravity = 0, stiffness = m.stiffness * 4 }) end
    wait(90)
    local light = meanDrop()
    for _, m in ipairs(mantles) do cloth.tune(m.object, m.chain, { gravity = m.gravity * 4 }) end
    wait(90)
    local heavy = meanDrop()
    local tunedSeen = 0
    for _, c in ipairs(cloth.list()) do
        for _, m in ipairs(mantles) do
            if c.object == m.object and c.chain == m.chain and c.tuned and c.gravity == m.gravity * 4 then
                tunedSeen = tunedSeen + 1
            end
        end
    end
    say("mantle drop: as the game has it %.4f, gravity 0 and stiffness x4 %.4f, gravity x4 %.4f", base, light, heavy)
    check("tuned values read back", tunedSeen == #mantles, string.format("%d of %d", tunedSeen, #mantles))
    check("a tuned mantle hangs differently", math.abs(light - base) > 0.01 and heavy > light,
        string.format("%.4f / %.4f / %.4f", base, light, heavy))
    local n = cloth.reset()
    wait(120)
    local back = meanDrop()
    local same = 0
    for _, c in ipairs(cloth.list()) do
        for _, m in ipairs(orig) do
            if c.object == m.object and c.chain == m.chain and not c.tuned then
                local eq = true
                for _, k in ipairs(KEYS) do eq = eq and c[k] == m[k] end
                same = same + (eq and 1 or 0)
            end
        end
    end
    check("cloth.reset restores every value", n == #mantles and same == #mantles,
        string.format("reset %d, %d of %d read back as the game's", n, same, #mantles))
    check("the mantle hangs as before after the reset", math.abs(back - base) < 0.2 * math.abs(base) + 0.02,
        string.format("before %.4f, after %.4f", base, back))
end

-- ---------------------------------------------------------------- a mod chain on Dormin
local function longestRun(par)
    local kids = {}
    for i, p in ipairs(par) do
        local node = i - 1
        if p >= 0 then
            kids[p] = kids[p] or {}
            table.insert(kids[p], node)
        end
    end
    local best
    for i, _ in ipairs(par) do
        local leaf = i - 1
        if not kids[leaf] then
            -- walk up while each parent has one child
            local run = { leaf }
            local cur = leaf
            while par[cur + 1] >= 0 and #(kids[par[cur + 1]] or {}) == 1 do
                cur = par[cur + 1]
                table.insert(run, 1, cur)
            end
            if not best or #run > #best then best = run end
        end
    end
    return best
end

local function chainProbe()
    local cx, cz = plan.colossus[1], plan.colossus[2]
    local H, err = colossus.spawn { stage = 221, object = "DORMIN_P", x = cx, z = cz, scale = plan.scale or 3,
        points = 2 }
    assert(H, err)
    while true do
        local st, why = colossus.state(H)
        if st == "ready" then break end
        assert(st ~= "failed", "spawn failed: " .. tostring(why))
        coroutine.yield()
    end
    wait(60)
    local par = cloth.skeleton(H)
    local parts = {}
    for i, p in ipairs(par) do parts[#parts + 1] = string.format("%d<%d", i - 1, p) end
    say("Dormin's skeleton, %d nodes (node<parent): %s", #par, table.concat(parts, " "))
    local from, to = plan.chain_from, plan.chain_to
    if from < 0 or to < 0 then
        local run = longestRun(par)
        say("longest single-child run: %s", table.concat(run, " "))
        -- leave the run's last node as the tip's child when it can, so the chain has a real tip
        local n = #run
        from, to = run[1], run[n >= 3 and n - 1 or n]
    end
    local id, why = cloth.chain { colossus = H, from = from, to = to }
    check("cloth.chain", id ~= nil, id and ("id " .. id .. ", nodes " .. from .. " to " .. to) or why)
    if not id then return H end
    check("cloth.chains lists it", (cloth.chains(H) or {})[1] == id)
    local bad = cloth.chain { colossus = H, from = to, to = from }
    check("a chain against the parents is refused", bad == nil)
    wait(5)
    local s = cloth.chain_state(id)
    check("built on the first pose", s.built and s.steps > 0, string.format("steps %d, %d nodes, %d joints", s.steps,
        #s.nodes, #s.joints))
    say("defaults: %s; dt %.5f, rate %.3f", values(s), s.dt, s.rate)
    local function dump(label)
        local q = cloth.chain_state(id)
        local pp = {}
        for k, x in ipairs(q.nodes) do pp[#pp + 1] = string.format("%d%s", k, fmt3(x)) end
        say("%s: target %s, nodes %s", label, fmt3(q.target), table.concat(pp, " "))
    end
    for i = 1, 6 do
        dump("step " .. cloth.chain_state(id).steps)
        coroutine.yield()
    end

    -- The tip's offset from the motion's tip (the pull point), averaged over n ticks: its vector, length and drop.
    local function settled(n)
        local v, off, sag = { 0, 0, 0 }, 0, 0
        for _ = 1, n do
            coroutine.yield()
            local st = cloth.chain_state(id)
            local d = sub(st.nodes[#st.nodes], st.target)
            for k = 1, 3 do v[k] = v[k] + d[k] / n end
            off = off + len(d) / n
            sag = sag - d[2] / n
        end
        return off, sag, v
    end
    wait(120)
    dump("settled")
    local off0, sag0, v0 = settled(60)
    say("settled (defaults): tip %.4f from the motion's tip, %.4f below it", off0, sag0)
    local st = cloth.chain_state(id)
    local gap = len(sub(st.joints[#st.joints], st.nodes[#st.nodes]))
    local reach = len(sub(st.nodes[#st.nodes], st.nodes[1]))
    check("the bones lie along the nodes", gap < 0.15 * reach + 0.05,
        string.format("bone tip %.4f from the last node, chain reach %.4f", gap, reach))
    check("the root node sits on the first bone's joint", len(sub(st.nodes[1], st.joints[1])) < 1e-3,
        fmt3(sub(st.nodes[1], st.joints[1])))

    -- The rest of the tests run the chain stiff enough to hold its line: the mantle's pull and damping, stiffness 2.
    cloth.chain_set(id, { pull = 0.2, damping = 0.25, stiffness = 2, gravity = 1, wind = 0 })
    wait(150)
    local _, _, v0 = settled(60)
    -- lag: the body moved sideways at once by a share of the chain's reach; the lag is how far the tip's offset from
    -- the motion's tip moves off its settled value. Returns the peak, the mean over the first 60 ticks, the last.
    local move = plan.move * reach
    -- Also the settle: the first tick from which the lag stays under a quarter of its peak to the window's end, the
    -- first under half of it, and the largest after tick 200.
    local function lagTest(label, dx, ticks)
        local rx, _, rz = colossus.position(H)
        colossus.place(H, { x = rx + dx, z = rz })
        local peak, peakAt, sum, trace, lags = 0, 0, 0, {}, {}
        for i = 1, ticks do
            coroutine.yield()
            local q = cloth.chain_state(id)
            local d = len(sub(sub(q.nodes[#q.nodes], q.target), v0))
            lags[i] = d
            if d > peak then peak, peakAt = d, i end
            if i <= 60 then sum = sum + d / 60 end
            if (i <= 200 and i % 10 == 0) or i % 50 == 0 or i <= 6 then
                trace[#trace + 1] = string.format("%d:%.3f", i, d)
            end
        end
        local settle, half, after, afterAt, low = nil, nil, 0, 0, math.huge
        for i = ticks, 1, -1 do
            if lags[i] >= 0.25 * peak then break end
            settle = i
        end
        for i = 1, ticks do
            if not half and lags[i] < 0.5 * peak then half = i end
            if i > 200 then
                if lags[i] > after then after, afterAt = lags[i], i end
                low = math.min(low, lags[i])
            end
        end
        local _, _, vb = settled(60)
        local back = len(sub(vb, v0))
        say("%s: moved %.2f, the tip's lag %s; peak %.4f at tick %d, mean over 60 ticks %.4f, under a quarter of the " ..
            "peak from tick %s, under half from tick %s, every tick after tick 200: largest %.4f (tick %d), smallest %.4f; " ..
            "after %d ticks %.4f", label, dx, table.concat(trace, " "), peak, peakAt, sum, tostring(settle),
            tostring(half), after, afterAt, low, ticks + 60, back)
        return peak, sum, back, settle, half, after
    end
    local peakA, meanA, backA, settleA = lagTest("stiffness 2", move, 180)
    check("the chain lags the move", peakA > 0.2 * move, string.format("peak lag %.4f for a move of %.4f", peakA, move))
    check("and settles back", backA < 0.25 * peakA, string.format("lag %.4f after 240 ticks", backA))
    cloth.chain_set(id, { stiffness = 0.5 })
    wait(150)
    _, _, v0 = settled(60)
    local window = plan.settle_window or 1500
    local peakB, meanB, _, settleB, halfB, afterB = lagTest("stiffness 0.5", -move, window)
    check("less stiffness lags longer", meanB > meanA,
        string.format("mean lag over 60 ticks %.4f at stiffness 0.5, %.4f at 2", meanB, meanA))
    -- Measured: at stiffness 0.5 the first swing falls under half the peak
    -- by tick 200, then the tip keeps swinging about its settled place, never staying under a quarter of the peak.
    check("and its first swing dies down, then it swings about its place", halfB ~= nil and halfB <= 200 and
        afterB < 0.65 * peakB,
        string.format("under half the peak from tick %s, the largest after tick 200 %.4f of a peak %.4f (stiffness 2: " ..
            "under a quarter from tick %s; 0.5: %s)", tostring(halfB), afterB, peakB, tostring(settleA),
            tostring(settleB)))

    -- gravity, at stiffness 0.5
    local function try(label, vals)
        cloth.chain_set(id, vals)
        wait(150)
        local o, g = settled(60)
        local q = cloth.chain_state(id)
        say("%s (%s): tip %.4f from the motion's tip, %.4f below it", label, values(q), o, g)
        return g
    end
    local g0 = try("gravity 0", { gravity = 0 })
    local g1 = try("gravity 1", { gravity = 1 })
    local g10 = try("gravity 10", { gravity = 10 })
    check("more gravity hangs lower", g0 < g1 and g1 < g10, string.format("%.4f < %.4f < %.4f", g0, g1, g10))

    check("cloth.remove", cloth.remove(id) == true and #cloth.chains(H) == 0)
    return H
end

local function main()
    local p0
    repeat
        steadyPlay(120)
        p0 = pl()
    until ((p0.x + 300) ^ 2 + (p0.z + 278) ^ 2) < 400 ^ 2
    say("STAGE in-play tick=%d", tick)
    local sx, sz = plan.spot[1], plan.spot[2]
    local gy = goTo(sx, sz, 3600)
    assert(gy, "no ground at the spot")
    steadyPlay(60)
    local lo, hi = gy, gy
    for _, dd in ipairs({ { 6, 0 }, { -6, 0 }, { 0, 6 }, { 0, -6 }, { 0, 30 }, { 0, 50 } }) do
        local y = colossus.terrain(0, sx + dd[1], sz + dd[2]) or gy
        lo, hi = math.min(lo, y), math.max(hi, y)
    end
    say("STAGE field tick=%d ground %.3f (around and ahead: %.3f..%.3f)", tick, gy, lo, hi)

    local all = listAll("chains the game steps")
    check("cloth.list sees chains", #all > 0, #all .. " chains")
    local p = pl()
    local m, md = findMantle(all, p)
    check("the mantle found", m ~= nil, m and string.format("object 0x%08x, root %.3f from the player", m.object, md))
    if m then
        local mantles = {}
        for _, c in ipairs(all) do
            if c.object == m.object and c.type == 0 then mantles[#mantles + 1] = c end
        end
        say("mantle: %d grids on object 0x%08x", #mantles, m.object)
        measureMantle(mantles, p)
        goTo(sx, sz, 600)
        steadyPlay(30)
        tuneMantle(mantles)
    end

    local H = chainProbe()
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
