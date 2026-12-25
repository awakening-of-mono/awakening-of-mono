-- Headless test of creature models from a GameObject and of persisted white-tails.
-- New Game run: models (a game stage's GameObject, this mod's group's), then a persisted white-tail (flag 60) and a
-- session one, the persisted one's tail picked up by hand (Circle on it), the session one's eaten through
-- creatures.eat_tail; mod.save_state, then the run's pad script saves at the shrine. Load run (the same card): both
-- spawned again, the persisted one's tail still eaten. Each stage logs "STAGE <name>".
local tick = 0
local loaded, stateSeen = nil, false
local PERSIST_FLAG = 60

local function say(fmt, ...)
    log.info(string.format("[wf-probe] " .. fmt, ...))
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
    say("%s: obj %d %s (type %d) at %.2f %.2f %.2f area %d point %d spawn %s white_tail %s flag %s tail %s tail_cut %s model %s parked %s",
        label, c.obj, c.name, c.type, c.x, c.y, c.z, c.area, c.point, tostring(c.spawn), tostring(c.white_tail),
        tostring(c.flag), tostring(c.tail), tostring(c.tail_cut), tostring(c.model), tostring(c.parked))
end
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
-- The game's own tables: tailsFlags / gexsFlags bit (area << 6) + id.
local function gameBit(name, area, id)
    local info = mem.cell_info(name)
    if not info then return "?" end
    local base = info.address
    local bit = area * 64 + id
    return (mem.read_u8(base + (bit >> 3)) >> (bit & 7)) & 1
end

-- Calls the game makes, counted for the log.
local seen = { reward = 0, take_begin = 0, take_end = 0, save = 0 }
local tailSets = {}
hook.observe("handleFruitTailReward", function(calls) seen.reward = seen.reward + #calls end)
hook.observe("SCRFoodTakeBegin", function(calls) seen.take_begin = seen.take_begin + #calls end)
hook.observe("SCRFoodTakeEnd", function(calls) seen.take_end = seen.take_end + #calls end)
hook.observe("gStatMcSave", function(calls) seen.save = seen.save + #calls end)
hook.observe("tailsFlagSet", function(calls)
    for _, c in ipairs(calls) do
        tailSets[#tailSets + 1] = string.format("(%s, %s)", tostring(c.areaId), tostring(c.tailId))
    end
end)

mod.on_state_loaded(function()
    local s = mod.load_state()
    if type(s) == "table" and s.phase == "saved" then loaded = s end
    stateSeen = true
end)

-- New Game: the player on foot (DEFAULT) with the manager running for 300 ticks. After a load he lies at the altar
-- in another mode: the manager running for 300 ticks, then the stick forward gets him up.
local function waitInPlay()
    local steady, n = 0, 0
    while steady < 300 do
        local ok, p = pcall(me)
        local st = creatures.state()
        local up = ok and p.hp > 0 and st.active and not st.locked and st.areas > 0
        steady = (up and (loaded or p.mode == "DEFAULT")) and steady + 1 or 0
        n = n + 1
        if n % 600 == 0 then
            say("waiting: player %s, manager active %s locked %s areas %d", ok and p.mode or "-", tostring(st.active),
                tostring(st.locked), st.areas)
        end
        coroutine.yield()
    end
    say("mod state %s: %s", stateSeen and "loaded" or "never loaded", loaded and "a saved game of this probe" or "none")
    if me().mode ~= "DEFAULT" then
        local m0 = me().mode
        colossus.sticks { lx = 0, ly = -1, ticks = 30 }
        local got
        for i = 1, 600 do
            coroutine.yield()
            if me().mode == "DEFAULT" then got = i break end
        end
        say("the player in %s; stick forward: %s", m0, got and ("DEFAULT after " .. got .. " ticks") or ("still " .. me().mode))
    end
end

-- Flat open ground with a loaded creature table on rings around the player (as white_tail_probe finds it).
local function flatGround(p0)
    for r = 30, 200, 10 do
        for k = 0, 23 do
            local a = k * math.pi / 12
            local x, z = p0.x + r * math.sin(a), p0.z + r * math.cos(a)
            local lo, hi, ok = math.huge, -math.huge, true
            for dx = -6, 6, 2 do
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
                    say("flat ground at (%.2f, %.2f), %.1f from the player: heights %.3f to %.3f", x, z, r, lo, hi)
                    return x, colossus.terrain(0, x, z), z
                end
            end
        end
    end
end

-- The player beside a creature for 120 ticks: how far it ran.
local function runTest(label, c)
    local c0 = { x = c.x, z = c.z }
    colossus.place_player(c.x - 1.5, c.y + 1, c.z - 1.5, 45)
    local moved = 0
    for _ = 1, 8 do
        wait(15)
        local d = find(function(x) return x.obj == c.obj end)
        if d then moved = math.max(moved, dist(d, c0)) end
    end
    say("%s, the player beside it: moved up to %.2f", label, moved)
    return moved
end

-- 1. Models from a GameObject: a game stage's (row 44's stage, model B) and this mod's group's (model C, renamed).
local function models(sx, sy, sz)
    local kinds = creatures.kinds()
    local stageB = kinds[45].stage
    say("row 12 (%s) stage %d, row 44 (%s) stage %d, row 46 stage %d", kinds[13].name, kinds[13].stage, kinds[45].name,
        stageB, kinds[47].stage)
    local plain = creatures.spawn { kind = "lizard", x = sx - 4, y = sy, z = sz }
    local ok1, byStage = pcall(creatures.spawn,
        { kind = "lizard", x = sx, y = sy, z = sz, model = { stage = stageB, object = "SMALL_GEX_BODY_B" } })
    local ok2, byGroup = pcall(creatures.spawn,
        { kind = "lizard", x = sx + 4, y = sy, z = sz, model = { group = "wtliz", object = "SMALL_MODGEX_BODY_C" } })
    say("spawn: plain %s, stage model %s %s, group model %s %s", tostring(plain), tostring(ok1), tostring(byStage),
        tostring(ok2), tostring(byGroup))
    local a, b, g
    for i = 1, 1200 do
        coroutine.yield()
        a = a or find(function(c) return c.spawn == plain end)
        b = b or (ok1 and find(function(c) return c.spawn == byStage end))
        g = g or (ok2 and find(function(c) return c.spawn == byGroup end))
        if a and (b or not ok1) and (g or not ok2) then
            say("made by tick +%d", i)
            break
        end
    end
    if a then show("lizard, its own body", a) else say("FAIL: no plain lizard") end
    if b then show("lizard, stage model", b) else say("FAIL: no lizard with the stage's GameObject") end
    if g then show("lizard, group model", g) else say("FAIL: no lizard with the group's GameObject") end
    if b then say("stage model: %s", b.model == stageB and ("made with stage " .. b.model .. "'s GameObject") or "FAIL") end
    if g then say("group model: %s", g.model and ("made with stage " .. g.model .. " (the group's segment)") or "FAIL") end
    if b then runTest("lizard with the stage's GameObject", b) end
    if g then runTest("lizard with the group's GameObject", g) end
    colossus.place_player(sx + 12, sy + 1.5, sz, 0)
    wait(30)
    for _, id in ipairs({ plain, ok1 and byStage or nil, ok2 and byGroup or nil }) do
        if id then creatures.despawn(id) end
    end
    local t0 = tick
    for i = 1, 600 do
        coroutine.yield()
        local out = (a and fate(a.obj) == "out") or (b and fate(b.obj) == "out") or (g and fate(g.obj) == "out")
        if not out then
            say("all dropped after %d ticks: plain %s, stage model %s, group model %s", i, a and fate(a.obj) or "-",
                b and fate(b.obj) or "-", g and fate(g.obj) or "-")
            break
        end
    end
    wait(240)
    local st = creatures.state()
    say("models at the end: live %d spawns %d tables %d; plain %s, stage model %s, group model %s", st.live, st.spawns,
        st.tables, a and fate(a.obj) or "-", b and fate(b.obj) or "-", g and fate(g.obj) or "-")
    stage("models")
end

-- Wait for a lizard's cut tail to land; the list row of its body with the tail landed.
local function waitLanded(obj)
    for i = 1, 900 do
        coroutine.yield()
        local c = find(function(x) return x.obj == obj end)
        if c and c.tail_landed then return c, i end
    end
end

-- 2. White-tails: a persisted one (flag 60) whose tail is picked up by hand, a session one eaten through the API.
local function whiteTails(sx, sy, sz)
    local A = creatures.spawn { kind = "lizard", white_tail = true, persist = true, flag = PERSIST_FLAG, x = sx, y = sy, z = sz }
    local B = creatures.spawn { kind = "lizard", white_tail = true, x = sx + 5, y = sy, z = sz }
    local a, b
    for i = 1, 900 do
        coroutine.yield()
        a = a or find(function(c) return c.spawn == A end)
        b = b or find(function(c) return c.spawn == B end)
        if a and b then
            say("both white-tails made by tick +%d", i)
            break
        end
    end
    if not (a and b) then
        say("FAIL: white-tails not made (persisted %s, session %s)", tostring(a ~= nil), tostring(b ~= nil))
        return
    end
    show("persisted white-tail", a)
    show("session white-tail", b)
    say("game table before: tails(%d, %d) = %s, tails(%d, %d) = %s", a.area, a.flag, tostring(gameBit("tailsFlags", a.area, a.flag)),
        b.area, b.flag, tostring(gameBit("tailsFlags", b.area, b.flag)))
    colossus.place_player(sx + 12, sy + 1.5, sz, 0)
    wait(30)

    -- A: the tail cut (what an arrow on it does), then picked up by hand: the player put on it, Circle.
    local before = gauges("persisted tail before")
    creatures.cut_tail(a.obj)
    local c, landedAfter = waitLanded(a.obj)
    if not c then
        say("FAIL: the persisted white-tail's tail never landed in 900 ticks")
        return
    end
    say("tail landed %d ticks after the cut at %.2f %.2f %.2f", landedAfter, c.tail_x, c.tail_y, c.tail_z)
    local eatenBy
    for try = 1, 3 do
        c = find(function(x) return x.obj == a.obj end) or c
        colossus.place_player(c.tail_x, c.tail_y + 0.3, c.tail_z, 0)
        wait(12)
        local p = me()
        say("try %d: player at %.2f %.2f %.2f (%s), %.2f from the tail (3D %.2f)", try, p.x, p.y, p.z, p.mode,
            dist(p, { x = c.tail_x, z = c.tail_z }),
            math.sqrt((p.x - c.tail_x) ^ 2 + (p.y - c.tail_y) ^ 2 + (p.z - c.tail_z) ^ 2))
        local r0, modes, last = seen.reward, {}, nil
        colossus.press("circle", 4)
        for i = 1, 240 do
            coroutine.yield()
            local m = me().mode
            if m ~= last then
                modes[#modes + 1] = string.format("%s@%d", m, i)
                last = m
            end
            if seen.reward > r0 and not eatenBy then eatenBy = i end
            if eatenBy and i > eatenBy + 30 then break end
        end
        say("try %d: modes %s; SCRFoodTakeBegin %d, SCRFoodTakeEnd %d, reward %d", try, table.concat(modes, " "),
            seen.take_begin, seen.take_end, seen.reward)
        if eatenBy then break end
    end
    if eatenBy then
        local after = gauges("persisted tail after")
        say("picked up by hand: eaten %d ticks after Circle: grip_max +%.3f grip +%.3f hp_max +%.3f", eatenBy,
            after.grip_max - before.grip_max, after.grip - before.grip, after.hp_max - before.hp_max)
    else
        say("FAIL: Circle on the tail did not eat it")
    end
    say("tailsFlagSet calls: %s", table.concat(tailSets, " "))
    say("game table after the hand eat: tails(%d, %d) = %s", a.area, a.flag, tostring(gameBit("tailsFlags", a.area, a.flag)))

    -- B: cut and eaten through the API (its flag a host bit).
    colossus.place_player(sx + 12, sy + 1.5, sz, 0)
    wait(30)
    local bb = find(function(x) return x.obj == b.obj end) or b
    creatures.cut_tail(bb.obj)
    local cb = waitLanded(bb.obj)
    if cb then
        local ok, err = pcall(creatures.eat_tail, bb.obj)
        say("session tail eaten through the API: %s %s", tostring(ok), tostring(err))
    else
        say("FAIL: the session white-tail's tail never landed")
    end
    wait(10)
    say("tailsFlagSet calls: %s", table.concat(tailSets, " "))
    say("game table after both: tails(%d, %d) = %s, tails(%d, %d) = %s", a.area, a.flag,
        tostring(gameBit("tailsFlags", a.area, a.flag)), b.area, b.flag, tostring(gameBit("tailsFlags", b.area, b.flag)))
    local g = gauges("after both tails")
    mod.save_state({ phase = "saved", sx = sx, sy = sy, sz = sz, grip_max = g.grip_max, hp_max = g.hp_max,
                     a_flag = a.flag, b_flag = b.flag, area = a.area })
    say("mod state saved: spot %.2f %.2f %.2f, grip_max %.3f", sx, sy, sz, g.grip_max)
    stage("white-tails")
end

local function newGame()
    local p0 = me()
    say("player at %.2f %.2f %.2f yaw %.1f", p0.x, p0.y, p0.z, p0.yaw)
    local sx, sy, sz = flatGround(p0)
    if not sx then
        say("FAIL: no flat open ground with a loaded creature table within 200")
        stage("failed")
        return
    end
    colossus.place_player(sx + 12, sy + 1.5, sz, 0)
    wait(90)
    models(sx, sy, sz)
    whiteTails(sx, sy, sz)
    -- The pad script opens the save at the shrine and confirms it; the probe waits for gStatMcSave.
    colossus.place_player(p0.x, p0.y + 1, p0.z, p0.yaw)
    stage("wait-save")
    for i = 1, 12000 do
        coroutine.yield()
        if seen.save > 0 then
            say("gStatMcSave called (tick +%d)", i)
            wait(300)
            stage("done")
            return
        end
    end
    say("FAIL: no save in 12000 ticks")
    stage("failed")
end

local function loadRun(s)
    say("loaded: the save's mod state: spot %.2f %.2f %.2f, grip_max %.3f, flags %d / %d in area %d", s.sx, s.sy, s.sz,
        s.grip_max, s.a_flag, s.b_flag, s.area)
    local g = gauges("after the load")
    say("grip_max %s the saved %.3f", math.abs(g.grip_max - s.grip_max) < 1e-3 and "is" or "is NOT", s.grip_max)
    say("game table after the load: tails(%d, %d) = %s, tails(%d, %d) = %s", s.area, s.a_flag,
        tostring(gameBit("tailsFlags", s.area, s.a_flag)), s.area, s.b_flag, tostring(gameBit("tailsFlags", s.area, s.b_flag)))
    colossus.place_player(s.sx + 12, s.sy + 1.5, s.sz, 0)
    wait(90)
    -- One stage per row at a time: a row's load count covers both its stages (normal +4, cut tail +8), so a cut-tail
    -- body waits while one of the row with its tail holds the row's normal stage. The persisted one first, alone.
    local function made(id, n)
        for i = 1, n do
            coroutine.yield()
            local c = find(function(c) return c.spawn == id end)
            if c then return c, i end
        end
    end
    local A = creatures.spawn { kind = "lizard", white_tail = true, persist = true, flag = PERSIST_FLAG, x = s.sx, y = s.sy, z = s.sz }
    local a, ta = made(A, 900)
    if a then
        show("persisted white-tail after the load", a)
        say("persisted: made after %d ticks, %s", ta, a.tail_cut and "its tail still eaten (the cut-tail body)" or "FAIL its tail is back")
    else
        say("FAIL: the persisted white-tail not made")
    end
    -- The session one of the same row (row 0) beside it: its tail is back, so it wants the row's normal stage.
    local B = creatures.spawn { kind = "lizard", white_tail = true, x = s.sx + 5, y = s.sy, z = s.sz }
    local b, tb = made(B, 300)
    if b then
        show("session white-tail (row 0) after the load", b)
        say("session row 0: made after %d ticks, %s", tb, b.tail_cut and "FAIL its tail stayed eaten" or "its tail is back")
    else
        local k = creatures.kinds()[1]
        say("session row 0: not made in 300 ticks beside the cut-tail one (row 0 loaded %d)", k.loaded)
    end
    -- A session white-tail of another row (23, a ground one) beside them.
    local C = creatures.spawn { type = 23, x = s.sx + 5, y = s.sy, z = s.sz + 5 }
    local c, tc = made(C, 600)
    if c then
        show("session white-tail (row 23) after the load", c)
        say("session row 23: made after %d ticks, %s", tc, c.tail_cut and "FAIL its tail stayed eaten" or "its tail is back")
    else
        say("FAIL: the session white-tail of row 23 not made")
    end
    creatures.despawn(A)
    creatures.despawn(B)
    creatures.despawn(C)
    wait(300)
    local st = creatures.state()
    say("after the despawns: live %d spawns %d tables %d; row 0 loaded %d", st.live, st.spawns, st.tables,
        creatures.kinds()[1].loaded)
    stage("load")
    stage("done")
end

local function main()
    stage("start")
    waitInPlay()
    stage("in-play")
    if loaded then loadRun(loaded) else newGame() end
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
