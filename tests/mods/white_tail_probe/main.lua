-- Headless test of white-tailed lizards and per-spawn models, from a New Game
-- at the shrine. Each stage logs "STAGE <name>".
-- In play, not the title's attract demo (whose player also stands in DEFAULT): the game clock runs, the demo bit is
-- clear.
local function inPlay()
    return mem.read_u32(mem.cell_info("vschedGameTimeExec").address) == 1 and
        mem.read_u32(mem.cell_info("__gameMode").address) & 1 == 0
end
local tick = 0

local function say(fmt, ...)
    log.info(string.format("[wt-probe] " .. fmt, ...))
end
local function stage(name)
    say("STAGE %s tick=%d", name, tick)
end
local function wait(n)
    for _ = 1, n do coroutine.yield() end
end
local function me()
    local x, y, z, yaw, hp, grip, mode = colossus.player()
    return { x = x, y = y, z = z, yaw = yaw, mode = mode, hp = hp, grip = grip }
end
local function dist(a, b)
    return math.sqrt((a.x - b.x) ^ 2 + (a.z - b.z) ^ 2)
end
local function find(pred)
    for _, c in ipairs(creatures.list()) do
        if pred(c) then return c end
    end
end
local function show(label, c)
    say("%s: obj %d %s (type %d) at %.2f %.2f %.2f area %d point %d spawn %s white_tail %s tail %s tail_cut %s model %s parked %s",
        label, c.obj, c.name, c.type, c.x, c.y, c.z, c.area, c.point, tostring(c.spawn), tostring(c.white_tail),
        tostring(c.tail), tostring(c.tail_cut), tostring(c.model), tostring(c.parked))
end
-- "out", "parked" (dropped, still loaded) or "unloaded".
local function fate(obj)
    local c = find(function(x) return x.obj == obj end)
    return not c and "unloaded" or (c.parked and "parked" or "out")
end
local function gauges(label)
    local v = player.get()
    local p = me()
    say("%s: grip %.3f of %.3f, life %.3f of %.3f", label, p.grip, v.grip_max, p.hp, v.hp_max)
    return { grip = p.grip, grip_max = v.grip_max, hp = p.hp, hp_max = v.hp_max }
end

-- Cut a lizard's tail, wait for it to land, eat it; the gauges before and after.
local function cutAndEat(label, c)
    creatures.cut_tail(c.obj)
    local eaten
    for i = 1, 60 do
        wait(15)
        local ok, err = pcall(creatures.eat_tail, c.obj)
        if ok then
            eaten = i * 15
            break
        elseif i == 60 then
            say("%s: eat refused: %s", label, tostring(err))
        end
    end
    return eaten
end
local function tailTest(label, c)
    local before = gauges(label .. " before")
    local eaten = cutAndEat(label, c)
    if not eaten then
        say("FAIL %s: the tail never landed in 900 ticks", label)
        return nil
    end
    wait(2)
    local after = gauges(label .. " after")
    local d = { grip_max = after.grip_max - before.grip_max, grip = after.grip - before.grip,
                hp_max = after.hp_max - before.hp_max }
    say("%s: tail eaten %d ticks after the cut: grip_max +%.3f grip +%.3f hp_max +%.3f", label, eaten, d.grip_max,
        d.grip, d.hp_max)
    return d
end

