-- Placed objects, two more cases; in the shrine after a New Game,
-- headless.
-- 1. A time-attack reward's take object made a second time: HOME_ITEM1_GET_OBJ (F4_SUB_COMMON_LAYOUT_INNER 17)
--    hidden before it is made; the first take (reward 2, game flag 166), which deletes the reward (the item hung on
--    the lightning) and clears the flag; the flag set again and the spring's layout laid out again (a round trip
--    through the stairs' variation): the reward comes back, the second take makes the object again, still hidden.
-- 2. The waves: the game's start point (its event asks for the stairs' variation, 2), then the north plain, where
--    the area's own event (F4_EVENT, the player's ground) turns the segment variation to the exterior (0); the
--    player on the south beach under the long bridge, whose ground pieces (STAGE_F4_0..3, and the next square's
--    STAGE_F3_12..15 with the same GameObjects) hold the waves; the game's wave rows listed, placed.stage_at there,
--    waves added with that stage, each wave's animation stepped (animKeyframeEventCheck on its object, its frame and
--    played-frame count rising).
-- Test aids: game flag 166 set through game.call._gameFlagSet (the flag a time attack's reward sets); the player
-- put at the hall's door, at the spring, at the start point, on the north plain and on the beach by
-- colossus.place_player; the player's death cell
-- (playerEnableDeath) 0 from the first teleport to the end; when standing on the reward does not start the take, its
-- motion's requests made through game.call.SCRItemTakeBegin / SCRItemTakeEnd / SCRItemTakeDelete (logged); when the
-- event does not turn the variation, game.call.stagemanager_changeSegmentVariation (logged).
local tick = 0
local fails = 0
local INNER = "F4_SUB_COMMON_LAYOUT_INNER"
local aids = {}
local function say(fmt, ...)
    log.info(string.format("[placed-retake-shore] " .. fmt, ...))
end
local function check(label, ok, detail)
    if not ok then fails = fails + 1 end
    say("%s: %s%s", label, ok and "PASS" or "FAIL", detail and (" (" .. detail .. ")") or "")
end
local function aid(what)
    if not aids[what] then
        aids[what] = true
        say("test aid: %s", what)
    end
end
local function wait(n)
    for _ = 1, n do coroutine.yield() end
end
local function f(v)
    return v and string.format("%.2f", v) or "-"
end
local function player()
    local ok, x, y, z, yaw, hp, grip, mode = pcall(colossus.player)
    if not ok then return nil end
    return { x = x, y = y, z = z, hp = hp, mode = mode }
end
local function u32(name)
    return mem.read_u32(mem.cell_info(name).address)
end
local function addr(v)
    if type(v) == "number" then return v end
    return v and struct.address(v) or 0
end
local function waitPlay()
    local steady = 0
    while steady < 300 do
        local p = player()
        local playing = u32("vschedGameTimeExec") == 1 and u32("__gameMode") & 1 == 0
        steady = (playing and p and p.mode == "DEFAULT" and p.hp > 0) and steady + 1 or 0
        coroutine.yield()
    end
end
local function nearId(id, x, z, r)
    for _, o in ipairs(placed.near(x, z, r or 6)) do
        if o.id == id then return o end
    end
end
local function addedById(id)
    for _, a in ipairs(placed.added()) do
        if a.id == id then return a end
    end
end
local function waitAdded(id)
    for _ = 1, 900 do
        local a = addedById(id)
        if a and (a.placed or a.state == "failed") then return a end
        coroutine.yield()
    end
    return addedById(id)
end
local function variation()
    return u32("segmentVariation"), u32("segmentVariationRequest")
end

-- ------------------------------------------------------------------ observers
local takes, made, deleted, takeBegins = 0, 0, 0, 0
local omakeSet, omakeChecks, condChecks = {}, {}, {}
hook.observe("SCRItemTakeBegin", function(calls) takeBegins = takeBegins + #calls end)
hook.observe("nico_getOmakeItem", function(calls) takes = takes + #calls end)
hook.observe("nico_CreatePlayerGetItemObject", function(calls) made = made + #calls end)
hook.observe("nico_delOmakeItem", function(calls) deleted = deleted + #calls end)
hook.observe("_omakeGetFlagSet", function(calls)
    for _, c in ipairs(calls) do omakeSet[#omakeSet + 1] = c.id end
end)
hook.observe("_omakeGetFlagChk", function(calls)
    for _, c in ipairs(calls) do omakeChecks[c.flag] = (omakeChecks[c.flag] or 0) + 1 end
end)
hook.observe("SCRConditionGetOmakeFlag", function(calls)
    for _, c in ipairs(calls) do condChecks[c.flagIndex] = (condChecks[c.flagIndex] or 0) + 1 end
end)
local variationCalls = {}
hook.observe("SCRFuncChangeSegmentVariation", function(calls)
    for _, c in ipairs(calls) do variationCalls[#variationCalls + 1] = { tick = tick, v = c.segVariation } end
end)
-- every script animation object the game steps this tick (its LWS frame advance)
local animSeen = {}
hook.observe("animKeyframeEventCheck", function(calls)
    for _, c in ipairs(calls) do animSeen[addr(c.obj)] = tick end
end, 4096)

local function lcPos(obj)
    local lc = addr(game.call.GetLayoutClass(obj))
    if lc == 0 then return nil end
    local pp = mem.read_u32(lc + 0x134)
    if pp == 0 then return nil end
    return { x = mem.read_f32(pp), y = mem.read_f32(pp + 4), z = mem.read_f32(pp + 8) }
end
local function itemGroup()
    return objects.group(struct.address(cell.gcGlobalVar, "itemObjGroup"))
end
local function takeObject()
    local p = player()
    for _, o in ipairs(placed.near(p.x, p.z, 30)) do
        local row = tonumber(o.id:match("^" .. INNER .. "#(%d+)$"))
        if o.script and row and row >= 17 and row <= 32 then return o end
    end
end
-- the world's segment variation applied, requested and its swap finished
local function waitVariation(want, n, push)
    for t = 1, n do
        local a, r = variation()
        if a == want and r == want and u32("segmentVariationSwapBusy") == 0 then return true end
        if push and t == push then colossus.sticks { ly = -1, ticks = 200 } end
        coroutine.yield()
    end
    return false
end
local function goTo(x, z, yaw, top)
    local g = placed.ground(x, z, top or 60)
    colossus.place_player(x, (g or 10) + 0.5, z, yaw or 0)
    aid("the player put by colossus.place_player")
    say("player put at (%.2f, %.2f, %.2f), the ground there %s", x, (g or 10) + 0.5, z, f(g))
    return g
end
local function omakeLine(label)
    local t = {}
    for k, n in pairs(omakeChecks) do t[#t + 1] = string.format("%d x%d", k, n) end
    local c = {}
    for k, n in pairs(condChecks) do c[#c + 1] = string.format("%d x%d", k, n) end
    say("%s: _omakeGetFlagChk by flag {%s}; SCRConditionGetOmakeFlag by flag {%s}", label, table.concat(t, ", "),
        table.concat(c, ", "))
    omakeChecks, condChecks = {}, {}
end

-- ------------------------------------------------------------------ 1. a take object made a second time
-- The spring's layout (F4_SUB_COMMON_LAYOUT_INNER) is a sub-stage of the hall's interior variation (1) only: the
-- player at the game's start point (the top of the stairs), where the area's event asks for the stairs' variation
-- (2), lets it go; the reward's flag set; the player in the hall again (the event asks for 1) and at the spring: the
-- layout is laid out again and makes the reward's lightning; the reward joins the item group.
local layoutsOfInner = 0
-- stage 377 is the one holding F4_SUB_COMMON_LAYOUT_INNER (its layout makes the lightnings right after it inits)
local pieceLayouts = {}
hook.observe("initstage", function(calls)
    for _, c in ipairs(calls) do
        if c.stageDataId == 377 then layoutsOfInner = layoutsOfInner + 1 end
        -- the ground pieces holding the waves (STAGE_F3_12..15, STAGE_F4_0..3), with the area their rows are placed from
        if c.stageDataId >= 986 and c.stageDataId <= 993 then
            pieceLayouts[#pieceLayouts + 1] = string.format("%d (area %d) at tick %d", c.stageDataId, c.areaIndex,
                tick)
        end
    end
end)
local function visit(label, setFlag)
    local n0 = layoutsOfInner
    colossus.place_player(-300, 11.3, -278, 180)
    aid("the player put by colossus.place_player")
    local out = waitVariation(2, 900)
    wait(60)
    local v, r = variation()
    say("%s: at the start point: variation %d requested %d (%s)", label, v, r, out and "the stairs'" or "unchanged")
    if setFlag then
        game.call._gameFlagSet(166)
        aid("game flag 166 set through game.call._gameFlagSet")
    end
    say("%s: flag 166 %s", label, tostring(game.call._gameFlagChk(166)))
    goTo(-300, -278, 180, 30)
    local inside = waitVariation(1, 900)
    v, r = variation()
    say("%s: at the hall's door: variation %d requested %d (%s)", label, v, r, inside and "the interior's" or "unchanged")
    omakeChecks, condChecks = {}, {}
    goTo(-300, -368, 180, 30)
    for _ = 1, 1800 do
        if layoutsOfInner > n0 then break end
        coroutine.yield()
    end
    wait(30)
    local l = nearId(INNER .. "#1", -301.1, -381.5, 4)
    say("%s: the spring's layout laid out again: %d time(s); the reward's lightning HOME_ITEM2_LIGHTNING %s", label,
        layoutsOfInner - n0, l and l.resident and string.format("listed at (%.2f, %.2f, %.2f)", l.x, l.y, l.z) or "absent")
    if layoutsOfInner == n0 then return nil end
    local items = {}
    for _ = 1, 2400 do
        items = itemGroup()
        if #items > 0 then break end
        coroutine.yield()
    end
    omakeLine(label)
    local ip = items[1] and lcPos(items[1])
    say("%s: item group %d member(s)%s", label, #items,
        ip and string.format(", the first at (%.2f, %.2f, %.2f)", ip.x, ip.y, ip.z) or "")
    return ip
end

local function take(label, ip)
    local t0 = takes
    for _, b in ipairs({ "", "cross" }) do
        colossus.place_player(ip.x, ip.y, ip.z, 0)
        if b ~= "" then colossus.press(b, 10) end
        for _ = 1, 40 do
            if takes > t0 then break end
            coroutine.yield()
        end
        if takes > t0 then
            say("%s: the take began %s", label, b == "" and "on standing in it" or ("on pressing " .. b))
            return true
        end
    end
    local pl = objects.group(struct.address(cell.gcGlobalVar, "playerGroup"))[1]
    colossus.place_player(ip.x, ip.y, ip.z, 0)
    wait(5)
    aid("the take motion's two requests made through game.call.SCRItemTakeBegin / SCRItemTakeEnd")
    game.call.SCRItemTakeBegin(pl)
    wait(60)
    game.call.SCRItemTakeEnd(pl)
    for _ = 1, 120 do
        if takes > t0 then break end
        coroutine.yield()
    end
    say("%s: the take requested (aid): nico_getOmakeItem %d", label, takes - t0)
    return takes > t0
end

-- the take object made since the counts m0 / d0, listed hidden; then let go as the take motion's end lets it go
local function takeAndCheck(label, m0, d0)
    local o
    for _ = 1, 1800 do
        if made > m0 then o = takeObject() end
        if o then break end
        coroutine.yield()
    end
    check(label .. ": the take object made by nico_CreatePlayerGetItemObject", o ~= nil, string.format("calls %d", made - m0))
    if not o then return nil end
    say("%s: %s %s kind %s at (%.2f, %.2f, %.2f) hidden %s shown %s", label, o.id, o.object, o.kind, o.x, o.y, o.z,
        tostring(o.hidden), tostring(o.shown))
    check(label .. ": listed as the script's row, hidden, its access switch off", o.script and o.hidden and not o.shown)
    wait(20)
    local again = takeObject()
    check(label .. ": still hidden 20 ticks on", again and not again.shown,
        again and ("shown " .. tostring(again.shown)) or "gone")
    for _ = 1, 300 do
        if deleted > d0 then break end
        coroutine.yield()
    end
    if deleted == d0 then
        -- the take motion's third request (its SCRItemTakeDelete), as the motion makes it
        local pl = objects.group(struct.address(cell.gcGlobalVar, "playerGroup"))[1]
        aid("the take motion's last request made through game.call.SCRItemTakeDelete")
        game.call.SCRItemTakeDelete(pl)
        for _ = 1, 120 do
            if deleted > d0 then break end
            coroutine.yield()
        end
    end
    wait(10)
    say("%s: nico_delOmakeItem %d; take object listed after: %s", label, deleted - d0, tostring(takeObject() ~= nil))
    wait(120)
    return o
end

local function retake()
    say("STEP 1: a reward's take object made a second time")
    for row = 17, 32 do
        local ok, err = pcall(placed.hide, INNER .. "#" .. row)
        if not ok then check("hide " .. INNER .. "#" .. row .. " before it is made", false, tostring(err)) end
    end
    local ip = visit("first visit", true)
    check("first visit: the reward in the item group", ip ~= nil)
    if not ip then return end
    local s0 = #omakeSet
    local m0, d0 = made, deleted
    check("first take: nico_getOmakeItem", take("first take", ip))
    local first = takeAndCheck("first take", m0, d0)
    if not first then return end
    wait(5)
    local owned = omakeSet[s0 + 1]
    say("first take: the take set omake get flag(s) %s; flag 166 now %s, owned bit %s",
        table.concat(omakeSet, ",", s0 + 1), tostring(game.call._gameFlagChk(166)),
        owned and tostring(game.call._omakeGetFlagChk(owned)) or "-")
    check("the take set the reward's owned bit and cleared its flag", owned ~= nil and game.call._gameFlagChk(166) == 0)
    -- the take deletes the reward (nico_getOmakeItem: the item hung on the lightning); the lightning row stays
    local lit = nearId(INNER .. "#1", -301.1, -381.5, 4)
    check("the take took the reward out of the item group", #itemGroup() == 0,
        string.format("item group %d; the lightning row %s", #itemGroup(), lit and lit.resident and "still listed" or "not listed"))
    -- the reward's flag set again alone (its owned bit stays set): the spring's layout laid out again makes the
    -- lightning, and the reward joins the item group again
    local ip2 = visit("second visit (flag 166 set again)", true)
    check("second visit: the reward back in the item group", ip2 ~= nil)
    if not ip2 then return end
    m0, d0 = made, deleted
    check("second take: nico_getOmakeItem", take("second take", ip2))
    local second = takeAndCheck("second take", m0, d0)
    if second then
        say("second take: the remade object %s, the first %s", second.id, first.id)
    end
end

-- ------------------------------------------------------------------ 2. the shore's waves
local function animObjNear(x, y, z, r)
    local best, bd
    for obj, t in pairs(animSeen) do
        if tick - t <= 2 then
            local p = lcPos(obj)
            if p then
                local d = math.sqrt((p.x - x) ^ 2 + (p.y - y) ^ 2 + (p.z - z) ^ 2)
                if d <= r and (not bd or d < bd) then best, bd = obj, d end
            end
        end
    end
    return best, bd
end
local function animState(obj)
    return mem.read_f32(obj + 0x308), mem.read_u32(obj + 0x360)
end
-- an object the game's animation steps each tick, its LWS frame and played-frame count over 60 ticks
local function animates(label, x, y, z)
    local obj, d
    for _ = 1, 60 do -- a wave just made is stepped from the next ticks
        obj, d = animObjNear(x, y, z, 10)
        if obj then break end
        coroutine.yield()
    end
    if not obj then
        check(label .. ": stepped by the game's animation (animKeyframeEventCheck)", false, "no stepped object within 10")
        return
    end
    local f0, n0 = animState(obj)
    local t0 = tick
    wait(60)
    local f1, n1 = animState(obj)
    local still = animSeen[obj] and tick - animSeen[obj] <= 2
    check(label .. ": stepped by the game's animation each tick, its frame moving", still and n1 > n0 and f1 ~= f0,
        string.format("object 0x%08x %.2f from the place; frame %.2f -> %.2f, played %d -> %d over %d ticks", obj, d, f0,
            f1, n0, n1, tick - t0))
    return obj
end
-- the game's wave rows (WAVE_LWS) standing in the shrine's square or the next one south: the same GameObjects are rows
-- of the shrine square's south ground pieces (STAGE_F4_0..3) and of the next square's north ones (STAGE_F3_12..15)
local function shoreWaves()
    local out = {}
    for cx = -525, -75, 150 do
        for cz = -1125, -75, 150 do
            for _, o in ipairs(placed.near(cx, cz, 110)) do
                if o.id:match("^STAGE_F[34]_%d+#") and o.def == "WAVE_LWS" and o.resident then out[o.id] = o end
            end
        end
    end
    local list = {}
    for _, o in pairs(out) do list[#list + 1] = o end
    table.sort(list, function(a, b) return a.id < b.id end)
    return list
end

local function shore()
    say("STEP 2: the shore's waves")
    local v, req = variation()
    say("in the hall: segment variation %d (requested %d); stage_at shore (-303.48, -96.51) %s, (-290, -100) %s, the hall %s",
        v, req, tostring(placed.stage_at(-303.48, -96.51)), tostring(placed.stage_at(-290, -100)),
        tostring(placed.stage_at(-300, -306)))
    local function callsSince(t0)
        local runs, last = {}, nil
        for _, c in ipairs(variationCalls) do
            if c.tick >= t0 then
                if last and last.v == c.v and c.tick <= last.to + 1 then
                    last.to = c.tick
                else
                    last = { v = c.v, from = c.tick, to = c.tick }
                    runs[#runs + 1] = last
                end
            end
        end
        local out = {}
        for _, r in ipairs(runs) do out[#out + 1] = string.format("%d at ticks %d..%d", r.v, r.from, r.to) end
        return table.concat(out, ", ")
    end
    -- the game's own start point (the top of the hall's stairs), where its event asks for the stairs' variation (2),
    -- under which the north plain has its ground
    local t0 = tick
    colossus.place_player(-300, 11.3, -278, 180)
    local stair = waitVariation(2, 900)
    v, req = variation()
    say("at the start point (-300, 11.30, -278): variation %d requested %d; the event's requests {%s}", v, req,
        callsSince(t0))
    local g
    for _ = 1, 3000 do
        g = placed.ground(-287, -190, 60)
        if g then break end
        coroutine.yield()
    end
    say("the north plain's ground at (-287, -190): %s", f(g))
    -- the north plain, past the foot of the stairs: the event asks for the exterior (0) on its ground
    t0 = tick
    local out = false
    for _, pz in ipairs({ -190, -170, -150 }) do
        goTo(-287, pz, 0)
        out = waitVariation(0, 500)
        if out then break end
    end
    local p = player()
    v, req = variation()
    check("the area's event turned the segment variation to the exterior (0) on the north plain", out,
        string.format("stairs' variation first %s; now %d requested %d; the event's requests {%s}; player (%.2f, %.2f, %.2f)",
            tostring(stair), v, req, callsSince(t0), p.x, p.y, p.z))
    if not out then
        game.call.stagemanager_changeSegmentVariation(0)
        aid("the segment variation set to 0 through game.call.stagemanager_changeSegmentVariation")
        out = waitVariation(0, 900)
        v, req = variation()
        say("after the aid: variation %d requested %d", v, req)
    end
    if not out then return end
    say("exterior: stage_at (-290, -100) %s, (-200, -540) %s", tostring(placed.stage_at(-290, -100)),
        tostring(placed.stage_at(-200, -540)))
    -- the sea lies south of the shrine, under the long bridge: the square's south row of ground pieces
    -- (STAGE_F4_0..3) goes down to it and holds the waves, as does the next square's north row (STAGE_F3_12..15).
    -- The player put on that beach; the stream lays them out.
    placed.watch(true)
    t0 = tick
    colossus.place_player(-200, -95, -540, 180)
    say("the player put on the south beach (-200, -95, -540)")
    local waves
    for _ = 1, 3000 do
        waves = shoreWaves()
        if #waves > 0 then break end
        coroutine.yield()
    end
    local dt = tick - t0
    for _, o in ipairs(waves) do
        say("the game's wave %s %s %s %s at (%.2f, %.2f, %.2f), the ground there %s", o.id, o.object, o.def, o.part,
            o.x, o.y, o.z, f(placed.ground(o.x, o.z, 50)))
    end
    v, req = variation()
    p = player()
    check("the stream laid out the waves' ground pieces (WAVE_LWS rows)", #waves > 0,
        string.format("%d rows after %d ticks; variation %d; player (%.2f, %.2f, %.2f)", #waves, dt, v, p.x, p.y, p.z))
    local w = waves[1]
    local wobj = w and animates("the game's wave " .. w.id, w.x, w.y, w.z)
    wait(120)
    placed.watch(false)
    say("the ground pieces holding the waves laid out (initstage): %s", table.concat(pieceLayouts, ", "))
    local later = shoreWaves()
    for _, o in ipairs(later) do
        say("120 ticks on: wave %s %s at (%.2f, %.2f, %.2f)", o.id, o.object, o.x, o.y, o.z)
    end
    local wp = wobj and lcPos(wobj)
    say("120 ticks on: %d wave rows listed; the first wave's object %s", #later,
        wp and string.format("at (%.2f, %.2f, %.2f)", wp.x, wp.y, wp.z) or "gone")
    say("stage_at at the waves' shoreline (-300, -700) %s, (-450, -675) %s", tostring(placed.stage_at(-300, -700)),
        tostring(placed.stage_at(-450, -675)))
    p = player()
    say("the player on the beach at (%.2f, %.2f, %.2f)", p.x, p.y, p.z)
    for _, gz in ipairs({ -480, -510, -540, -570 }) do
        say("ground at (-200, %d): from 50 %s, from -50 %s", gz, f(placed.ground(-200, gz, 50)),
            f(placed.ground(-200, gz, -50)))
    end
    local ax, ay, az = -200, -100, -540
    local s = placed.stage_at(ax, az)
    check("placed.stage_at answers at the south beach", s ~= nil, string.format("(%d, %d) %s", ax, az, tostring(s)))
    if not s then return end
    local ok, id = pcall(placed.add, { object = "WAVE_LWS", part = "WAVE_B", stage = s, x = ax, y = ay, z = az,
        rot = { 0, 0, 0 } })
    check("add WAVE_LWS (part WAVE_B) with stage " .. tostring(s), ok, tostring(id))
    if not ok then return end
    local a = waitAdded(id)
    wait(30)
    local o = nearId(id, ax, az)
    check("the added waves stand at the beach", a and a.placed and o and o.resident and a.kind == "script animation",
        a and string.format("kind %s area %s state %s error %s; near %s", a.kind, a.area, a.state, a.error,
            o and string.format("at (%.2f, %.2f, %.2f) resident %s", o.x, o.y, o.z, tostring(o.resident)) or "absent")
        or "absent")
    animates("the added waves " .. id, ax, ay, az)
    wait(120)
    local n = placed.restore(id)
    wait(30)
    local gone = nearId(id, ax, az)
    local a2 = addedById(id)
    check("restored: the added waves taken away", n == 1 and not (gone and gone.resident),
        string.format("%d restored; %s", n, a2 and string.format("removals %d", a2.removals) or "no longer listed"))
end

local function run()
    waitPlay()
    local deathCell = mem.cell_info("playerEnableDeath").address
    say("death cell %d; off for the teleports", mem.read_u32(deathCell))
    mem.write_u32(deathCell, 0)
    aid("the player's death cell (playerEnableDeath) 0 from the first teleport to the end")
    local p = player()
    say("STAGE in-play tick=%d player (%.1f, %.1f, %.1f)", tick, p.x, p.y, p.z)
    for _ = 1, 3600 do
        if #placed.near(-313.95, -303, 3) > 0 then break end
        coroutine.yield()
    end
    wait(120)
    local ok, err = pcall(retake)
    if not ok then check("step 1 ran", false, tostring(err)) end
    placed.restore()
    ok, err = pcall(shore)
    if not ok then check("step 2 ran", false, tostring(err)) end
    placed.restore()
    local list = {}
    for k in pairs(aids) do list[#list + 1] = k end
    table.sort(list)
    say("test aids used: %s", #list > 0 and table.concat(list, "; ") or "none")
    say("STAGE done tick=%d fails=%d", tick, fails)
end

local co = coroutine.create(run)
mod.on_tick(function()
    tick = tick + 1
    if coroutine.status(co) ~= "suspended" then return end
    local ok, err = coroutine.resume(co)
    if not ok then say("STAGE failed: %s", tostring(err)) end
end)
