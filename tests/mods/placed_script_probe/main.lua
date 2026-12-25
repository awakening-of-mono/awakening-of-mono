-- The placed script rows probe, in the shrine after a New Game, headless.
-- 1. A time-attack reward's take object: HOME_ITEM<n>_GET_OBJ (F4_SUB_COMMON_LAYOUT_INNER 17..32, create flag 0) hidden
--    before it is made; item 2's flag (166; item 1's list row has none) set while the spring's layout is streamed
--    out, the player put on the reward at the spring and the take made: nico_getOmakeItem ->
--    nico_CreatePlayerGetItemObject makes the row. Listed hidden, its access switch off; taken again after the flag
--    is set again at the start point (the stairs' variation lets the spring's layout go): made again, hidden again;
--    restored while made.
-- 2. placed.stage_at on the shore's waves and the hall, a stage name the game does not name refused (and the waves
--    added with a shore stage when the current segment variation has one).
-- 4. (run before 3) the girl GIRL_A added with the head and hair rows the hall's layout makes on her, and without them;
--    the altar CHECK_NML, whose save script and cameras are rows of their own.
-- 3. the player at the shore: whether the stream lays out the waves' stage, and the waves added there with no stage.
-- Test aids: game flag 166 set through game.call._gameFlagSet (the flag a time attack's reward sets); the player put
-- at the start point, the hall's door, the spring and the shore by colossus.place_player; the player's death cell
-- (playerEnableDeath) 0 from the first teleport to the end; when standing on the reward and pressing buttons does
-- not start the take, its motion's two requests made through game.call.SCRItemTakeBegin / SCRItemTakeEnd (logged).
local tick = 0
local fails = 0
local INNER = "F4_SUB_COMMON_LAYOUT_INNER"
local function say(fmt, ...)
    log.info(string.format("[placed-script-probe] " .. fmt, ...))
end
local function check(label, ok, detail)
    if not ok then fails = fails + 1 end
    say("%s: %s%s", label, ok and "PASS" or "FAIL", detail and (" (" .. detail .. ")") or "")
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

local takes, made, deleted, nearestRuns, takeBegins, aidTake = 0, 0, 0, 0, 0, false
hook.observe("findNearestObject3D", function(calls) nearestRuns = nearestRuns + #calls end)
hook.observe("SCRItemTakeBegin", function(calls) takeBegins = takeBegins + #calls end)
hook.observe("nico_getOmakeItem", function(calls) takes = takes + #calls end)
hook.observe("nico_CreatePlayerGetItemObject", function(calls) made = made + #calls end)
hook.observe("nico_delOmakeItem", function(calls) deleted = deleted + #calls end)

-- the take object standing now: a script row of the inner hall among 17..32
local function takeObject()
    local p = player()
    for _, o in ipairs(placed.near(p.x, p.z, 30)) do
        local row = tonumber(o.id:match("^" .. INNER .. "#(%d+)$"))
        if o.script and row and row >= 17 and row <= 32 then return o end
    end
end

local function objPos(obj)
    local lc = game.call.GetLayoutClass(obj)
    lc = type(lc) == "number" and lc or (lc and struct.address(lc) or 0)
    if lc == 0 then return nil end
    local pp = mem.read_u32(lc + 0x134)
    if pp == 0 then return nil end
    return { x = mem.read_f32(pp), y = mem.read_f32(pp + 4), z = mem.read_f32(pp + 8) }
end
local function innerLaidOut()
    for _, o in ipairs(placed.near(-300, -300, 3)) do
        if o.id:match("^" .. INNER .. "#") and o.resident then return true end
    end
    return false
end
local function goTo(x, z, yaw, top)
    local g = placed.ground(x, z, top or 60)
    colossus.place_player(x, (g or 10) + 0.5, z, yaw or 0)
    return g
end
local function variation()
    return u32("segmentVariation"), u32("segmentVariationRequest")
end
local function waitVariation(want, n)
    for _ = 1, n do
        local a, r = variation()
        if a == want and r == want and u32("segmentVariationSwapBusy") == 0 then return true end
        coroutine.yield()
    end
    return false
end

-- the reward's flag set while the spring's layout is streamed out, the player taken to the spring (the layout makes
-- the lightning with the flag set) and walked into it until the take begins. The layout is a sub-stage of the hall's
-- interior variation (1) only, so a retake first lets it go: at the game's start point the area's event asks for the
-- stairs' variation (2); back at the hall's door (1) and at the spring it is laid out anew.
local function take(label, retake)
    if retake then
        colossus.place_player(-300, 11.3, -278, 180)
        local out = waitVariation(2, 900)
        wait(60)
        say("%s: at the start point: variation %d (%s)", label, (variation()), out and "the stairs'" or "unchanged")
    else
        goTo(-300, -278, 180)
        for _ = 1, 1500 do
            if not innerLaidOut() then break end
            coroutine.yield()
        end
        say("%s: away from the spring, its layout laid out: %s", label, tostring(innerLaidOut()))
    end
    game.call._gameFlagSet(166)
    say("%s: flag 166 set: %s", label, tostring(game.call._gameFlagChk(166)))
    if retake then
        goTo(-300, -278, 180, 30)
        local inside = waitVariation(1, 900)
        say("%s: at the hall's door: variation %d (%s)", label, (variation()), inside and "the interior's" or "unchanged")
    end
    goTo(-300, -368, 180)
    local l
    for _ = 1, 1800 do
        l = nearId(INNER .. "#1", -301.1, -381.5, 4)
        if l and l.resident then break end
        coroutine.yield()
    end
    check(label .. ": the reward's lightning HOME_ITEM2_LIGHTNING laid out", l and l.resident,
        l and string.format("%s at (%.2f, %.2f, %.2f)", l.kind, l.x, l.y, l.z) or
        ("absent; spring layout laid out " .. tostring(innerLaidOut())))
    if not (l and l.resident) then return false end
    -- the reward's item joins the game's item group once its appearance has played; the player is put on it
    local items = {}
    for t = 1, 2400 do
        items = objects.group(struct.address(cell.gcGlobalVar, "itemObjGroup"))
        if #items > 0 then break end
        coroutine.yield()
    end
    local ip = items[1] and objPos(items[1])
    say("%s: item group %d member(s)%s", label, #items, ip and string.format(", the first at (%.2f, %.2f, %.2f)", ip.x,
        ip.y, ip.z) or "")
    if not ip then return false end
    -- The reward's appearance is the game's own camera animation: while it runs the game mode's demo bit is set and the
    -- pad does not drive the player, so a press then is lost. Up to 900 ticks for it to start, then for it to end.
    local t0, set, clear = tick, nil, nil
    for _ = 1, 900 do
        if u32("__gameMode") & 1 == 1 then set = tick break end
        coroutine.yield()
    end
    if set then
        for _ = 1, 1800 do
            if u32("__gameMode") & 1 == 0 then clear = tick break end
            coroutine.yield()
        end
    end
    say("%s: the appearance's camera %s", label, set and string.format("held the pad from tick +%d to %s", set - t0,
        clear and string.format("+%d", clear - t0) or "the end of the wait") or "did not start within 900 ticks")
    -- A press starts the take motion (SCRItemTakeBegin) within 40 ticks; nico_getOmakeItem comes later in that motion,
    -- so once it has begun the player is left alone for it rather than put back and pressed again.
    local t0, b0 = takes, takeBegins
    for _, b in ipairs({ "", "r1", "triangle", "circle", "square", "cross" }) do
        colossus.place_player(ip.x, ip.y, ip.z, 0)
        if b ~= "" then colossus.press(b, 10) end
        for _ = 1, 40 do
            if takes > t0 or takeBegins > b0 then break end
            coroutine.yield()
        end
        if takeBegins > b0 then
            for _ = 1, 600 do
                if takes > t0 then break end
                coroutine.yield()
            end
        end
        if takes > t0 then say("%s: the take began %s", label, b == "" and "on standing in it" or ("on pressing " .. b)) end
        if takes > t0 or takeBegins > b0 then break end
    end
    say("%s: findNearestObject3D ran %d times, SCRItemTakeBegin %d", label, nearestRuns, takeBegins)
    if takes > t0 then return true end
    if takes == t0 then
        -- the take motion's own two requests, as its control mode makes them (test aid)
        local pl = objects.group(struct.address(cell.gcGlobalVar, "playerGroup"))[1]
        colossus.place_player(ip.x, ip.y, ip.z, 0)
        wait(5)
        aidTake = true
        game.call.SCRItemTakeBegin(pl)
        wait(60)
        game.call.SCRItemTakeEnd(pl)
        for _ = 1, 120 do
            if takes > t0 then break end
            coroutine.yield()
        end
        say("%s: the take requested through SCRItemTakeBegin/End (aid): takes %d", label, takes - t0)
        if takes > t0 then
            local p = player()
            say("%s: the take began with the player at (%.2f, %.2f, %.2f)", label, p.x, p.y, p.z)
            return true
        end
    end
    local p = player()
    say("%s: no take; player at (%.2f, %.2f, %.2f) mode %s", label, p.x, p.y, p.z, tostring(p.mode))
    return false
end

local function rewardRows()
    say("STEP 1: a time attack's reward, taken at the spring")
    for row = 17, 32 do
        local ok, err = pcall(placed.hide, INNER .. "#" .. row)
        if not ok then check("hide " .. INNER .. "#" .. row .. " before it is made", false, tostring(err)) end
    end
    for pass = 1, 2 do
        local label = pass == 1 and "first take" or "second take"
        local m0, d0 = made, deleted
        local began = take(label, pass == 2)
        check(label .. ": the game's take began (nico_getOmakeItem)", began, "takes " .. takes)
        if not began then return end
        local o
        for _ = 1, 1800 do
            if made > m0 then o = takeObject() end
            if o then break end
            coroutine.yield()
        end
        check(label .. ": the take object made by nico_CreatePlayerGetItemObject", o ~= nil,
            string.format("calls %d", made - m0))
        if not o then return end
        say("%s: %s %s kind %s at (%.2f, %.2f, %.2f) hidden %s shown %s", label, o.id, o.object, o.kind, o.x, o.y, o.z,
            tostring(o.hidden), tostring(o.shown))
        check(label .. ": listed as the script's row, hidden, its access switch off", o.script and o.hidden and not o.shown)
        wait(20)
        local again = takeObject()
        check(label .. ": still hidden 20 ticks on", again and not again.shown, again and ("shown " .. tostring(again.shown)) or "gone")
        if pass == 2 and again then
            local n = placed.restore(again.id)
            wait(2)
            local r = takeObject()
            check("restored while made: shown again", n == 1 and r and r.shown and not r.hidden,
                string.format("%d restored, shown %s", n, r and tostring(r.shown) or "gone"))
        end
        for _ = 1, 1800 do
            if deleted > d0 then break end
            coroutine.yield()
        end
        say("%s: nico_delOmakeItem %d; take object listed after: %s", label, deleted - d0, tostring(takeObject() ~= nil))
        wait(120)
    end
end

local function stages(fy)
    say("STEP 2: the waves' stage")
    local s0 = placed.stage_at(-97.41, -151.66)
    local s2 = placed.stage_at(-303.48, -96.51)
    local sh = placed.stage_at(-300, -306)
    say("stage_at: shore wave of STAGE_F4_0 %s, shore wave of STAGE_F4_2 %s, the hall %s", tostring(s0), tostring(s2),
        tostring(sh))
    check("stage_at answers the hall's piece", sh ~= nil)
    local okName, errName = pcall(placed.add, { object = "WAVE_LWS", part = "WAVE_B", stage = "STAGE_F4_2", x = -300,
        y = fy, z = -306 })
    check("a ground piece's name is refused (the game names no such stage)", not okName, tostring(errName))
    if not s2 then return end
    local ok, id = pcall(placed.add, { object = "WAVE_LWS", part = "WAVE_B", stage = s2, x = -300, y = fy, z = -306 })
    check("add WAVE_LWS with stage " .. tostring(s2), ok, tostring(id))
    if not ok then return end
    local a = waitAdded(id)
    wait(30)
    local o = nearId(id, -300, -306)
    check("the waves stand in the hall", a and a.placed and o and o.resident,
        a and string.format("kind %s area %s placed %s state %s error %s", a.kind, a.area, tostring(a.placed), a.state,
            a.error) or "absent")
    placed.restore(id)
    wait(60)
end

local function companions(fy)
    say("STEP 4: a character with the rows the layout makes on it")
    local ok, id = pcall(placed.add, { object = "GIRL_A", x = -300, y = fy, z = -320, rot = { 0, 180, 0 }, companions = true })
    check("add GIRL_A", ok, tostring(id))
    if not ok then return end
    local a = waitAdded(id)
    wait(60)
    check("the girl stands with her head and hair rows", a and a.placed and a.companions == 2,
        a and string.format("placed %s companions %d state %s error %s", tostring(a.placed), a.companions, a.state,
            a.error) or "absent")
    local ok2, id2 = pcall(placed.add, { object = "GIRL_A", x = -300, y = fy, z = -328 })
    local b = ok2 and waitAdded(id2)
    check("without companions her row alone", b and b.placed and b.companions == 0,
        b and string.format("companions %d", b.companions) or tostring(id2))
    local ok3, id3 = pcall(placed.add, { object = "CHECK_NML", x = -300, y = fy, z = -336 })
    local c = ok3 and waitAdded(id3)
    say("the altar CHECK_NML: placed %s companions %s", c and tostring(c.placed) or "-", c and tostring(c.companions) or "-")
    wait(120)
    local n = placed.restore()
    say("restored %d", n)
    wait(60)
end

local function shore()
    say("STEP 3: the waves added at the shore")
    local x, z = -303, -118
    local g = placed.ground(x, z, 200)
    colossus.place_player(x, g or -95, z, 180)
    say("player at the shore (%.2f, %s, %.2f)", x, f(g), z)
    local resident
    for t = 1, 900 do
        if t % 300 == 0 then
            local p = player()
            local c = struct.address(cell.gcGlobalVar, "cameraPos")
            say("shore wait %d: player (%.2f, %.2f, %.2f) mode %s ground %s camera (%.2f, %.2f, %.2f)", t, p.x, p.y, p.z,
                tostring(p.mode), f(placed.ground(x, z, 200)), mem.read_f32(c), mem.read_f32(c + 4), mem.read_f32(c + 8))
        end
        for _, o in ipairs(placed.near(-303.48, -96.51, 12)) do
            if o.id:match("^STAGE_F4_2#") then resident = o end
        end
        if resident then break end
        coroutine.yield()
    end
    say("the stream laid out the waves' stage STAGE_F4_2: %s; stage_at here %s",
        resident and string.format("%s %s", resident.id, resident.object) or "not laid out", tostring(placed.stage_at(x, z)))
    local ok, id = pcall(placed.add, { object = "WAVE_LWS", part = "WAVE_B", x = -290, y = -100, z = -100,
        rot = { 0, -190, 0 } })
    check("add WAVE_LWS with no stage at the shore", ok, tostring(id))
    if not ok then return end
    local a = waitAdded(id)
    wait(30)
    local o = nearId(id, -290, -100)
    local okShore = a and a.placed and o and o.resident and a.kind == "script animation"
    local detail = a and string.format("kind %s area %s state %s error %s", a.kind, a.area, a.state, a.error) or "absent"
    if resident then
        check("the added waves stand at the shore", okShore, detail)
    else
        say("the added waves at the shore (their stage not streamed): %s", detail)
    end
    wait(120)
    local n = placed.restore()
    say("restored %d", n)
end

local function run()
    waitPlay()
    placed.watch(true)
    local deathCell = mem.cell_info("playerEnableDeath").address
    say("death cell %d; off for the teleports", mem.read_u32(deathCell))
    mem.write_u32(deathCell, 0)
    local p = player()
    say("STAGE in-play tick=%d player (%.1f, %.1f, %.1f)", tick, p.x, p.y, p.z)
    for _ = 1, 3600 do
        if #placed.near(-313.95, -303, 3) > 0 then break end
        coroutine.yield()
    end
    wait(120)
    placed.watch(false)
    local fy = placed.ground(-300, -330, 30) or 9.62
    local ok, err = pcall(rewardRows)
    if not ok then check("step 1 ran", false, tostring(err)) end
    placed.restore()
    ok, err = pcall(stages, fy)
    if not ok then check("step 2 ran", false, tostring(err)) end
    ok, err = pcall(companions, fy)
    if not ok then check("step 4 ran", false, tostring(err)) end
    ok, err = pcall(shore)
    if not ok then check("step 3 ran", false, tostring(err)) end
    say("test aid: the take requested through SCRItemTakeBegin/End: %s", tostring(aidTake))
    say("STAGE done tick=%d fails=%d", tick, fails)
end

local co = coroutine.create(run)
mod.on_tick(function()
    tick = tick + 1
    if coroutine.status(co) ~= "suspended" then return end
    local ok, err = coroutine.resume(co)
    if not ok then say("STAGE failed: %s", tostring(err)) end
end)
