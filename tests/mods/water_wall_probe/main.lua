-- Headless test of climbing out of water at a wall, from a New Game.
--   LAKE: Pelagia's lake (water at y 11.08): ledges whose top stands a little above the surface beside deep water,
--         found with colossus.terrain; the player swims at each, then jumps (triangle, with R1 held, plan.ways).
--         With plan.lake_need_edge a wall the edge search finds no edge at from the water is only logged (NOEDGE).
--         Logs every mode change, the wall and edge searches' fields, the control table rows of each mode reached
--         with the mode each row leads to (TROW) and every condition set judged in a swim mode (ROWS).
--   MOD:  with plan.pit and the terrain_pit sample enabled, a mod body in its pit (floor 0, bottom -6): for each of
--         plan.climb_surfaces the swimmer dropped at the pit's wall jumps with R1 to hang, then tries each stick
--         direction and a jump from the hang until it stands on the floor; for plan.pit_surfaces it swims at the
--         wall from 6 away as at the lake.
-- Each stage logs "STAGE <name>".
local KIND = { [0x01]="End", [0x02]="ParentPlaneSlope", [0x03]="ParentPlaneSlopeAverage", [0x04]="ParentColAttr", [0x05]="GroundVelocityDeltaDirX", [0x06]="GroundVelocityDeltaDirY", [0x07]="GroundVelocityDeltaDirZ", [0x08]="GroundVelocityDirX", [0x09]="GroundVelocityDirY", [0x0A]="GroundVelocityDirZ", [0x0B]="GroundVelocityDeltaLen", [0x0C]="GroundSpeed", [0x0D]="GroundVelocityHeading", [0x0E]="LocalGroundVelocityX", [0x0F]="LocalGroundVelocityY", [0x10]="LocalGroundVelocityZ", [0x11]="WindOnPlane", [0x12]="WindHeading", [0x13]="NegLocalWindX", [0x14]="NegLocalWindY", [0x15]="NegLocalWindZ", [0x16]="ParentPlaneUpwardEdgeSlope", [0x17]="ParentPlaneUpperPlaneSlope", [0x18]="ParentUpperPlaneAttr", [0x19]="ParentEdgeEffectiveHeight", [0x1A]="ParentEdgeSide", [0x1B]="EdgeHeight", [0x1C]="UpperPlaneSlope", [0x1D]="EdgeEffectiveHeight", [0x22]="VColDistance", [0x23]="VColPlaneAttr", [0x24]="VColTurnYAngle", [0x25]="VColPlaneSlope", [0x26]="HColFound", [0x27]="HColAttr", [0x28]="HColSlope", [0x2D]="NipPlaneDistance", [0x2E]="NipPlaneSlope", [0x32]="VColControlMode", [0x33]="HColControlMode", [0x36]="ControlMode", [0x37]="ScriptSwitch", [0x38]="ScriptCtrlKey", [0x3A]="LostGround", [0x3B]="FallDownDamage", [0x3C]="DownAngleXZ", [0x3D]="DownAngleYZ", [0x3E]="FallDistance", [0x40]="StickLength", [0x41]="TurnYAngle", [0x42]="StickX", [0x43]="StickY", [0x44]="StickStableFrames", [0x46]="HasControlledTarget", [0x47]="ControlTargetControlMode", [0x48]="ControlledTargetAttr", [0x49]="ControlledTargetControlMode", [0x4A]="MotionSpeedAtMax", [0x4B]="MotionSpeedAtMin", [0x4C]="RelationAttr", [0x4D]="ParentPlaneTurnYAngle", [0x4E]="SlopeUpwardAngleAverage", [0x4F]="ChainFound", [0x50]="WaterSurfaceDamage", [0x51]="WaterDepth", [0x52]="WaterIntrusion", [0x53]="TiltAngle", [0x54]="CurAnimation", [0x55]="SubAnimation", [0x56]="ControlTargetAnimation", [0x57]="DamageSheetType", [0x58]="DamageSurfaceAttr", [0x59]="DamageAngleXZ", [0x5A]="DamageAngleYZ", [0x62]="GameClearCount", [0x63]="AreaExist", [0x67]="JumpPressed", [0x68]="JumpHeldTime", [0x69]="JumpReleased", [0x6C]="HorseCallPressed", [0x6D]="HorseCallHeldTime", [0x6E]="HorseCallReleased", [0x6F]="L3Pressed", [0x70]="L3HeldTime", [0x71]="L3Released", [0x72]="R3Pressed", [0x73]="R3HeldTime", [0x74]="R3Released", [0x82]="GrabHeldTime", }
local tick = 0
local plan = json.load("plan.json") or {}
local WATER_Y = 11.08

