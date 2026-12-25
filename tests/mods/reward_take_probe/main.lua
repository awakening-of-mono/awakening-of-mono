-- What starts a time-attack reward's take on its own, headless,
-- in the shrine after a New Game. From the disc: findNearestObject3D sets the player's script control status
-- SCRPlayerItemPickUp while an item-group member is within 1 of him; control-assign PLAYER_DEFAULT rows 83..86 (and
-- PLAYER_CROUCH 66..69) turn that status plus the action button's press (button flag bit 3) or the grab button held
-- into motion-orient keys 310 / 311, which lead to the take motion (PHMotionKind PLAYER 524, entry SCRItemTakeBegin;
-- 525, SCRItemTakeEnd, leaving SCRItemTakeDelete). Two takes, each of reward 2 (game flag 166) at the spring, each
-- once the reward's appearance camera has played (it holds the pad off the player):
--   1. the player put on the floor under the reward, left standing 120 ticks, then the action button held 10 ticks;
--   2. the flag set again, the spring's layout laid out again, the action button for 2 ticks, then (if that did not
--      start it) the grab button held 30 ticks.
-- Each take is then left alone 1800 ticks (its end and leave requests counted), then cross pressed once.
-- The action and grab buttons are read from the player's button record (processCharaCtrlMailAndMotion's ctrlMode,
-- +0x10 and +0x18, PS2 pad bit numbers). No take request is made by the probe.
-- Test aids: game flag 166 set through game.call._gameFlagSet; the player put by colossus.place_player (the start
-- point, the hall's door, the spring); his death cell (playerEnableDeath) 0. The presses are the player's own.
local tick, fails = 0, 0
local INNER = "F4_SUB_COMMON_LAYOUT_INNER"
local PAD = { [0] = "l2", "r2", "l1", "r1", "triangle", "circle", "cross", "square" }
local function say(fmt, ...)
    log.info(string.format("[reward-take] " .. fmt, ...))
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
local function addr(v)
    if type(v) == "number" then return v end
    return v and struct.address(v) or 0
end
local function u32(name)
    return mem.read_u32(mem.cell_info(name).address)
end
local function player()
    local ok, x, y, z, yaw, hp, grip, mode = pcall(colossus.player)
    if not ok then return nil end
    return { x = x, y = y, z = z, hp = hp, mode = mode }
end
local function playerObj()
    return objects.group(struct.address(cell.gcGlobalVar, "playerGroup"))[1] or 0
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
local function nearId(id, x, z, r)
    for _, o in ipairs(placed.near(x, z, r or 6)) do
        if o.id == id then return o end
    end
end
-- the player's control input record: the script control status (bit 18 SCRPlayerItemPickUp), the button flags, grab
local function ctrl()
    local cc = struct.CharacterClass(addr(game.call.GetCharacterClass(playerObj())))
    local d = cc.controlDef
    return d.scriptCtrlStatus, d.buttonFlags, d.grabHeld
end

-- ------------------------------------------------------------------ observers
local takes, made, deleted, begins, ends, dels, nearest = 0, 0, 0, 0, 0, 0, 0
local beginTick, beginMode = nil, nil
hook.observe("findNearestObject3D", function(calls) nearest = nearest + #calls end)
hook.observe("SCRItemTakeBegin", function(calls)
    begins = begins + #calls
    beginTick = tick
end)
hook.observe("SCRItemTakeEnd", function(calls) ends = ends + #calls end)
hook.observe("SCRItemTakeDelete", function(calls) dels = dels + #calls end)
hook.observe("nico_getOmakeItem", function(calls) takes = takes + #calls end)
hook.observe("nico_CreatePlayerGetItemObject", function(calls) made = made + #calls end)
hook.observe("nico_delOmakeItem", function(calls) deleted = deleted + #calls end)
local btnRec = 0
hook.observe("processCharaCtrlMailAndMotion", function(calls)
    if btnRec ~= 0 then return end
    local pl = playerObj()
    for _, c in ipairs(calls) do
        if pl ~= 0 and addr(c.objHandle) == pl and c.ctrlMode ~= 0 then btnRec = c.ctrlMode end
    end
end)

-- ------------------------------------------------------------------ the spring
local layoutsOfInner = 0
hook.observe("initstage", function(calls)
    for _, c in ipairs(calls) do
        if c.stageDataId == 377 then layoutsOfInner = layoutsOfInner + 1 end
    end
end)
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
-- The reward's appearance is the game's own camera animation: while it runs, the game mode's demo bit is set and the
-- pad does not drive the player (st_controltarget), so a press then is lost. Waited for once the reward is in the item
-- group: up to 900 ticks for the bit, then for it to clear.
local function waitAppearance(label)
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
end
local function goTo(x, z, yaw, top)
    local g = placed.ground(x, z, top or 60)
    colossus.place_player(x, (g or 10) + 0.5, z, yaw or 0)
    return g
end
-- The spring's layout (stage 377) is a sub-stage of the hall's interior variation only: the start point lets it go,
-- the flag is set, the hall lays it out again with the reward's lightning, and the reward joins the item group.
local function visit(label)
    local n0 = layoutsOfInner
    colossus.place_player(-300, 11.3, -278, 180)
    waitVariation(2, 900)
    wait(60)
    game.call._gameFlagSet(166)
    goTo(-300, -278, 180, 30)
    waitVariation(1, 900)
    goTo(-300, -368, 180, 30)
    for _ = 1, 1800 do
        if layoutsOfInner > n0 then break end
        coroutine.yield()
    end
    wait(30)
    local items = {}
    for _ = 1, 2400 do
        items = itemGroup()
        if #items > 0 then break end
        coroutine.yield()
    end
    if #items > 0 then waitAppearance(label) end
    local ip = items[1] and lcPos(items[1])
    local l = nearId(INNER .. "#1", -301.1, -381.5, 4)
    say("%s: flag 166 %s; the spring laid out %d time(s); lightning %s; item group %d%s", label,
        tostring(game.call._gameFlagChk(166)), layoutsOfInner - n0,
        l and string.format("at (%.2f, %.2f, %.2f)", l.x, l.y, l.z) or "absent", #items,
        ip and string.format(", the first at (%.2f, %.2f, %.2f)", ip.x, ip.y, ip.z) or "")
    return ip, items[1]
end

-- The player on the floor under the reward until he stands (DEFAULT): the floor's height against the item's, his
-- distance to it, and the ticks with SCRPlayerItemPickUp (bit 18) set.
local function stand(label, ip, item, n)
    local g = placed.ground(ip.x, ip.z, ip.y + 3)
    colossus.place_player(ip.x, (g or ip.y) + 0.3, ip.z, 180)
    local steady, set, minD, maxD = 0, 0, 99, 0
    for _ = 1, 600 do
        coroutine.yield()
        local p = player()
        steady = (p and p.mode == "DEFAULT") and steady + 1 or 0
        if steady >= 30 then break end
    end
    for _ = 1, n do
        coroutine.yield()
        local st = ctrl()
        if (st >> 18) & 1 == 1 then set = set + 1 end
        local pp, q = lcPos(playerObj()), lcPos(item)
        if pp and q then
            local d = math.sqrt((pp.x - q.x) ^ 2 + (pp.y - q.y) ^ 2 + (pp.z - q.z) ^ 2)
            minD, maxD = math.min(minD, d), math.max(maxD, d)
        end
    end
    local p = player()
    say("%s: floor under the item %s, the item at y %.2f; player at (%.2f, %.2f, %.2f) mode %s; 3D distance to the item %.2f..%.2f; SCRPlayerItemPickUp set %d of %d ticks; findNearestObject3D %d",
        label, f(g), ip.y, p.x, p.y, p.z, p.mode, minD, maxD, set, n, nearest)
    return set
end

-- One button route: the button pressed (ticks) with the status set, then the take motion left to run.
local function route(label, button, ticks)
    local b0, t0, m0, e0, d0, x0 = begins, takes, made, ends, dels, deleted
    beginTick = nil
    local st, flags, grab = ctrl()
    local driven = struct.CharacterClass(addr(game.call.GetCharacterClass(playerObj()))).controlDef.playerControlled
    local start = tick
    colossus.press(button, ticks)
    local flagSeen, grabSeen = false, false
    for _ = 1, ticks + 30 do
        coroutine.yield()
        local _, fl, gh = ctrl()
        flagSeen = flagSeen or (fl >> 3) & 1 == 1
        grabSeen = grabSeen or gh ~= 0
        if begins > b0 then break end
    end
    for _ = 1, 600 do
        if begins > b0 then break end
        coroutine.yield()
    end
    check(string.format("%s: %s %s for %d ticks with the status set (bit 18 %d before)", label,
        button == "" and "nothing" or "pressed", button, ticks, (st >> 18) & 1),
        begins > b0, string.format("SCRItemTakeBegin %d (%s ticks after the press); button flag bit 3 seen %s, grab held seen %s; the pad drove him at the press %d",
            begins - b0, beginTick and tostring(beginTick - start) or "-", tostring(flagSeen), tostring(grabSeen), driven))
    if begins == b0 then return false end
    -- the take left alone: the motion's end (SCRItemTakeEnd), its leave (SCRItemTakeDelete); the player's mode logged
    local modes, last = {}, nil
    for _ = 1, 1800 do
        if deleted > x0 and dels > d0 then break end
        local p = player()
        if p and p.mode ~= last then
            modes[#modes + 1] = string.format("%s@%d", p.mode, tick - start)
            last = p.mode
        end
        coroutine.yield()
    end
    say("%s: left alone 1800 ticks: SCRItemTakeEnd %d, nico_getOmakeItem %d, take object made %d, SCRItemTakeDelete %d, nico_delOmakeItem %d; player modes %s",
        label, ends - e0, takes - t0, made - m0, dels - d0, deleted - x0, table.concat(modes, " > "))
    if dels == d0 then
        -- a message waiting for the player: cross pressed once
        colossus.press("cross", 10)
        for _ = 1, 600 do
            if deleted > x0 and dels > d0 then break end
            local p = player()
            if p and p.mode ~= last then
                modes[#modes + 1] = string.format("%s@%d", p.mode, tick - start)
                last = p.mode
            end
            coroutine.yield()
        end
        say("%s: after cross pressed: SCRItemTakeDelete %d, nico_delOmakeItem %d; player modes %s", label, dels - d0,
            deleted - x0, table.concat(modes, " > "))
    end
    return true
end

local function run()
    waitPlay()
    local deathCell = mem.cell_info("playerEnableDeath").address
    local deathOn = mem.read_u32(deathCell)
    mem.write_u32(deathCell, 0)
    say("STAGE in-play tick=%d", tick)
    for _ = 1, 3600 do
        if #placed.near(-313.95, -303, 3) > 0 then break end
        coroutine.yield()
    end
    wait(120)
    local action, grab = -1, -1
    if btnRec ~= 0 then action, grab = mem.read_u32(btnRec + 0x10), mem.read_u32(btnRec + 0x18) end
    say("button record 0x%08x: action button bit %d (%s), grab button bit %d (%s), jump %d, attack %d", btnRec, action,
        PAD[action] or "?", grab, PAD[grab] or "?", btnRec ~= 0 and mem.read_u32(btnRec + 8) or -1,
        btnRec ~= 0 and mem.read_u32(btnRec + 0xC) or -1)

    -- 1. standing alone, then the action button
    local ip, item = visit("first visit")
    check("first visit: the reward in the item group", ip ~= nil)
    if ip then
        local b0 = begins
        local set = stand("first take, standing", ip, item, 120)
        check("first take: standing on the reward alone starts nothing", begins == b0,
            string.format("SCRItemTakeBegin %d", begins - b0))
        check("first take: SCRPlayerItemPickUp set while he stands on it", set > 0)
        route("first take", PAD[action] or "circle", 10)
    end

    -- 2. the flag set again: a short press of the action button, then the grab button held
    ip, item = visit("second visit")
    check("second visit: the reward back in the item group", ip ~= nil)
    if ip then
        stand("second take, standing", ip, item, 30)
        if not route("second take", PAD[action] or "circle", 2) then
            route("second take", PAD[grab] or "r1", 30)
        end
    end
    mem.write_u32(deathCell, deathOn)
    placed.restore()
    say("test aids used: game flag 166 set through game.call._gameFlagSet; the player put by colossus.place_player; playerEnableDeath 0")
    say("STAGE done tick=%d fails=%d", tick, fails)
end

local co = coroutine.create(run)
mod.on_tick(function()
    tick = tick + 1
    if coroutine.status(co) ~= "suspended" then return end
    local ok, err = coroutine.resume(co)
    if not ok then say("STAGE failed: %s", tostring(err)) end
end)
