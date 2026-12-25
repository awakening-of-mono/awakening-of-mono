-- Headless test of the horse follow-ups:
-- Agro ridden on the field east of the shrine (a kick every 20 ticks, stick forward; then stick left from a stand and
-- at a walk), then into a mod arena (stage 221's END_HOME_PLAYABLE1, horse = true) and ridden there the same way;
-- data/plan.json {"box": true} also rides the box mount (box_mount's group in this folder's groups/) through its turns.
-- Every control mode change of the mount is logged with its motion ("MODE"), and the rows of the walking mode with
-- their conditions and CheckControlDef's answer ("ROW", "COND") once a kick has reached her there; turns log the
-- object's yaw beside the motion's root direction (character class +0x490, "TURN"). Her script data mode and its
-- transition table ("SMODE", "ORIENT"), the ride's two links ("LINKS") and her player control mode tests ("PMCHECK")
-- are logged per place; {"turns": false} rides only the gallops. Test aids: colossus.place_player,
-- agro.place, arena.place_player, colossus.press, colossus.sticks. Nothing tops up grip or life.
-- In play, not the title's attract demo (whose player also stands in DEFAULT): the game clock runs, the demo bit is
-- clear.
local function inPlay()
    return mem.read_u32(mem.cell_info("vschedGameTimeExec").address) == 1 and
        mem.read_u32(mem.cell_info("__gameMode").address) & 1 == 0
end
local plan = json.load("plan.json") or {}
local tick = 0

local function say(fmt, ...)
    log.info(string.format("[horse-probe] " .. fmt, ...))
end
local function stage(name)
    say("STAGE %s tick=%d", name, tick)
end
local function wait(n)
    for _ = 1, n do coroutine.yield() end
end
local function player()
    local x, y, z, yaw, hp, grip, mode = colossus.player()
    return { x = x, y = y, z = z, yaw = yaw, mode = mode, hp = hp }
end
local function dist(a, b)
    return math.sqrt((a.x - b.x) ^ 2 + (a.z - b.z) ^ 2)
end
local function addr(v)
    if type(v) == "number" then return v end
    if v == nil then return 0 end
    return struct.address(v)
end
local function cstr(p)
    if p < 0x10000 then return "" end
    local ok, s = pcall(function()
        local t = {}
        for i = 0, 63 do
            local b = mem.read_u8(p + i)
            if b == 0 then break end
            t[#t + 1] = string.char(b)
        end
        return table.concat(t)
    end)
    return ok and s or ""
end
-- A packed sheet reference (BackRef: back offset in bits 0-17, record index in bits 18-29) to its record.
local function resolve(ref)
    local ok, a = pcall(function()
        local tag = mem.read_u32(ref)
        local back = tag & 0x3FFFF
        if back == 0 then return 0 end
        local base = mem.read_u32(ref - back)
        if base == 0 or base == 0xFFFFFFFF then return 0 end
        local rs = mem.read_u32(mem.read_u32(base + 8) + 0xC)
        return mem.read_u32(base + 0x10) + ((tag >> 18) & 0xFFF) * rs
    end)
    return ok and a or 0
end
local function refCount(ref)
    local ok, n = pcall(function()
        local tag = mem.read_u32(ref)
        local back = tag & 0x3FFFF
        if back == 0 then return 0 end
        local base = mem.read_u32(ref - back)
        return base ~= 0 and mem.read_u32(base + 0xC) or 0
    end)
    return ok and n or 0
end
local function horseCC()
    local a = agro.state()
    if not a then return 0, 0 end
    return addr(game.call.GetCharacterClass(a.obj)), a.obj
end
local function motionName(obj)
    local an = addr(game.call.GetAnimationClass(obj))
    if an == 0 then return "?" end
    local kind = mem.read_u32(an)
    if kind == 0 then return "-" end
    local res = resolve(kind + 0x50)
    return res ~= 0 and cstr(mem.read_u32(res)):gsub("^anim/", ""):gsub("%.anb$", "") or "?"
end
local function quatYaw(q)
    local x, y, z, w = mem.read_f32(q), mem.read_f32(q + 4), mem.read_f32(q + 8), mem.read_f32(q + 12)
    return math.deg(math.atan(2 * (x * z + w * y), 1 - 2 * (x * x + y * y)))
end

-- ------------------------------------------------ the control mode watch
local where = "start"
local lastMode = nil
local modeTicks = {}
local function watchMode()
    local cc, obj = horseCC()
    if cc == 0 then return end
    local m = mem.read_u32(cc + 0x750)
    if m ~= lastMode then
        local a = agro.state()
        say("MODE %s tick %d: 0x%x -> 0x%x (%d rows), motion %s, gait %.3f, speed %.3f, ground 0x%08x%08x", where,
            tick, lastMode or 0, m, refCount(m), motionName(obj), mem.read_f32(cc + 0x1DC), a.speed,
            mem.read_u32(cc + 0x694), mem.read_u32(cc + 0x690))
        lastMode = m
    end
    modeTicks[m] = (modeTicks[m] or 0) + 1
end
local function scriptDefLine(sd)
    if sd == 0 then return "none" end
    local lab = mem.read_u32(sd)
    return string.format("0x%x '%s' bit %d mode %d", sd, cstr(lab), mem.read_u32(sd + 4), mem.read_u32(sd + 8))
end
-- Every row of the mount's current control mode: its conditions, its script control def, its kind and target, and
-- what CheckControlDef answers now (the class's own control block, cc+0x760, as the input).
local function dumpRows(label)
    local cc, obj = horseCC()
    if cc == 0 then return end
    local m = mem.read_u32(cc + 0x750)
    local n = refCount(m)
    local row = resolve(m)
    local status = mem.read_u32(cc + 0x760 + 0x1C0)
    local statusHi = mem.read_u32(cc + 0x760 + 0x1C4)
    say("ROWS %s %s: mode 0x%x, %d rows at 0x%x, scriptCtrlStatus 0x%08x%08x, motion %s", where, label, m, n, row,
        statusHi, status, motionName(obj))
    for i = 0, n - 1 do
        local r = row + 16 * i
        local okc, res = pcall(game.call.CheckControlDef, obj, cc, cc + 0x760, r)
        say("ROW %s %s %d: check %s, script %s, kind 0x%x, target 0x%x", where, label, i,
            okc and tostring(res) or ("err " .. tostring(res)), scriptDefLine(resolve(r + 4)), resolve(r + 8),
            resolve(r + 12))
        local c = resolve(r)
        local k = 0
        while c ~= 0 and k < 12 do
            local kind = mem.read_u32(c)
            if kind == 1 then break end
            say("COND %s %s %d.%d: kind 0x%x lo %.3f hi %.3f mask 0x%08x%08x cmp 0x%08x%08x invert %d aux 0x%x",
                where, label, i, k, kind, mem.read_f32(c + 4), mem.read_f32(c + 0xC), mem.read_u32(c + 0x1C),
                mem.read_u32(c + 0x18), mem.read_u32(c + 0x24), mem.read_u32(c + 0x20), mem.read_u32(c + 0x28),
                resolve(c + 0x14))
            c = c + 0x30
            k = k + 1
        end
    end
end

-- ------------------------------------------------ who slows her: the slow-down bit's writers, the forced slow-down,
-- the pad's neutral answer and the ground the decision reads, counted per ride
local watch = { slow = 0, slowSpeed = {}, setBit = {}, neutral = 0, calls = 0, ground = {}, bitOn = 0, bitOff = 0 }
local function resetWatch()
    watch = { slow = 0, slowSpeed = {}, setBit = {}, neutral = 0, calls = 0, ground = {}, bitOn = 0, bitOff = 0 }
end
hook.observe("charaAIActionForceSlowDown", function(calls)
    for _, c in ipairs(calls) do
        watch.slow = watch.slow + 1
        watch.slowSpeed[string.format("%.3f", c.speedThreshold)] = true
    end
end)
hook.observe("CharaCtrlSetScriptCtrlStatus", function(calls)
    for _, c in ipairs(calls) do
        watch.setBit[c.key] = (watch.setBit[c.key] or 0) + 1
    end
end)
pcall(hook.add, "isPadNeutral", nil, function(_, r)
    watch.calls = watch.calls + 1
    if r ~= 0 then watch.neutral = watch.neutral + 1 end
end)
local inDecision = false
local okDec, errDec = pcall(hook.add, "charaAIActionDecision", function(args)
    inDecision = true
    watch.pre = mem.read_u32(args.work + 0x1C4)
end, function(args)
    inDecision = false
    local hi = mem.read_u32(args.work + 0x1C4)
    if (hi & 0x80000) ~= 0 then watch.bitOn = watch.bitOn + 1 else watch.bitOff = watch.bitOff + 1 end
    if watch.pre and (watch.pre & 0x80000) == 0 and (hi & 0x80000) ~= 0 then watch.raised = (watch.raised or 0) + 1 end
end)
say("decision hook: %s %s", tostring(okDec), tostring(errDec))
pcall(hook.add, "nico_GetGeometryPointerAttr", nil, function(_, r)
    if inDecision then watch.ground[string.format("0x%x", r)] = (watch.ground[string.format("0x%x", r)] or 0) + 1 end
end)
-- The horse's script data condition that sends the slow-down key (SCRFuncConditionSendKey, the script data system):
-- each condition list it runs for a key, once, with its records (listMode, expected result, the condition
-- function's code word, its arguments).
local condSeen = {}
-- A condition list's records, and the lists their SCRConditionSubFunc records name (argCell1), to `depth` levels.
-- A record's fn is a name registry handle (0x403C0000 + 4 x the function's index).
local function condList(ref, depth)
    local rec = resolve(ref)
    local parts = {}
    local r = rec
    for _ = 1, 12 do
        if r == 0 then break end
        local fn = mem.read_u32(r + 8)
        if fn == 0 then break end
        local sub = mem.read_u32(r + 0x44)
        local inner = ""
        if depth > 0 and sub ~= 0 and (fn - 0x403C0000) // 4 == 4370 then
            inner = " {" .. condList(r + 0x44, depth - 1) .. "}"
        end
        parts[#parts + 1] = string.format("[mode %d expect %d fn #%d int %d %d %d float %.3f %.3f %.3f long 0x%x "
            .. "0x%x cells 0x%x 0x%x 0x%x%s]", mem.read_u32(r), mem.read_u32(r + 4), (fn - 0x403C0000) // 4,
            mem.read_u32(r + 0xC), mem.read_u32(r + 0x10), mem.read_u32(r + 0x14), mem.read_f32(r + 0x18),
            mem.read_f32(r + 0x1C), mem.read_f32(r + 0x20), mem.read_u32(r + 0x28), mem.read_u32(r + 0x30),
            mem.read_u32(r + 0x40), sub, mem.read_u32(r + 0x48), inner)
        r = r + 0x50
    end
    return string.format("list 0x%x: %s", rec, table.concat(parts, " "))
end
hook.observe("SCRFuncConditionSendKey", function(calls)
    local a = agro.state()
    for _, c in ipairs(calls) do
        local sd = resolve(c.stackRef)
        local bit = sd ~= 0 and mem.read_u32(sd + 4) or -1
        local k = string.format("%s:%x:%d", where, c.condRef, bit)
        if a and c.selfObj == a.obj and not condSeen[k] and (bit == 51 or bit == 50 or bit == 12 or bit == 26) then
            condSeen[k] = true
            say("CONDKEY %s tick %d: key bit %d '%s', %s", where, tick, bit, sd ~= 0 and cstr(mem.read_u32(sd)) or "",
                condList(c.condRef, 3))
        end
    end
end)
-- The horse's guarded function lists (SCRFuncConditionExecFunc: a condition, then a function list), once per list and
-- place, with how often each ran there: the slow-down key's list runs under one of them.
local execSeen, execCount = {}, {}
hook.observe("SCRFuncConditionExecFunc", function(calls)
    local a = agro.state()
    for _, c in ipairs(calls) do
        if a and c.selfObj == a.obj then
            local k = string.format("%s:%x", where, c.funcRef)
            execCount[k] = (execCount[k] or 0) + 1
            if not execSeen[k] then
                execSeen[k] = true
                say("EXECFN %s tick %d: functions 0x%x (first word 0x%x) under %s", where, tick, c.funcRef,
                    mem.read_u32(c.funcRef), condList(c.condRef, 2))
            end
        end
    end
end, 4096)
-- The player control mode tests her lists are guarded by (SCRConditionPlayerControlModeCheck on her own object):
-- the record each one expects, the player's control mode record then, and the answer, counted per place.
local pmName, pmCount = {}, {}
local function playerModeRec()
    local ok, v = pcall(function()
        return mem.read_u32(addr(game.call.GetCharacterClass(game.call.GAMEUTIL_get_player_obj())) + 0x750)
    end)
    return ok and v or 0
end
local pmArgs
pcall(hook.add, "SCRConditionPlayerControlModeCheck", function(args)
    pmArgs = { ctx = addr(args.ctx), ref = addr(args.packedRef) }
end, function(_, r)
    local a = agro.state()
    if not pmArgs or not a or pmArgs.ctx ~= a.obj then return end
    local k = string.format("%s:want 0x%x:have 0x%x:%s", where, resolve(pmArgs.ref), playerModeRec(), tostring(r))
    pmCount[k] = (pmCount[k] or 0) + 1
end)
local function noteModeName()
    local m = playerModeRec()
    if m ~= 0 and not pmName[m] then
        pmName[m] = player().mode
        say("PMODE 0x%x is %s (%s, tick %d)", m, pmName[m], where, tick)
    end
end
local function pmCounts(label)
    local parts = {}
    for k, n in pairs(pmCount) do
        if k:sub(1, #where + 1) == where .. ":" then parts[#parts + 1] = k:sub(#where + 2) .. " x" .. n end
    end
    table.sort(parts)
    say("PMCHECK %s %s: %s", where, label, table.concat(parts, " | "))
    for k in pairs(pmCount) do
        if k:sub(1, #where + 1) == where .. ":" then pmCount[k] = nil end
    end
end
-- Her script data mode (SCRDataCtrlWork.nowMode, an SCRModeStatus record): each change, and once per place its
-- transition table (SCRModeOrient rows: condition list, next mode, minimum lapsed time).
local lastSMode, smodeSeen, smodeTicks = nil, {}, {}
local function scriptCtrl(obj)
    local ok, w = pcall(function() return addr(game.call.GetSCRCharaAIWorkPtr(obj)) end)
    if not ok or w == 0 then return 0 end
    return (w + 19) & ~15
end
local function watchScriptMode()
    local a = agro.state()
    if not a then return end
    local sc = scriptCtrl(a.obj)
    if sc == 0 then return end
    local m = mem.read_u32(sc + 0x409C)
    smodeTicks[where .. ":" .. string.format("0x%x", m)] = (smodeTicks[where .. ":" .. string.format("0x%x", m)] or 0) + 1
    if m == lastSMode then return end
    say("SMODE %s tick %d: 0x%x -> 0x%x (next 0x%x), player %s", where, tick, lastSMode or 0, m,
        mem.read_u32(sc + 0x40A0), player().mode)
    lastSMode = m
    local k = where .. ":" .. m
    if m ~= 0 and not smodeSeen[k] then
        smodeSeen[k] = true
        local t = resolve(m + 4)
        say("SMODEDEF %s 0x%x: fix 0x%x main 0x%x enter 0x%x exit 0x%x volume 0x%x, orient table 0x%x", where, m,
            resolve(m), resolve(m + 8), resolve(m + 0x10), resolve(m + 0x1C), resolve(m + 0x28), t)
        for i = 0, 15 do
            if t == 0 then break end
            local e = t + 12 * i
            local c = resolve(e)
            if c == 0 or mem.read_u32(c + 8) == 0 then
                say("ORIENT %s 0x%x %d: end (cond 0x%x)", where, m, i, c)
                break
            end
            say("ORIENT %s 0x%x %d: -> 0x%x after %.2f when %s", where, m, i, resolve(e + 4), mem.read_f32(e + 8),
                condList(e, 2))
        end
    end
end
-- The ride's two links: her controlled target (character class +0x9A0, SCRConditionHorseRiddenOn's test) and the
-- player's control target (+0x950, GAMEUTIL_get_riding_horse_object's), logged on each change.
local lastLinks
local function watchLinks(why)
    local a = agro.state()
    if not a then return end
    local ok, line = pcall(function()
        local hcc = addr(game.call.GetCharacterClass(a.obj))
        local pobj = addr(game.call.GAMEUTIL_get_player_obj())
        local pcc = addr(game.call.GetCharacterClass(pobj))
        local hct = mem.read_u32(hcc + 0x9A0)
        local pct = mem.read_u32(pcc + 0x950)
        return string.format("her controlled target %s, player's control target %s",
            hct == a.obj and "herself" or (hct == pobj and "the player" or string.format("0x%x", hct)),
            pct == pobj and "himself" or (pct == a.obj and "her" or string.format("0x%x", pct)))
    end)
    if ok and line ~= lastLinks then
        say("LINKS %s tick %d (%s): %s", where, tick, why, line)
        lastLinks = line
    end
end
local function smodeCounts(label)
    local parts = {}
    for k, n in pairs(smodeTicks) do parts[#parts + 1] = k .. " x" .. n end
    table.sort(parts)
    say("SMODECOUNT %s: %s", label, table.concat(parts, " "))
    smodeTicks = {}
end
local function execCounts(label)
    local parts = {}
    for k, n in pairs(execCount) do
        if k:sub(1, #where + 1) == where .. ":" then parts[#parts + 1] = k:sub(#where + 2) .. ":" .. n end
    end
    say("EXECCOUNT %s %s: %s", where, label, table.concat(parts, " "))
    for k in pairs(execCount) do
        if k:sub(1, #where + 1) == where .. ":" then execCount[k] = nil end
    end
end
local function watchLine(label)
    local sp, bits, gr = {}, {}, {}
    for k in pairs(watch.slowSpeed) do sp[#sp + 1] = k end
    for k, n in pairs(watch.setBit) do bits[#bits + 1] = string.format("%s:%d", tostring(k), n) end
    for k, n in pairs(watch.ground) do gr[#gr + 1] = k .. ":" .. n end
    say("WATCH %s %s: forced slow-down %d (thresholds %s), status bits set %s, pad neutral %d of %d, slow-down bit "
        .. "after the decision %d of %d (raised by it %d), decision ground %s", where, label, watch.slow,
        table.concat(sp, " "), table.concat(bits, " "), watch.neutral, watch.calls, watch.bitOn,
        watch.bitOn + watch.bitOff, watch.raised or 0, table.concat(gr, " "))
end

-- ------------------------------------------------ riding
local function agroLine(label)
    local a = agro.state()
    if not a then
        say("%s: no mount", label)
        return nil
    end
    local p = player()
    say("%s: mount at %.2f %.2f %.2f yaw %.1f speed %.3f riding %s | player %s, %.2f away", label, a.x, a.y, a.z,
        a.yaw, a.speed, tostring(a.riding), a.player_mode, dist(a, p))
    return a
end
local function mountUp()
    for _, side in ipairs({ -1.1, 1.1, -0.8, 0.8, -1.4, 1.4 }) do
        local a = agro.state()
        local yaw = math.rad(a.yaw)
        local px, pz = a.x + side * math.cos(yaw), a.z - side * math.sin(yaw)
        colossus.place_player(px, player().y + 0.5, pz, math.deg(math.atan(a.x - px, a.z - pz)))
        wait(20)
        colossus.press("triangle", 4)
        for _ = 1, 8 do
            wait(30)
            local s = agroLine("mount side " .. side)
            if s and s.riding then return true end
        end
    end
    return false
end
local function toField()
    local fx, fz = 110, -230
    colossus.place_player(fx, (colossus.terrain(0, fx, fz) or player().y) + 1.5, fz, 90)
    wait(300)
    local best, bestYaw = 1e9, 90
    for k = 0, 15 do
        local ang = k * math.pi / 8
        local y0 = colossus.terrain(0, fx, fz)
        local worst = 0
        for d = 10, 160, 10 do
            local y1 = colossus.terrain(0, fx + d * math.sin(ang), fz + d * math.cos(ang))
            if not y0 or not y1 then worst = 1e9 break end
            worst = math.max(worst, math.abs(y1 - y0))
            y0 = y1
        end
        if worst < best then best, bestYaw = worst, math.deg(ang) end
    end
    agro.place(fx, (colossus.terrain(0, fx, fz) or player().y) + 1, fz, bestYaw)
    wait(90)
    agroLine("on the field")
    return mountUp()
end

-- Stick forward with a kick every 20 ticks for `ticks`; the rows dumped once the walking mode has a kick in it.
local function gallop(label, ticks, dump)
    resetWatch()
    colossus.sticks { lx = 0, ly = -1, ticks = ticks }
    local a0 = agro.state()
    local prev = a0
    local legs = {}
    local dumped = 0
    for i = 1, ticks // 20 do
        colossus.press("cross", 4)
        for _ = 1, 20 do
            coroutine.yield()
            watchMode()
            noteModeName()
            watchScriptMode()
            watchLinks("ride")
        end
        local a = agro.state()
        legs[#legs + 1] = string.format("%.2f", dist(a, prev))
        prev = a
        if dump and dumped < 2 and i >= 3 and i % 3 == 0 then
            dumpRows(string.format("%s +%d", label, i * 20))
            dumped = dumped + 1
        end
    end
    local a = agro.state()
    say("RIDE %s %s: %.2f in %d ticks, legs (20 ticks) %s", where, label, dist(a, a0), ticks, table.concat(legs, " "))
    watchLine(label)
    execCounts(label)
    pmCounts(label)
    smodeCounts(label)
    colossus.sticks { lx = 0, ly = 1, ticks = 400 }
    for _ = 1, 400 do
        coroutine.yield()
        watchMode()
        if agro.state().speed == 0 then break end
    end
    colossus.sticks { lx = 0, ly = 0, ticks = 60 }
    wait(60)
end

-- The stick to one side for `ticks`, from a stand (walk false) or at a walk (one kick, stick forward first).
local function turnTrace(label, lx, walk, ticks)
    local cc, obj = horseCC()
    if walk then
        colossus.sticks { lx = 0, ly = -1, ticks = 150 }
        colossus.press("cross", 4)
        wait(150)
    end
    local a0 = agro.state()
    colossus.sticks { lx = lx, ly = walk and -0.7 or 0, ticks = ticks }
    for i = 1, ticks // 6 do
        wait(6)
        watchMode()
        local a = agro.state()
        local an = addr(game.call.GetAnimationClass(obj))
        local kind = an ~= 0 and mem.read_u32(an) or 0
        local base = mem.read_u32(cc + 0x378)
        local fq = mem.read_u32(cc + 0x2D0)
        say("TURN %s %s +%d: motion %s (change turn %d), yaw %.1f, root dir %.1f (has %d), root quat %.1f, base node %d "
            .. "pose yaw %.1f, node 0 pose yaw %.1f, interp %.2f, speed %.3f", where, label, i * 6, motionName(obj),
            kind ~= 0 and (mem.read_u32(kind + 0x8C) ~ 0x80000000) - 0x80000000 or 0, a.yaw, quatYaw(cc + 0x490), mem.read_u8(cc + 0x363),
            quatYaw(cc + 0x470), base, fq ~= 0 and quatYaw(fq + 16 * base) or 0, fq ~= 0 and quatYaw(fq) or 0,
            mem.read_f32(cc + 0x724), a.speed)
    end
    local a = agro.state()
    say("TURNED %s %s: yaw %.1f -> %.1f over %d ticks, moved %.2f", where, label, a0.yaw, a.yaw, ticks, dist(a, a0))
    colossus.sticks { lx = 0, ly = 1, ticks = 200 }
    wait(200)
    colossus.sticks { lx = 0, ly = 0, ticks = 60 }
    wait(60)
end

local function rideSet(dump)
    colossus.sticks { lx = 0, ly = 0, ticks = 90 }
    wait(120)
    gallop("gallop", 400, dump)
    if plan.turns == false then return end
    turnTrace("left from a stand", -1, false, 120)
    turnTrace("right from a stand", 1, false, 120)
    turnTrace("left at a walk", -0.7, true, 120)
end

local function enterArena()
    local ok, err = arena.enter {
        stages = { 221 },
        pieces = { { object = "END_HOME_PLAYABLE1", part = "end_home_playable1" } },
        start = { x = 0, z = 0, yaw = 0 },
        horse = true,
    }
    say("arena.enter: %s %s", tostring(ok), tostring(err))
    for _ = 1, 1200 do
        coroutine.yield()
        watchLinks("enter")
        local st = arena.state()
        if st == "ready" or st == "failed" then break end
    end
    say("arena: %s", tostring(arena.state()))
    return arena.state() == "ready"
end
-- The arena's longest straight run over its lowest floor, from a grid of arena-local points.
local function lowFloorRun()
    local low
    local pts = {}
    for x = -112, 112, 16 do
        coroutine.yield()
        for z = -112, 112, 16 do
            local g = arena.ground(x, z)
            if g then
                pts[#pts + 1] = { x = x, z = z, g = g }
                if not low or g < low then low = g end
            end
        end
    end
    local best
    for _, q in ipairs(pts) do
        if math.abs(q.g - low) < 0.3 then
            coroutine.yield()
            for k = 0, 7 do
                local ang = k * math.pi / 4
                local n = 0
                for st = 8, 160, 8 do
                    local g = arena.ground(q.x + st * math.sin(ang), q.z + st * math.cos(ang))
                    if not g or math.abs(g - low) > 0.3 then break end
                    n = st
                end
                if not best or n > best.n then best = { x = q.x, z = q.z, ang = ang, n = n } end
            end
        end
    end
    return best, low
end

local function main()
    stage("start")
    local steady = 0
    while steady < 300 do
        local ok, p = pcall(player)
        local st = creatures.state()
        steady = (ok and p.mode == "DEFAULT" and p.hp > 0 and inPlay() and agro.state() ~= nil and st.active and not st.locked
            and st.areas > 0) and steady + 1 or 0
        coroutine.yield()
    end
    stage("in-play")
    agro.mount_state()  -- arms the host's AOM_HORSE_KEY_TRACE hook, when that is set
    if plan.box then
        local ok, err = pcall(agro.mount, { group = "box_mount", object = "BOXMOUNT_P", seat = "Bone_OP_g",
            gaits = { idle = "idle", walk = "walk", canter = "canter", gallop = "gallop", stop = "stop",
                turn_l = "turn_l", turn_r = "turn_r" } })
        say("agro.mount box: %s %s", tostring(ok), tostring(err))
        for _ = 1, 2400 do
            coroutine.yield()
            local m = agro.mount_state()
            if m.state == "ready" or m.state == "failed" then
                say("box mount: %s %s", m.state, tostring(m.object or m.reason))
                break
            end
        end
        where = "box-field"
        if not toField() then
            stage("failed")
            return
        end
        stage("box-mounted")
        colossus.sticks { lx = 0, ly = 0, ticks = 90 }
        wait(120)
        turnTrace("left from a stand", -1, false, 120)
        turnTrace("right from a stand", 1, false, 120)
        turnTrace("left at a walk", -0.7, true, 120)
        colossus.press("triangle", 4)
        wait(150)
        agro.unmount()
        for _ = 1, 2400 do
            coroutine.yield()
            if agro.mount_state().state == "off" then break end
        end
        wait(60)
    end
    if plan.world ~= false then
        where = "field"
        if not toField() then
            stage("failed")
            return
        end
        stage("field-mounted")
        rideSet(true)
    end
    if plan.arena ~= false then
        if not (agro.state() and agro.state().riding) then
            where = "field"
            if not toField() then
                stage("failed")
                return
            end
        end
        if not enterArena() then
            stage("failed")
            return
        end
        wait(60)
        watchLinks("entered")
        where = "arena"
        agroLine("in the arena")
        local run, low = lowFloorRun()
        if run then
            say("arena lower floor %.2f: run %d from (%.0f, %.0f) at %.0f deg", low, run.n, run.x, run.z,
                math.deg(run.ang))
            watchLinks("before place_player")
            arena.place_player(run.x, low + 0.5, run.z, math.deg(run.ang))
            watchLinks("after place_player")
            wait(60)
        end
        agroLine("arena start")
        stage("arena-ride")
        rideSet(true)
        arena.leave()
        for _ = 1, 900 do
            coroutine.yield()
            if arena.state() == "off" then break end
        end
    end
    local parts = {}
    for m, n in pairs(modeTicks) do parts[#parts + 1] = string.format("0x%x:%d", m, n) end
    say("mode ticks %s", table.concat(parts, " "))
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