local function say(fmt, ...)
    log.info(string.format("[wall-probe] " .. fmt, ...))
end
local function stage(name)
    say("STAGE %s tick=%d", name, tick)
end
local function wait(n)
    for _ = 1, n do coroutine.yield() end
end

local cc = nil
local function findPlayer()
    local g = cell.gcGlobalVar
    local obj = game.call.SCRGetFirstObj(struct.address(g, "playerGroup"))
    if obj == nil or obj == 0 then return nil end
    cc = struct.ScriptCharObj(obj).scriptCharacter20.character70
    return cc
end
local function player()
    local x, y, z, yaw, hp, grip, mode = colossus.player()
    return { x = x, y = y, z = z, yaw = yaw, mode = mode, hp = hp }
end
local function isSwim(m)
    return m == "SWIM" or m == "SWIM_MOVE" or m == "SWIM_DASH"
end
-- out of the water onto the top: no swim, jump or fall mode, no water, the root above the surface (held 30 ticks)
local function isAir(m)
    return m == "JUMP_WATER" or m == "JUMP" or m == "FALL" or m == "RUN_FALL" or m == "TUMBLE_FALL"
end

local function cstr(a)
    if a == 0 or a == nil then return nil end
    local ok, s = pcall(function()
        local t = {}
        for i = 0, 63 do
            local b = mem.read_u8(a + i)
            if b == 0 then break end
            if b < 32 or b > 126 then return nil end
            t[#t + 1] = string.char(b)
        end
        return #t > 0 and table.concat(t) or nil
    end)
    return ok and s or nil
end
local function sheetRec(ref)
    local w = mem.read_u32(ref)
    local back, index = w & 0x3FFFF, (w >> 18) & 0xFFF
    if back == 0 then return nil end
    local head = mem.read_u32(ref - back)
    if head == 0 or head == 0xFFFFFFFF then return nil end
    local tt = mem.read_u32(head + 8)
    return mem.read_u32(head + 0x10) + index * mem.read_u32(tt + 0xC), head, index
end
local function ctrlRows(row)
    local out = {}
    for _ = 1, 32 do
        local kind = mem.read_u32(row)
        if kind == 1 then break end
        out[#out + 1] = string.format("%s(0x%02x) lo %.3f hi %.3f mask %08x%08x cmp %08x%08x inv %d",
            KIND[kind] or "kind", kind, mem.read_f32(row + 4), mem.read_f32(row + 0xC), mem.read_u32(row + 0x1C),
            mem.read_u32(row + 0x18), mem.read_u32(row + 0x24), mem.read_u32(row + 0x20), mem.read_u32(row + 0x28))
        row = row + 0x30
    end
    return out
end
local function modeNow()
    local ok, _, _, _, _, _, _, m = pcall(colossus.player)
    return ok and m or "?"
end

-- the control tables of the swim modes (and of each mode reached from them), once each
local tables, followAll = {}, false
hook.observe("collisionSubtaskDispatch", function(calls)
    if cc == nil then return end
    local me = struct.address(cc)
    for i = 1, #calls do
        if calls[i].charClass == me then
            local m = modeNow()
            if isSwim(m) or followAll then
                pcall(function()
                    local headRec = mem.read_u32(struct.address(cc, "controlMode"))
                    if headRec == 0 or tables[headRec] then return end
                    tables[headRec] = true
                    local rows, head = sheetRec(headRec)
                    if not rows then return end
                    local count = mem.read_u32(head + 0xC)
                    local tname = cstr(mem.read_u32(head)) or string.format("%08x", head)
                    say("TABLE %08x %s: %d rows, in mode %s", headRec, tname, count, m)
                    for r = 0, math.min(count, 96) - 1 do
                        local row = rows + r * 16
                        local cond = sheetRec(row)
                        local hrec, hhead, hidx = sheetRec(row + 8)
                        local flag = sheetRec(row + 4)
                        -- row +12: the mode the row leads to (a control mode record; its rows' sheet names it)
                        local okt, tn = pcall(function()
                            local mrec = sheetRec(row + 12)
                            if not mrec then return "-" end
                            local _, th = sheetRec(mrec)
                            return th and (cstr(mem.read_u32(th)) or string.format("%08x", th)) or
                                string.format("%08x", mrec)
                        end)
                        local target = " -> " .. (okt and tn or "?")
                        say("TROW %s[%d] handler %08x (sheet %s[%s]) code %08x flag %s%s", m, r, hrec or 0,
                            hhead and (cstr(mem.read_u32(hhead)) or string.format("%08x", hhead)) or "-",
                            tostring(hidx), hrec and mem.read_u32(hrec + 4) or 0,
                            flag and string.format("bit %d type %d", mem.read_u32(flag + 4), mem.read_u32(flag + 8))
                                or "-", target)
                        if cond and mem.read_u32(cond) ~= 1 then
                            for _, line in ipairs(ctrlRows(cond)) do say("TROW     %s", line) end
                        end
                    end
                end)
            end
        end
    end
end, 64)

-- every condition set judged in a swim mode: how often, how often it passed
local sets, order = {}, {}
hook.observe("CheckControlDef", function(calls)
    if cc == nil then return end
    local m = modeNow()
    if not isSwim(m) then return end
    local me = struct.address(cc)
    for i = 1, #calls do
        local c = calls[i]
        if c.cc == me then
            local row = sheetRec(c.childRef)
            if row then
                local s = sets[row]
                if not s then
                    s = { row = row, rows = ctrlRows(row), modes = {}, pass = 0, n = 0 }
                    sets[row] = s
                    order[#order + 1] = s
                end
                s.n = s.n + 1
                if c.ret ~= nil and c.ret ~= 0 and c.ret ~= false then s.pass = s.pass + 1 end
                s.modes[m] = (s.modes[m] or 0) + 1
            end
        end
    end
end, 4096)
local function dumpSets(label)
    for _, s in ipairs(order) do
        local ms = {}
        for k, n in pairs(s.modes) do ms[#ms + 1] = k .. ":" .. n end
        table.sort(ms)
        say("ROWS %s %08x judged %d passed %d in %s", label, s.row, s.n, s.pass, table.concat(ms, " "))
        for _, r in ipairs(s.rows) do say("ROW   %s", r) end
    end
    sets, order = {}, {}
end

local function fields(label)
    local p = player()
    local e = cc.vColEdgeSearch
    say("%s: pos %.2f,%.2f,%.2f yaw %.1f mode %s waterIn %d surf %.3f depth %.3f intr %.3f | vCol linked %d dist %.3f "
        .. "slope %.1f attr %s | edge found %d height %.3f eff %.3f dist %.3f upper %d | hCol linked %d dist %.3f | "
        .. "wallA %d wallB %d vWallFinder %d fitVWall %d hitGround %d cm %08x", label, p.x, p.y, p.z, p.yaw, p.mode,
        cc.waterIn, cc.waterSurfaceY, cc.waterDepth, cc.waterIntrusion, cc.vColFindInfo.linked, cc.vColDistance,
        cc.vColPlaneSlopeDegree, string.format("%x", cc.vColPlaneAttr), e.found, e.edgeHeight, e.edgeEffectiveHeight,
        e.edgeDistance, e.hasUpperPlane, cc.hColFindInfo.linked, cc.hColDistance, cc.climbableWallA, cc.climbableWallB,
        cc.xzVWallFinderEnable, cc.xzFitVWallFinderEnable, cc.hitGround,
        mem.read_u32(struct.address(cc, "controlMode")))
    return p
end

local function hold(x, y, z, yaw, n)
    for _ = 1, n do
        colossus.place_player(x, y, z, yaw)
        coroutine.yield()
    end
end

-- The stick is the camera's: forward heads where the camera looks. calibrate() finds that heading and which way a
-- stick to the right turns the swimmer; steer() then points the stick so the swimmer heads yaw.
local function wrap(a)
    while a > 180 do a = a - 360 end
    while a < -180 do a = a + 360 end
    return a
end
local cal = { sign = 1, theta = 0 }
local function calibrate()
    colossus.sticks { ly = -1, ticks = 40 }
    wait(40)
    local c = player().yaw
    colossus.sticks { lx = 1, ticks = 40 }
    wait(40)
    local r = player().yaw
    cal.sign = wrap(r - c) >= 0 and 1 or -1
    cal.theta = 90
    say("calibrate: stick forward heads %.1f, right %.1f (sign %d)", c, r, cal.sign)
end
local function steer(yaw, ticks)
    -- the camera's heading now: the swimmer's heading less the stick's angle
    local c = player().yaw - cal.sign * cal.theta
    cal.theta = cal.sign * wrap(yaw - c)
    local t = math.rad(cal.theta)
    colossus.sticks { lx = math.sin(t), ly = -math.cos(t), ticks = ticks }
end

-- swim at a wall from (x, z) heading yaw: settle, calibrate the stick, swim to the wall, then at the wall press jump
-- (alone, then with R1 held through the jump). out(p) says whether the player has left the water onto the top.
local function attempt(label, x, surface, z, yaw, out, needEdge)
    local result = "stayed in the water"
    for _, how in ipairs(plan.ways or { "triangle+r1", "triangle" }) do
        hold(x, surface + 1.5, z, yaw, 30)
        local last = nil
        for i = 0, 120 do
            local p = player()
            if p.mode ~= last then fields(string.format("%s %s settle +%d", label, how, i)) end
            last = p.mode
            coroutine.yield()
        end
        calibrate()
        -- swim to the wall: until the swimmer stops moving along yaw
        local fx, fz = math.sin(math.rad(yaw)), math.cos(math.rad(yaw))
        local best, still = -1e9, 0
        for i = 0, 400 do
            if i % 10 == 0 then steer(yaw, 12) end
            local p = player()
            local along = p.x * fx + p.z * fz
            if along > best + 0.02 then best, still = along, 0 else still = still + 1 end
            if p.mode ~= last or i % 40 == 0 then fields(string.format("%s %s to the wall +%d", label, how, i)) end
            last = p.mode
            if still > 40 then break end
            coroutine.yield()
        end
        fields(string.format("%s %s at the wall", label, how))
        if needEdge and cc.vColEdgeSearch.found == 0 then
            say("NOEDGE %s: the edge search finds no edge from the water at the wall", label)
            return false
        end
        followAll = true
        local grab = how:find("r1", 1, true) ~= nil
        colossus.press(how, 8)
        local outAt, modes, onTop = nil, {}, 0
        local hangAt = nil
        for i = 0, 600 do
            if i % 10 == 0 then steer(yaw, 12) end
            if i == 8 and grab then colossus.press("r1", 300) end
            local p = player()
            if p.mode == "HANG" and not hangAt then
                hangAt = i
                colossus.press("r1", 400)
                say("HANG %s %s at +%d: the stick at the wall, R1 held", label, how, i)
            end
            if hangAt and i == hangAt + 150 and p.mode == "HANG" then
                say("HANG %s %s at +%d: still hanging; jump from the hang, R1 held", label, how, i)
                colossus.press("triangle+r1", 8)
            end
            if hangAt and i == hangAt + 158 then colossus.press("r1", 240) end
            if p.mode ~= last then modes[#modes + 1] = p.mode .. "@" .. i end
            if p.mode ~= last or i % 20 == 0 then fields(string.format("%s %s +%d", label, how, i)) end
            last = p.mode
            onTop = out(p) and onTop + 1 or 0
            if not outAt and onTop >= 30 then outAt = i - 29 end
            if outAt and i > outAt + 90 then break end
            if not hangAt and not outAt and i > 420 then break end
            coroutine.yield()
        end
        followAll = plan.follow_all == true
        colossus.sticks { ly = 0, ticks = 1 }
        colossus.press("r1", 0)
        local p = fields(string.format("%s %s end", label, how))
        say("MODES %s %s: %s", label, how, table.concat(modes, " "))
        if outAt then
            result = string.format("out by %s at +%d, standing at %.2f,%.2f,%.2f mode %s", how, outAt, p.x, p.y, p.z,
                p.mode)
            if not plan.all_ways then break end
            say("RESULT %s (%s): %s", label, how, result)
        end
    end
    say("RESULT %s: %s", label, result)
    dumpSets(label)
    return true
end

-- ------------------------------------------------ LAKE
local LX0, LX1, LZ0, LZ1 = -985, -736, -1652, -1343
local function lakeWalls()
    stage("lake")
    hold(-900, 40, -1500, 0, 400)
    local heights = {}
    local step = 2
    local n = 0
    for x = LX0, LX1, step do
        local col = {}
        heights[x] = col
        for z = LZ0, LZ1, step do
            col[z] = colossus.terrain(0, x, z)
            n = n + 1
        end
        colossus.place_player(-900, 40, -1500, 0)
        coroutine.yield()
    end
    -- a ledge: a top 0.25..2.0 above the water, deep water (bed 2.5 under the surface or more) 4 away
    local cands = {}
    local dirs = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } }
    for x = LX0 + 4, LX1 - 4, step do
        for z = LZ0 + 4, LZ1 - 4, step do
            local h = heights[x][z]
            if h and h > WATER_Y + 0.05 and h < WATER_Y + 2.0 then
                for _, d in ipairs(dirs) do
                    local dx, dz = x + d[1] * 6, z + d[2] * 6
                    local hd = heights[dx] and heights[dx][dz]
                    local hm = heights[x + d[1] * 2] and heights[x + d[1] * 2][z + d[2] * 2]
                    if hd and hd < WATER_Y - 2.5 and hm and hm < WATER_Y - 1.0 then
                        cands[#cands + 1] = { x = x, z = z, h = h, wx = dx, wz = dz, d = d }
                    end
                end
            end
        end
    end
    say("lake: %d samples, %d ledge candidates", n, #cands)
    -- one wall in each band of height over the water: the lowest first
    table.sort(cands, function(a, b) return a.h < b.h end)
    local bands, kept = plan.lake_bands or { 0.05, 0.3, 0.6, 1.0 }, {}
    for bi, lo in ipairs(bands) do
        local hi = bands[bi + 1] or 2.0
        for _, c in ipairs(cands) do
            if c.h - WATER_Y >= lo and c.h - WATER_Y < hi then
                kept[#kept + 1] = c
                break
            end
        end
    end
    if plan.lake_spread then
        kept = {}
        for _, c in ipairs(cands) do
            if c.h - WATER_Y >= 0.3 and c.h - WATER_Y <= 1.4 then kept[#kept + 1] = c end
        end
    end
    cands = kept
    local picked = {}
    for _, c in ipairs(cands) do
        local far = true
        for _, p in ipairs(picked) do
            if math.abs(p.x - c.x) + math.abs(p.z - c.z) < (plan.lake_spread or 8) then far = false end
        end
        if far and #picked < (plan.lake_walls or 4) then picked[#picked + 1] = c end
    end
    local tested = 0
    for i, c in ipairs(picked) do
        -- the yaw facing the ledge from the water: facing (sin yaw, cos yaw)
        local yaw = math.deg(math.atan(-c.d[1], -c.d[2]))
        local row = {}
        for t = -6, 6, 1 do
            local g = colossus.terrain(0, c.x - c.d[1] * t, c.z - c.d[2] * t)
            row[#row + 1] = g and string.format("%.2f", g) or "-"
        end
        say("WALL lake%d top %.2f at %.1f,%.1f (%.2f over the water), from the water at %.1f,%.1f yaw %.0f; ground "
            .. "from 6 inland to 6 out: %s", i, c.h, c.x, c.z, c.h - WATER_Y, c.wx, c.wz, yaw, table.concat(row, " "))
        stage("lake" .. i)
        local ran = attempt("lake" .. i, c.wx, WATER_Y, c.wz, yaw, function(p)
            return not isSwim(p.mode) and not isAir(p.mode) and p.y > WATER_Y + 0.2 and cc.waterIn == 0
        end, plan.lake_need_edge)
        if ran then tested = tested + 1 end
        if tested >= (plan.lake_tested or 99) then break end
    end
end

-- ------------------------------------------------ MOD: the terrain_pit sample's pit (floor 0, bottom -6, 30 across,
-- centred on (-150, 150)); the wall at x -135 faces -x
local PIT_X, PIT_Z = -150, 150
local function goTo(x, z, maxTicks)
    for i = 1, maxTicks or 900 do
        colossus.place_player(x, 400, z, 0)
        coroutine.yield()
        if i >= 30 and colossus.terrain(0, x, z) then
            for _ = 1, 60 do
                colossus.place_player(x, 400, z, 0)
                coroutine.yield()
            end
            return colossus.terrain(0, x, z)
        end
    end
    return nil
end
-- From a hang on the pit's edge: dropped into the water beside the wall facing it, jump with R1, then each stick
-- direction in turn with R1 held, then a jump from the hang with each; until the player stands on the floor.
local function hangClimb(s)
    local label = string.format("climb%.2f", s)
    stage(label)
    local onFloor = function(p)
        return not isSwim(p.mode) and not isAir(p.mode) and p.mode ~= "HANG" and p.x > -135 and p.y > s + 0.5 and
            cc.waterIn == 0
    end
    local modes, last, result = {}, nil, "not out"
    local function watch(n, tag)
        for _ = 1, n do
            local p = player()
            if p.mode ~= last then
                modes[#modes + 1] = p.mode .. "@" .. tag
                fields(string.format("%s %s", label, tag))
            end
            last = p.mode
            if onFloor(p) then return true end
            coroutine.yield()
        end
        return false
    end
    for try = 1, 3 do
        hold(-135.9, s + 1.2, PIT_Z, 90, 30)
        watch(150, "settle")
        fields(string.format("%s try %d at the wall", label, try))
        colossus.press("triangle+r1", 8)
        watch(8, "jump")
        colossus.press("r1", 2000)
        watch(60, "jump")
        if player().mode == "HANG" then break end
    end
    if player().mode ~= "HANG" then
        say("RESULT %s: no hang; modes %s", label, table.concat(modes, " "))
        return
    end
    local dirs = { { 0, -1, "up" }, { 0, 1, "down" }, { -1, 0, "left" }, { 1, 0, "right" } }
    local out = false
    for _, d in ipairs(dirs) do
        colossus.sticks { lx = d[1], ly = d[2], ticks = 90 }
        if watch(90, "stick " .. d[3]) then out = true result = "out by the stick " .. d[3] break end
        if player().mode ~= "HANG" then break end
    end
    if not out and player().mode == "HANG" then
        for _, d in ipairs(dirs) do
            colossus.sticks { lx = d[1], ly = d[2], ticks = 150 }
            colossus.press("triangle+r1", 8)
            watch(8, "jump " .. d[3])
            colossus.press("r1", 2000)
            if watch(150, "jump " .. d[3]) then out = true result = "out by a jump from the hang, stick " .. d[3] break end
            if player().mode ~= "HANG" then break end
        end
    end
    if out then watch(90, "after") end
    colossus.press("r1", 0)
    local p = fields(label .. " end")
    say("RESULT %s: %s, at %.2f,%.2f,%.2f mode %s; modes %s", label, result, p.x, p.y, p.z, p.mode,
        table.concat(modes, " "))
end

local function pitWall()
    stage("pit")
    local g = goTo(-115, 185, 1800)
    local bottom = nil
    for _ = 1, 1200 do
        colossus.place_player(-115, (g or 0) + 1.5, 185, 0)
        bottom = colossus.terrain(0, PIT_X, PIT_Z)
        if bottom and bottom < -3 then break end
        coroutine.yield()
    end
    local row = {}
    for x = -142, -128, 1 do
        local t = colossus.terrain(0, x, PIT_Z)
        row[#row + 1] = t and string.format("%.2f", t) or "-"
    end
    say("pit: floor %s, bottom %s; ground along z %d from x -142 to -128: %s", tostring(g), tostring(bottom), PIT_Z,
        table.concat(row, " "))
    if not bottom or bottom > -3 then
        say("pit: the terrain_pit chip is not streamed in; no wall test")
        return
    end
    -- a flat open floor around the pit: the floor sampled every 5 out to 25 past the wall
    local flat = {}
    for t = 0, 25, 5 do flat[#flat + 1] = string.format("%.2f", colossus.terrain(0, -134 + t, PIT_Z) or -99) end
    say("pit: the floor beyond the wall every 5: %s", table.concat(flat, " "))
    local floorY = colossus.terrain(0, -130, PIT_Z) or 0
    for _, s in ipairs(plan.climb_surfaces or {}) do
        water.add("pit", { x = PIT_X, z = PIT_Z, w = 40, d = 26, y = s })
        wait(30)
        hangClimb(s)
        water.remove("pit")
    end
    for _, s in ipairs(plan.pit_surfaces or { -0.5, -1.0 }) do
        local label = string.format("pit%.2f", s)
        water.add("pit", { x = PIT_X, z = PIT_Z, w = 40, d = 26, y = s })
        wait(30)
        stage(label)
        say("WALL %s: surface %.2f, the floor %.2f (%.2f over the water)", label, s, floorY, floorY - s)
        attempt(label, -141, s, PIT_Z, 90, function(p)
            return not isSwim(p.mode) and not isAir(p.mode) and p.x > -135 and p.y > s + 0.2 and cc.waterIn == 0
        end)
        water.remove("pit")
    end
end

local started = false
mod.on_state_loaded(function() started = true end)
local function main()
    stage("start")
    while not started do coroutine.yield() end
    local steady = 0
    while steady < 300 do
        local ok, p = pcall(player)
        steady = (ok and p.mode == "DEFAULT" and p.hp > 0) and steady + 1 or 0
        coroutine.yield()
    end
    stage("in-play")
    assert(findPlayer(), "no player")
    followAll = plan.follow_all == true
    if plan.lake ~= false then lakeWalls() end
    if plan.pit and water ~= nil then pitWall() end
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
