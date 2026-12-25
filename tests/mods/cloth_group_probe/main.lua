-- The cloth group probe, headless from a New Game on the field, with
-- dip_fox imported by make_group.py (its map's "chains": the tail's first four bones, one collider):
--   group     the spawned DIPFOX_P holds the group's chain with no cloth.chain call: listed at once, built, stepped,
--             with the import's values and collider; a mod cannot remove it; it lags a move of the body;
--   wind      the wind the chain's steps read (the body's own record, or a still one) and its share's effect; a mod's
--             own air (cloth.chain_set air) pushes the chain along it, and air = false gives the body's wind back;
--   collider  the colossus held in one pose (its motion at rate 0); a second chain (cloth.chain), taut then slack,
--             settles free; a capsule between two other skeleton nodes is put through its middle node; the same chain
--             with that capsule as a collider: each step's contacts (cloth.chain_state) show every node inside the
--             cylinder before the step out at its radius after the step's push, and which ones the rest-length pull
--             drew back inside; also swung by a move of the body.
-- Test aids, all listed in the write-up: colossus.place_player (to the spot), colossus.place (the body moved sideways
-- at once).
local tick = 0
local groupContacts, groupTally, groupLast
local plan = json.load("plan.json") or {}
local chainCalls = 0

local function say(fmt, ...)
    log.info(string.format("[cloth-group] " .. fmt, ...))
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
local function add(a, b) return { a[1] + b[1], a[2] + b[2], a[3] + b[3] } end
local function mul(a, k) return { a[1] * k, a[2] * k, a[3] * k } end
local function dot(a, b) return a[1] * b[1] + a[2] * b[2] + a[3] * b[3] end
local function len(v) return math.sqrt(dot(v, v)) end
local function fmt3(v) return string.format("(%.3f, %.3f, %.3f)", v[1], v[2], v[3]) end
local function node(h, i)
    local x, y, z = colossus.node(h, i)
    return { x, y, z }
end
local function values(c)
    return string.format("pull %.4g, gravity %.4g, damping %.4g, stiffness %.4g, wind %.4g", c.pull, c.gravity,
        c.damping, c.stiffness, c.wind)
