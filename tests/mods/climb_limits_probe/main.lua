-- The player's climbing and standing limits as the game holds them, for tools/check_climb.py.
-- Read-only: it writes nothing to game memory.
--   CLASS: the player's CharacterClass fields the root dynamics read (init_character_obj.h copies them from the
--          player's object definition): slopeLimitAngle, fitSlopeLimit, climbWallSearchDistance, the sphere, the
--          collision filter cosines.
--   ROWS:  every condition row set CheckControlDef judges for the player (the motion graph's transitions), once,
--          with the modes it was judged in and how often it passed: the slope rows (kinds 0x02, 0x03, 0x16, 0x17,
--          0x1C, 0x25, 0x28, 0x2E) and attribute rows (0x04, 0x18, 0x23, 0x27) give the stand and grip limits.
--   MODE:  each player mode seen, with slopeLimitEnable and the parent plane's slope range in it.
-- Run it beside a mod whose pilot climbs (dip_fox with dormin_pilot).
local KIND = {
    [0x02] = "ParentPlaneSlope", [0x03] = "ParentPlaneSlopeAverage", [0x04] = "ParentColAttr",
    [0x16] = "ParentPlaneUpwardEdgeSlope", [0x17] = "ParentPlaneUpperPlaneSlope", [0x18] = "ParentUpperPlaneAttr",
    [0x19] = "ParentEdgeEffectiveHeight", [0x1A] = "ParentEdgeSide", [0x1B] = "EdgeHeight", [0x1C] = "UpperPlaneSlope",
    [0x1D] = "EdgeEffectiveHeight", [0x22] = "VColDistance", [0x23] = "VColPlaneAttr", [0x24] = "VColTurnYAngle",
    [0x25] = "VColPlaneSlope", [0x26] = "HColFound", [0x27] = "HColAttr", [0x28] = "HColSlope",
    [0x2D] = "NipPlaneDistance", [0x2E] = "NipPlaneSlope", [0x36] = "ControlMode", [0x3A] = "LostGround",
    [0x40] = "StickLength", [0x54] = "CurAnimation", [0x82] = "GrabHeldTime",
}
local tick, cc, playerObj = 0, nil, nil
local sets, order, modes = {}, {}, {}
local jumpFrom, jumpTop, jumpLogged = nil, nil, 0

local function say(fmt, ...)
    log.info(string.format("[climbprobe] " .. fmt, ...))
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

-- A BackRef word: the sheet header is back() bytes before the word, the record index() of its data.
local function resolve(ref)
    local w = mem.read_u32(ref)
    local back, index = w & 0x3FFFF, (w >> 18) & 0xFFF
    if back == 0 then return nil end
    local base = mem.read_u32(ref - back)
    if base == 0 then return nil end
    local data, ty = mem.read_u32(base + 0x10), mem.read_u32(base + 0x08)
    local size = mem.read_u32(ty + 0x04)
    return data + index * 0x30, base, index, size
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

local function playerMode()
    local ok, _, _, _, _, _, _, mode = pcall(colossus.player)
    return ok and mode or "?"
end

local function findPlayer()
    local g = cell.gcGlobalVar
    local obj = game.call.SCRGetFirstObj(struct.address(g, "playerGroup"))
    if obj == nil or obj == 0 then return nil end
    playerObj = obj
    return struct.ScriptCharObj(obj).scriptCharacter20.character70
end

local function classLine(c)
    say("CLASS slopeLimitAngle %.6f rad (%.3f deg) fitSlopeLimit %.6f climbWallSearchDistance %.4f sphere %.4f"
        .. " (local %.3f %.3f %.3f %.3f) collFilter downMoveCos %.5f normalYCos %.5f facingCos %.5f",
        c.slopeLimitAngle, c.slopeLimitAngle * 180 / math.pi, c.fitSlopeLimit, c.climbWallSearchDistance,
        c.collisionSphereRadius, c.collisionSphereLocal[0], c.collisionSphereLocal[1], c.collisionSphereLocal[2],
        c.collisionSphereLocal[3], c.collFilterDownMoveCos, c.collFilterNormalYCos, c.collFilterFacingCos)
end

local named = false
hook.observe("CheckControlDef", function(calls)
    if not named and #calls > 0 then
        named = true
        local ks = {}
        for k, v in pairs(calls[1]) do ks[#ks + 1] = tostring(k) .. "=" .. tostring(v) end
        table.sort(ks)
        say("ARGS %s", table.concat(ks, " "))
    end
    if cc == nil then return end
    local me = struct.address(cc)
    local mode = playerMode()
    for i = 1, #calls do
        local c = calls[i]
        if c.cc == me then
            local row, base, index = resolve(c.childRef)
            if row then
                local s = sets[row]
                if not s then
                    s = { row = row, name = cstr(mem.read_u32(base)) or string.format("%08x", base), index = index,
                          rows = ctrlRows(row), modes = {}, pass = 0, n = 0 }
                    sets[row] = s
                    order[#order + 1] = s
                end
                s.n = s.n + 1
                if c.ret ~= nil and c.ret ~= 0 and c.ret ~= false then s.pass = s.pass + 1 end
                s.modes[mode] = (s.modes[mode] or 0) + 1
            end
        end
    end
end, 4096)

-- The player's control mode table (collisionSubtaskDispatch, manager/collision/collision_subtask.h): cc.controlMode
-- heads a sheet of 16-byte rows (condition rows, a flag, the orientation-kind handler); each row's conditions are
-- ControlDef rows. Every table the player runs is dumped once, with each row's handler record and its sheet name.
local function sheetRec(ref)
    local w = mem.read_u32(ref)
    local back, index = w & 0x3FFFF, (w >> 18) & 0xFFF
    if back == 0 then return nil end
    local head = mem.read_u32(ref - back)
    if head == 0 or head == 0xFFFFFFFF then return nil end
    local tt = mem.read_u32(head + 8)
    return mem.read_u32(head + 0x10) + index * mem.read_u32(tt + 0xC), head, index
end
local tables = {}
hook.observe("collisionSubtaskDispatch", function(calls)
    if cc == nil then return end
    local me = struct.address(cc)
    for i = 1, #calls do
        local c = calls[i]
        if c.charClass == me then
            local ok, err = pcall(function()
                local headRec = mem.read_u32(struct.address(cc, "controlMode"))
                if headRec == 0 or tables[headRec] then return end
                local rows, head = sheetRec(headRec)
                if not rows then tables[headRec] = true return end
                local count = mem.read_u32(head + 0xC)
                local tname = cstr(mem.read_u32(head)) or string.format("%08x", head)
                tables[headRec] = true
                say("TABLE %08x %s: %d rows, in mode %s", headRec, tname, count, playerMode())
                for r = 0, math.min(count, 64) - 1 do
                    local row = rows + r * 16
                    local cond = sheetRec(row)
                    local hrec, hhead, hidx = sheetRec(row + 8)
                    local flag = sheetRec(row + 4)
                    say("TROW %s[%d] handler %08x (sheet %s[%s]) code %08x flag %s", tname, r, hrec or 0,
                        hhead and (cstr(mem.read_u32(hhead)) or string.format("%08x", hhead)) or "-", tostring(hidx),
                        hrec and mem.read_u32(hrec + 4) or 0,
                        flag and string.format("bit %d type %d", mem.read_u32(flag + 4), mem.read_u32(flag + 8)) or "-")
                    if hrec then -- a name the handler record points at, if any
                        local names = {}
                        for k = 0, 15 do
                            local okn, s = pcall(cstr, mem.read_u32(hrec + 4 * k))
                            if okn and s and #s > 2 then names[#names + 1] = k .. ":" .. s end
                        end
                        if #names > 0 then say("TROW     names %s", table.concat(names, " ")) end
                    end
                    if cond and mem.read_u32(cond) ~= 1 then
                        for _, line in ipairs(ctrlRows(cond)) do say("TROW     %s", line) end
                    end
                end
            end)
            if not ok then say("TABLE read failed: %s", tostring(err)) end
        end
    end
end, 64)

local function dump()
    for _, s in ipairs(order) do
        local ms = {}
        for m, n in pairs(s.modes) do ms[#ms + 1] = m .. ":" .. n end
        table.sort(ms)
        say("ROWS %08x sheet %s[%d] judged %d passed %d in %s", s.row, s.name, s.index, s.n, s.pass,
            table.concat(ms, " "))
        for _, r in ipairs(s.rows) do say("ROW   %s", r) end
    end
    for m, v in pairs(modes) do
        say("MODE %s ticks %d slopeLimitEnable %d..%d parent slope %.2f..%.2f attr %s", m, v.n, v.elo, v.ehi, v.slo,
            v.shi, v.attrs)
    end
end

mod.on_tick(function()
    tick = tick + 1
    if tick % 30 == 0 then -- the player object changes with each load
        local before = playerObj
        local ok, c = pcall(findPlayer)
        if ok and c then
            cc = c
            if playerObj ~= before then classLine(cc) end
        else
            cc, playerObj = nil, nil
        end
    end
    -- JUMP: how far the root rises over where it stood, and the mode it ends in (a grab from the ground's reach).
    local okp, px, py, _, _, _, _, pm = pcall(colossus.player)
    if okp and px then
        if pm == "DEFAULT" or pm == "RUN" or pm == "WALK" then
            jumpFrom, jumpTop = py, nil
        elseif pm and pm:find("JUMP", 1, true) and jumpFrom then
            jumpTop = math.max(jumpTop or py, py)
        elseif jumpTop and jumpLogged < 12 then
            jumpLogged = jumpLogged + 1
            say("JUMP rise %.3f, then %s at %.3f over the take-off", jumpTop - jumpFrom, pm, py - jumpFrom)
            jumpFrom, jumpTop = nil, nil
        end
    end
    if cc then
        local mode = playerMode()
        local v = modes[mode]
        if not v then
            v = { n = 0, elo = 99, ehi = -99, slo = 999, shi = -999, attrs = "" }
            modes[mode] = v
        end
        v.n = v.n + 1
        local e = cc.slopeLimitEnable
        v.elo, v.ehi = math.min(v.elo, e), math.max(v.ehi, e)
        local s = cc.parentPlaneSlopeDegree
        v.slo, v.shi = math.min(v.slo, s), math.max(v.shi, s)
        if #v.attrs < 60 then
            local a = string.format("%x", cc.parentColAttr & 0xFFFF)
            if not v.attrs:find(a, 1, true) then v.attrs = v.attrs .. a .. " " end
        end
    end
    if tick % 6000 == 0 then
        if cc then classLine(cc) end
        dump()
    end
end)
