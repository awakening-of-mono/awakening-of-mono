-- The cloth fight probe: with the boss jump (--boss N --warp-after 3400,
-- AOM_BOSS_SKIP_INTRO=300) it waits until the player is in play away from the shrine, then lists every chain
-- cloth.list reports every 15 ticks for 1800 ticks, and logs each one once with its values and where its first
-- node is against the player. The colossus's presence: the game's boss group (gcGlobalVar bossGroup) holds an object,
-- its root place against the player, the life bar, and whether cloth.list steps that object. Every tick it also
-- reads the colossus's constrained chains' contacts (cloth.contacts: each node against each cylinder of the game's own
-- robe constraint in the same step, before it, after its push alone and after it) and tallies them. No test aid.
local tick = 0

local function say(fmt, ...)
    log.info(string.format("[cloth-fight] " .. fmt, ...))
end
local function pl()
    local ok, x, y, z, yaw, hp, grip, mode = pcall(colossus.player)
    if not ok then return nil end
    return { x = x, y = y, z = z, mode = mode, hp = hp }
end
local function u32(name) return mem.read_u32(mem.cell_info(name).address) end
local function playing()
    local p = pl()
    return p and u32("vschedGameTimeExec") == 1 and u32("__gameMode") & 1 == 0 and p.hp > 0, p
end

local function addr(v)
    if type(v) == "number" then return v end
    if v == nil then return 0 end
    return struct.address(v)
end
-- The boss group's first object and its root place (layout +0x134), or nil.
local function boss()
    local ok, members = pcall(objects.group, struct.address(cell.gcGlobalVar, "bossGroup"))
    local obj = ok and members[1] or 0
    if obj == 0 then return nil end
    local lc = addr(game.call.GetLayoutClass(obj))
    local p = lc ~= 0 and mem.read_u32(lc + 0x134) or 0
    if p == 0 then return { obj = obj, n = #members } end
    return { obj = obj, n = #members, x = mem.read_f32(p), y = mem.read_f32(p + 4), z = mem.read_f32(p + 8) }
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

local function main()
    -- in play, then away from the shrine (the boss jump), then in play there for 300 ticks
    local steady = 0
    while steady < 300 do
        local ok, p = playing()
        local away = p and ((p.x + 300) ^ 2 + (p.z + 278) ^ 2) > 300 ^ 2
        steady = (ok and away) and steady + 1 or 0
        coroutine.yield()
    end
    local p0 = pl()
    say("STAGE arena tick=%d player (%.2f, %.2f, %.2f)", tick, p0.x, p0.y, p0.z)
    local seen, order, objects = {}, {}, {}
    local bossSeen, bossMoved, bossStepped, first = 0, 0, false, nil
    local constrained, tallies, lastSteps, bossObj = {}, {}, {}, nil
    for i = 1, 1800 do
        coroutine.yield()
        if bossObj then
            for chain, name in pairs(constrained) do
                local ok, cs, steps = pcall(cloth.contacts, bossObj, chain)
                if ok and steps > 0 and steps ~= lastSteps[chain] then
                    lastSteps[chain] = steps
                    tallies[chain] = tallies[chain] or newTally()
                    tally(cs, tallies[chain])
                end
            end
        end
        if i % 15 == 0 then
            local p = pl()
            local b = boss()
            if b and b.x then
                bossSeen = bossSeen + 1
                first = first or b
                if math.abs(b.x - first.x) + math.abs(b.z - first.z) > 0.5 then bossMoved = bossMoved + 1 end
                if i % 300 == 0 then
                    say("tick %d: boss group %d object(s), 0x%08x at (%.2f, %.2f, %.2f), %.2f from the player, life bar %.3f",
                        i, b.n, b.obj, b.x, b.y, b.z, math.sqrt((b.x - p.x) ^ 2 + (b.z - p.z) ^ 2), cell.bossLifebarRatio)
                end
            elseif i % 300 == 0 then
                say("tick %d: the boss group holds no object", i)
            end
            for _, c in ipairs(cloth.list()) do
                local key = string.format("%08x/%d", c.object, c.chain)
                if not objects[c.object] then
                    objects[c.object] = true
                end
                if b and c.object == b.obj then
                    bossStepped = true
                    if c.custom then
                        bossObj = c.object
                        constrained[c.chain] = c.name
                    end
                end
                if not seen[key] then
                    local nd = cloth.nodes(c.object, c.chain, 1)
                    local n1 = nd[1] or { 0, 0, 0 }
                    local d = math.sqrt((n1[1] - p.x) ^ 2 + (n1[2] - p.y) ^ 2 + (n1[3] - p.z) ^ 2)
                    seen[key] = true
                    order[#order + 1] = key
                    say("tick %d: object 0x%08x chain %d '%s' type %d %dx%d segment %.4f pull %.4g gravity %.4g " ..
                        "damping %.4g stiffness %.4g wind %.4g%s; node 1 at (%.2f, %.2f, %.2f), %.2f from the player",
                        i, c.object, c.chain, c.name, c.type, c.strands, c.nodes, c.segment, c.pull, c.gravity,
                        c.damping, c.stiffness, c.wind, c.custom and " custom" or "", n1[1], n1[2], n1[3], d)
                end
            end
        end
    end
    local no = 0
    for _ in pairs(objects) do no = no + 1 end
    say("colossus: the boss group held a placed object on %d of 120 samples, moved off its first place on %d; " ..
        "cloth.list stepped it: %s", bossSeen, bossMoved, tostring(bossStepped))
    local all = newTally()
    for chain, t in pairs(tallies) do
        say("contacts: object 0x%08x chain %d '%s': %s", bossObj, chain, constrained[chain], tallyText(t))
        for _, k in ipairs({ "steps", "inBefore", "pushedOut", "inAfter", "pulledBack" }) do all[k] = all[k] + t[k] end
        for _, k in ipairs({ "deepBefore", "deepPushed", "deepAfter" }) do all[k] = math.max(all[k], t[k]) end
        for k in pairs(t.nodes) do all.nodes[chain .. ":" .. k] = true end
        if t.deepAfter >= all.deepAfter then all.example = t.example end
    end
    say("contacts, the colossus's constrained chains together: %s", tallyText(all))
    say("STAGE done tick=%d chains=%d objects=%d", tick, #order, no)
end

local co = coroutine.create(main)
mod.on_tick(function()
    tick = tick + 1
    if coroutine.status(co) ~= "suspended" then return end
    local ok, err = coroutine.resume(co)
    if not ok then say("STAGE failed: %s", tostring(err)) end
end)