end
local function chainNodes(id)
    local st = cloth.chain_state(id)
    local pp = {}
    for k, x in ipairs(st.nodes) do pp[#pp + 1] = string.format("%d%s", k, fmt3(x)) end
    return table.concat(pp, " ")
end
-- The tip's offset from the motion's tip, averaged over n ticks.
local function settled(id, n)
    local v = { 0, 0, 0 }
    for _ = 1, n do
        coroutine.yield()
        local st = cloth.chain_state(id)
        v = add(v, mul(sub(st.nodes[#st.nodes], st.target), 1 / n))
    end
    return v
end

-- ---------------------------------------------------------------- the group's chain
local function groupChain(H)
    local ids = cloth.chains(H)
    check("the group's chain is on the colossus at spawn", #ids == 1,
        string.format("%d chains, cloth.chain calls so far %d", #ids, chainCalls))
    local id = ids[1]
    if not id then return nil end
    wait(5)
    local s = cloth.chain_state(id)
    check("built and stepped", s.built and s.steps > 0, string.format("steps %d, %d nodes, %d joints", s.steps,
        #s.nodes, #s.joints))
    say("group chain %d: %s; colliders %d; dt %.5f", id, values(s), s.colliders, s.dt)
    check("the import's values and collider", #s.nodes == 5 and #s.joints == 5 and s.stiffness == 0.5 and
        s.gravity == 2 and s.colliders == 1,
        string.format("%d nodes, %d bones, stiffness %.3g, gravity %.3g, %d collider", #s.nodes, #s.joints - 1,
            s.stiffness, s.gravity, s.colliders))
    local ok, why = pcall(cloth.remove, id)
    check("a mod cannot remove the group's chain", not ok, tostring(why))
    local s0 = cloth.chain_state(id).steps
    wait(60)
    local s1 = cloth.chain_state(id).steps
    check("stepped every pose", s1 - s0 >= 50, string.format("%d steps in 60 ticks", s1 - s0))
    groupContacts = id
    say("group chain nodes: %s", chainNodes(id))
    local st = cloth.chain_state(id)
    check("the root node sits on the first bone's joint", len(sub(st.nodes[1], st.joints[1])) < 1e-3,
        fmt3(sub(st.nodes[1], st.joints[1])))
    local reach = len(sub(st.nodes[#st.nodes], st.nodes[1]))
    local gap = len(sub(st.joints[#st.joints], st.nodes[#st.nodes]))
    check("the bones lie along the nodes", gap < 0.15 * reach + 0.05,
        string.format("bone tip %.4f from the last node, reach %.4f", gap, reach))
    -- it lags a move of the body
    wait(60)
    local v0 = settled(id, 30)
    local rx, _, rz = colossus.position(H)
    local dx = (plan.move or 0.3) * reach
    colossus.place(H, { x = rx + dx, z = rz })
    local peak, peakAt, trace = 0, 0, {}
    for i = 1, 120 do
        coroutine.yield()
        local q = cloth.chain_state(id)
        local d = len(sub(sub(q.nodes[#q.nodes], q.target), v0))
        if d > peak then peak, peakAt = d, i end
        if i <= 6 or i % 20 == 0 then trace[#trace + 1] = string.format("%d:%.3f", i, d) end
    end
    say("group chain moved %.2f: the tip's lag %s", dx, table.concat(trace, " "))
    check("the group's chain lags a move of the body", peak > 0.2 * dx,
        string.format("peak %.4f at tick %d for a move of %.4f", peak, peakAt, dx))
    colossus.place(H, { x = rx, z = rz })
    wait(120)
    return id, reach
end

-- ---------------------------------------------------------------- wind
local function windTest(H, id, reach)
    -- the wind the steps read, over 120 ticks
    local own, wmax, gmax, wsum = 0, 0, 0, { 0, 0, 0 }
    for _ = 1, 120 do
        coroutine.yield()
        local s = cloth.chain_state(id)
        own = own + (s.own_wind and 1 or 0)
        wmax = math.max(wmax, len(s.wind_now))
        gmax = math.max(gmax, s.gust)
        wsum = add(wsum, mul(s.wind_now, 1 / 120))
    end
    say("wind read: own record on %d of 120 steps, mean %s, largest %.4f, gust speed up to %.4f", own, fmt3(wsum), wmax,
        gmax)
    -- its share: the settled tip at wind 0 and at wind 10
    local function at(vals)
        cloth.chain_set(id, vals)
        wait(150)
        return settled(id, 60)
    end
    local w0 = at({ wind = 0 })
    local w10 = at({ wind = 10 })
    local shift = len(sub(w10, w0))
    say("the body's wind: tip offset %s at wind 0, %s at wind 10 (moved %.4f, reach %.4f)", fmt3(w0), fmt3(w10), shift,
        reach)
    check("the wind read is reported", own == 0 or own == 120, string.format("own record %d of 120", own))
    -- a mod's own air, along +x and -x, at the chain's wind share 1
    local a = plan.air or 0.5
    local px = at({ wind = 1, air = { a, 0, 0 } })
    local s = cloth.chain_state(id)
    check("air is reported", s.air ~= nil and s.air[1] == a and not s.own_wind and math.abs(s.wind_now[1] - a) < 1e-6,
        s.air and string.format("air %s, wind read %s, gust %.4f", fmt3(s.air), fmt3(s.wind_now), s.gust) or "no air")
    local nx = at({ air = { -a, 0, 0 } })
    local back = at({ air = false })
    local s2 = cloth.chain_state(id)
    say("air %.2f along x: tip offset %s at +x, %s at -x, %s with the body's wind again", a, fmt3(px), fmt3(nx),
        fmt3(back))
    check("a mod's air pushes the chain along it", px[1] - nx[1] > 0.05 * reach,
        string.format("tip x %.4f at +x, %.4f at -x, reach %.4f", px[1], nx[1], reach))
    check("air = false gives the body's wind back", s2.air == nil and s2.own_wind == (own == 120),
        string.format("own %s", tostring(s2.own_wind)))
    cloth.chain_set(id, { wind = 0.2 })
end

-- ---------------------------------------------------------------- a collider
local function longestRun(par, skip)
    local kids = {}
    for i, p in ipairs(par) do
        if p >= 0 then
            kids[p] = kids[p] or {}
            table.insert(kids[p], i - 1)
        end
    end
    local best
    for i, _ in ipairs(par) do
        local leaf = i - 1
        if not kids[leaf] and not skip[leaf] then
            local run = { leaf }
            local cur = leaf
            while par[cur + 1] >= 0 and #(kids[par[cur + 1]] or {}) == 1 and not skip[par[cur + 1]] do
                cur = par[cur + 1]
                table.insert(run, 1, cur)
            end
            if not best or #run > #best then best = run end
        end
    end
    return best
end
-- A node's place against the capsule from A to B with radius r, lengthened by r past both ends (as the host builds
-- it): its axial place from A and its distance from the axis; inside when within the length and closer than r.
local function against(p, A, B, r)
    local ab = sub(B, A)
    local l = len(ab)
    local z = mul(ab, 1 / l)
    local d = sub(p, A)
    local t = dot(d, z)
    local radial = len(sub(d, mul(z, t)))
    return t, radial, t > -r and t < l + r and radial < r
end

-- The contacts of steps, judged as the game's constraint judges a node: within the cylinder's length and closer to its
-- axis than its radius. A node the push left at the radius can read inside by rounding only, hence the tolerance.
local TOL = 1e-4
local function within(along, c) return along > 0 and along < c.length end
local function newTally()
    return { steps = 0, inBefore = 0, pushedOut = 0, deepBefore = 0, deepPushed = 0, inAfter = 0, deepAfter = 0,
        pulledBack = 0, nodes = {} }
end
local function tally(cs, t)
    t.steps = t.steps + 1
    for _, c in ipairs(cs) do
        if within(c.along, c) and c.before < c.radius * (1 - TOL) then
            t.inBefore = t.inBefore + 1
            t.deepBefore = math.max(t.deepBefore, c.radius - c.before)
            t.nodes[string.format("%d/%d", c.strand, c.node)] = true
            if c.pushed >= c.radius * (1 - TOL) then
                t.pushedOut = t.pushedOut + 1
            else
                t.deepPushed = math.max(t.deepPushed, c.radius - c.pushed)
            end
        end
        if within(c.along_after, c) and c.after < c.radius * (1 - TOL) then
            t.inAfter = t.inAfter + 1
            if c.radius - c.after > t.deepAfter then
                t.deepAfter = c.radius - c.after
                t.example = string.format("deepest: strand %d node %d collider %d, %.4f from the axis before, %.4f " ..
                    "pushed, %.4f after (radius %.4f; along %.3f, then %.3f, of %.3f)", c.strand, c.node, c.collider,
                    c.before, c.pushed, c.after, c.radius, c.along, c.along_after, c.length)
            end
            if c.pushed >= c.radius * (1 - TOL) then t.pulledBack = t.pulledBack + 1 end
        end
    end
end
local function tallyText(t)
    local n = 0
    for _ in pairs(t.nodes) do n = n + 1 end
    return string.format("%d steps: %d node-collider pairs inside before the step (%d nodes, deepest %.4f), %d of " ..
        "them out at the radius after the push (deepest left %.4f); %d inside after the step (deepest %.4f), %d of " ..
        "them pushed out and drawn back by the rest-length pull%s", t.steps, t.inBefore, n, t.deepBefore, t.pushedOut,
        t.deepPushed, t.inAfter, t.deepAfter, t.pulledBack, t.example and ("; " .. t.example) or "")
end

groupTally, groupLast = newTally(), -1

local function colliderTest(H)
    groupContacts = nil
    local par = cloth.skeleton(H)
    local skip = {}
    for i = 0, #par - 1 do
        -- the group chain's bones and everything below them
        local k = i
        while k >= 0 do
            if k >= plan.group_bones[1] and k <= plan.group_bones[2] then skip[i] = true end
            k = par[k + 1]
        end
    end
    local run = longestRun(par, skip)
    say("free run: %s", table.concat(run, " "))
    local from, to = run[1], run[#run >= 3 and #run - 1 or #run]
    local inRun = {}
    for _, b in ipairs(run) do inRun[b] = true end
    -- the colossus held in one pose: its motion at rate 0
    local motion, frame = colossus.motion_state(H)
    local held, whyNot = pcall(colossus.motion, H, motion, { rate = 0 })
    if not held then say("hold: %s", tostring(whyNot)) end
    wait(90)
    local at0 = {}
    for i = 0, #par - 1 do at0[i] = node(H, i) end
    wait(60)
    local moved, movedAt = 0, -1
    for i = 0, #par - 1 do
        local d = len(sub(node(H, i), at0[i]))
        if not skip[i] and not inRun[i] and d > moved then moved, movedAt = d, i end
    end
    check("the colossus held in one pose", moved < 0.01, string.format("'%s' at frame %.2f, rate 0: the most a node " ..
        "off the chains moved over 60 ticks %.5f (node %d)", motion, frame, moved, movedAt))
    local at = {}
    for i = 0, #par - 1 do at[i] = node(H, i) end

    local function trial(label, V)
        local function make(cols)
            local d = { colossus = H, from = from, to = to, nodes = 6, colliders = cols }
            for k, v in pairs(V) do d[k] = v end
            chainCalls = chainCalls + 1
            return cloth.chain(d)
        end
        local id, why = make(nil)
        if not id then
            check(label .. ": a chain", false, why)
            return
        end
        wait(150)
        local free = cloth.chain_state(id).nodes
        say("%s: free nodes %s", label, chainNodes(id))
        local seg = len(sub(free[2], free[1]))
        local along = sub(free[#free], free[1])
        along = mul(along, 1 / len(along))
        -- The capsule: the pair of held nodes whose axis crosses the chain closest to one of its nodes from the third
        -- on, within the pair's length, the root kept outside. Failing that (a limb hanging clear of the body), the
        -- pair and radius that take one of those nodes inside with the least radius, the root outside if any pair
        -- allows it: the push is what is measured, and a root inside only means its neighbours start inside.
        local best, least
        for a = 0, #par - 1 do
            if not inRun[a] and not skip[a] then
                for b = a + 1, #par - 1 do
                    if not inRun[b] and not skip[b] then
                        local A, B = at[a], at[b]
                        local l = len(sub(B, A))
                        if l > 0.25 * seg then
                            for k = 3, #free do
                                local t, d = against(free[k], A, B, 0)
                                local across = math.abs(dot(sub(B, A), along)) / l < 0.9
                                local r = d + 0.5 * seg
                                local _, _, rootIn = against(free[1], A, B, r + 0.25 * seg)
                                if across and t > 0.1 * l and t < 0.9 * l and d < seg and not rootIn and
                                    (not best or d < best.d) then
                                    best = { a = a, b = b, d = d, r = r, l = l, k = k }
                                end
                                local need = math.max(d, -t, t - l) + 0.5 * seg
                                local _, _, rIn = against(free[1], A, B, need)
                                if not least or (least.rootIn and not rIn) or
                                    (least.rootIn == rIn and need < least.r) then
                                    least = { a = a, b = b, d = d, r = need, l = l, k = k, rootIn = rIn }
                                end
                            end
                        end
                    end
                end
            end
        end
        if not best then
            best = least
            say("%s: no axis crosses the chain; the least capsule taking chain node %d in: nodes %d-%d, radius %.4f, " ..
                "the root %s", label, best.k, best.a, best.b, best.r, best.rootIn and "inside" or "outside")
        end
        local freeDeep, freeAt = 0, 0
        for k = 2, #free do
            local _, radial, inside = against(free[k], at[best.a], at[best.b], best.r)
            if inside and best.r - radial > freeDeep then freeDeep, freeAt = best.r - radial, k end
        end
        say("%s: capsule nodes %d-%d, length %.3f, chain node %d %.4f from its axis, radius %.4f (segment %.4f); " ..
            "free, node %d lies %.4f inside it", label, best.a, best.b, best.l, best.k, best.d, best.r, seg, freeAt,
            freeDeep)
        cloth.remove(id)
        local scale = plan.scale or 3
        id, why = make({ { from = best.a, to = best.b, radius = best.r / scale } })
        if not id then
            check(label .. ": the chain with the collider", false, why)
            return
        end
        coroutine.yield()
        coroutine.yield()
        local cap0 = cloth.chain_state(id).capsules[1]
        local t, capMoved, lastSteps = newTally(), 0, -1
        for _ = 1, 270 do
            coroutine.yield()
            local q = cloth.chain_state(id)
            if q.steps ~= lastSteps then
                lastSteps = q.steps
                tally(q.contacts, t)
            end
            local c = q.capsules[1]
            capMoved = math.max(capMoved, len(sub(c.from, cap0.from)), len(sub(c.to, cap0.to)))
        end
        say("%s, with the collider: %s", label, chainNodes(id))
        say("%s: %s", label, tallyText(t))
        check(label .. ": the capsule held still", capMoved < 0.01,
            string.format("its ends moved %.5f over 270 ticks", capMoved))
        check(label .. ": every node inside before a step is out at the radius after its push",
            t.inBefore > 0 and t.pushedOut == t.inBefore, string.format("%d of %d", t.pushedOut, t.inBefore))
        -- swung: the body moved sideways at once, the nodes lag into the capsule's way
        local rx, _, rz = colossus.position(H)
        colossus.place(H, { x = rx + (plan.move or 0.3) * len(sub(free[#free], free[1])), z = rz })
        local w = newTally()
        lastSteps = -1
        for _ = 1, 120 do
            coroutine.yield()
            local q = cloth.chain_state(id)
            if q.steps ~= lastSteps then
                lastSteps = q.steps
                tally(q.contacts, w)
            end
        end
        say("%s, swung: %s", label, tallyText(w))
        check(label .. ", swung: every node inside before a step is out at the radius after its push",
            w.pushedOut == w.inBefore, string.format("%d of %d", w.pushedOut, w.inBefore))
        colossus.place(H, { x = rx, z = rz })
        cloth.remove(id)
        wait(60)
    end
    -- A taut chain (a strong pull toward its tip, grp1 and grp2's) has no spare length to go round a capsule across
    -- it; a slack one (stiffness 0 and pull 0, as the robes run) hangs from its root and can be pushed aside.
    trial("taut", { pull = 0.2, stiffness = 2, gravity = 1, damping = 0.25, wind = 0 })
    trial("slack", { pull = 0, stiffness = 0, gravity = 1, damping = 0.25, wind = 0 })
end

local function main()
    local p0
    repeat
        steadyPlay(120)
        p0 = pl()
    until ((p0.x + 300) ^ 2 + (p0.z + 278) ^ 2) < 400 ^ 2
    say("STAGE in-play tick=%d", tick)
    local gy = goTo(plan.spot[1], plan.spot[2], 3600)
    assert(gy, "no ground at the spot")
    steadyPlay(60)
    local H, err = colossus.spawn { group = "fox", object = "DIPFOX_P", x = plan.colossus[1], z = plan.colossus[2],
        scale = plan.scale or 3, points = 2, feet = { 4, 8, 17, 34 }, sole = 8.0, clearance = 0.4,
        texture_stages = { 217 } }
    assert(H, err)
    while true do
        local st, why = colossus.state(H)
        if st == "ready" then break end
        assert(st ~= "failed", "spawn failed: " .. tostring(why))
        coroutine.yield()
    end
    say("STAGE ready tick=%d", tick)
    local parts = plan.parts or { group = true, wind = true, collider = true }
    local id, reach = groupChain(H)
    if id then
        say("the group chain's collider (hips to spine), its contacts since its first steps: %s", tallyText(groupTally))
    end
    if id and parts.wind then windTest(H, id, reach) end
    if id and parts.collider then colliderTest(H) end
    colossus.despawn(H)
    wait(60)
    say("STAGE done tick=%d fails=%d", tick, fails)
end

local co = coroutine.create(main)
mod.on_tick(function()
    tick = tick + 1
    if groupContacts then
        local ok, q = pcall(cloth.chain_state, groupContacts)
        if ok and q.steps ~= groupLast then
            groupLast = q.steps
            tally(q.contacts, groupTally)
        end
    end
    if coroutine.status(co) ~= "suspended" then return end
    local ok, err = coroutine.resume(co)
    if not ok then say("STAGE failed: %s", tostring(err)) end
end)