local function main()
    stage("start")
    local steady = 0
    while steady < 300 do
        local ok, p = pcall(me)
        local st = creatures.state()
        steady = (ok and p.mode == "DEFAULT" and p.hp > 0 and inPlay() and st.active and not st.locked and st.areas > 0)
            and steady + 1 or 0
        coroutine.yield()
    end
    stage("in-play")
    local p0 = me()
    say("player at %.2f %.2f %.2f yaw %.1f", p0.x, p0.y, p0.z, p0.yaw)
    for _, c in ipairs(creatures.list()) do show("out", c) end

    -- A. The control: the game's own white-tail (the shrine's ceiling lizard), its tail cut and eaten, then taken away
    -- and given back.
    local game = find(function(c) return c.white_tail and c.spawn == nil end)
    local dg
    if game then
        show("game white-tail", game)
        dg = tailTest("game tail", game)
        wait(60)
        local g = find(function(c) return c.area == game.area and c.point == game.point end)
        if g then
            show("game white-tail after its tail", g)
            creatures.remove(g.obj)
            local gone
            for i = 1, 300 do
                coroutine.yield()
                if fate(g.obj) ~= "out" then gone = i break end
            end
            say("game white-tail removed: %s after %s ticks", fate(g.obj), tostring(gone))
            say("restore undid %d", creatures.restore())
            local back
            for i = 1, 600 do
                coroutine.yield()
                local c = find(function(c) return c.area == g.area and c.point == g.point and not c.parked end)
                if c then
                    back = i
                    show("game white-tail back", c)
                    break
                end
            end
            say("game white-tail back: %s", back and ("after " .. back .. " ticks") or "not within 600 ticks")
        end
    else
        say("no game white-tail out")
    end
    stage("control")

    -- B. Flat open ground: a spot whose 25 ground heights over 8 x 8 agree within 0.5, below the shrine's roof (the
    -- live ray comes down from above), on rings around the player.
    local sx, sz, sy
    for r = 30, 200, 10 do
        for k = 0, 23 do
            local a = k * math.pi / 12
            local x, z = p0.x + r * math.sin(a), p0.z + r * math.cos(a)
            local lo, hi, ok = math.huge, -math.huge, true
            for dx = -4, 4, 2 do
                for dz = -4, 4, 2 do
                    local h = colossus.terrain(0, x + dx, z + dz)
                    if not h then ok = false else lo, hi = math.min(lo, h), math.max(hi, h) end
                end
            end
            if ok and hi - lo < 0.5 and hi < p0.y + 20 then
                local tryOk = pcall(function()
                    local t = creatures.spawn { kind = "bird", x = x, y = hi, z = z }
                    creatures.despawn(t)
                end)
                if tryOk then
                    sx, sz, sy = x, z, colossus.terrain(0, x, z)
                    say("flat ground at (%.2f, %.2f), %.1f from the player: 25 heights %.3f to %.3f", x, z, r, lo, hi)
                    break
                end
            end
        end
        if sx then break end
    end
    if not sx then
        say("FAIL: no flat open ground with a loaded creature table within 200")
        stage("failed")
        return
    end
    colossus.place_player(sx + 10, sy + 1.5, sz, 0)
    wait(90)
    local pp = me()
    say("player put at %.2f %.2f %.2f, mode %s", pp.x, pp.y, pp.z, pp.mode)
    stage("ground")

    -- C. A spawned white-tail on it: made, runs, its tail eaten, removed.
    local id = creatures.spawn { kind = "lizard", white_tail = true, x = sx, y = sy, z = sz }
    local mine
    for i = 1, 600 do
        coroutine.yield()
        mine = find(function(c) return c.spawn == id end)
        if mine then
            say("white-tail made after %d ticks", i)
            break
        end
    end
    if not mine then
        say("FAIL: no white-tail of spawn %d", id)
        stage("failed")
        return
    end
    show("spawned white-tail", mine)
    local before = { x = mine.x, z = mine.z }
    colossus.place_player(mine.x - 1.5, mine.y + 1, mine.z - 1.5, 45)
    local far = 0
    for i = 1, 8 do
        wait(15)
        local d = find(function(c) return c.obj == mine.obj end)
        if d then
            far = math.max(far, dist(d, before))
            say("white-tail with the player beside it +%d: %.2f %.2f %.2f, %.2f from before", i * 15, d.x, d.y, d.z,
                dist(d, before))
        end
    end
    say("white-tail with the player beside it: moved up to %.2f", far)
    colossus.place_player(sx + 10, sy + 1.5, sz, 0)
    wait(30)
    stage("run")

    local cur = find(function(c) return c.spawn == id end)
    local dm = cur and tailTest("spawned tail", cur)
    if dg and dm then
        say("tail effect: game grip_max +%.3f, spawned +%.3f: %s", dg.grip_max, dm.grip_max,
            math.abs(dg.grip_max - dm.grip_max) < 1e-4 and "the same" or "DIFFERENT")
    end
    wait(60)
    cur = find(function(c) return c.spawn == id end)
    if cur then show("spawned white-tail after its tail", cur) end
    stage("tail")

    if cur then
        creatures.remove(cur.obj)
        local gone
        for i = 1, 300 do
            coroutine.yield()
            if fate(cur.obj) ~= "out" then gone = i break end
        end
        say("spawned white-tail removed: %s after %s ticks", fate(cur.obj), tostring(gone))
        wait(300)
        say("spawned white-tail 300 ticks later: %s", fate(cur.obj))
    end
    say("restore undid %d", creatures.restore())
    wait(60)
    say("spawned white-tail after restore: %s", cur and fate(cur.obj) or "?")
    stage("remove")

    -- D. A plain lizard with another row's model (row 46: ground, model C), beside one of its own.
    local plain = creatures.spawn { kind = "lizard", x = sx - 3, y = sy, z = sz }
    local other = creatures.spawn { kind = "lizard", x = sx + 3, y = sy, z = sz, model = { type = 46 } }
    local a, b
    for i = 1, 900 do
        coroutine.yield()
        a = a or find(function(c) return c.spawn == plain end)
        b = b or find(function(c) return c.spawn == other end)
        if a and b then
            say("both made by tick +%d", i)
            break
        end
    end
    if a then show("lizard, its own model", a) else say("FAIL: no plain lizard") end
    if b then show("lizard, row 46's model", b) else say("FAIL: no lizard with a model") end
    if b then say("the lizard with a model: %s", b.model and ("made with stage " .. b.model .. "'s body") or "FAIL its own body") end
    local kinds = creatures.kinds()
    say("row 12 stage %d, row 46 stage %d", kinds[13].stage, kinds[47].stage)
    if b then
        -- It still runs on its own brain.
        local b0 = { x = b.x, z = b.z }
        colossus.place_player(b.x - 1.5, b.y + 1, b.z - 1.5, 45)
        local moved = 0
        for _ = 1, 8 do
            wait(15)
            local d = find(function(c) return c.obj == b.obj end)
            if d then moved = math.max(moved, dist(d, b0)) end
        end
        say("lizard with a model, the player beside it: moved up to %.2f", moved)
    end
    creatures.despawn(plain)
    creatures.despawn(other)
    for i = 1, 600 do
        coroutine.yield()
        if (not a or fate(a.obj) ~= "out") and (not b or fate(b.obj) ~= "out") then
            say("both dropped after %d ticks: %s, %s", i, a and fate(a.obj) or "?", b and fate(b.obj) or "?")
            break
        end
    end
    wait(120)
    local st = creatures.state()
    say("at the end: live %d spawns %d removed %d tables %d", st.live, st.spawns, st.removed, st.tables)
    stage("model")
    stage("done")
end

local co = coroutine.create(main)
mod.on_tick(function()
    tick = tick + 1
    if coroutine.status(co) ~= "suspended" then return end
    local ok, err = coroutine.resume(co)
    if not ok then
        say("FAILED: %s", tostring(err))
        stage("failed")
    end
end)
