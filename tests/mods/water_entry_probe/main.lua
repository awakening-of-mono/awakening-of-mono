-- Headless test of what picks the water entry's sound rows and the swim effect rows,
-- from a New Game. Each stage logs "STAGE <name>". Every walk of the anime-table event walker (charaGeometryStepBridge,
-- pre and post) is logged as one "TREE <place> <phase>" line per distinct tree with its count: each node's sheet type,
-- its ref and record, the entry a condition list or random list took. Each condition / random list met is dumped once
-- ("LIST"): every entry's control rows (kind, limits, mask, value, invert) and the record it kicks. The player's fall
-- and water fields are logged on the first ticks of each fall ("FALL"). Places: GAME (Pelagia's lake, dropped 30 over
-- it), ON (a 30 x 30 body with bed = "lake", 4 over its square's highest ground, dropped 30 over it), and the plan's
-- extra places (data/plan.json: "places", and "falls", the falls at each place, default 1).
-- Test aids: colossus.place_player (held over each place, then let fall) and colossus.sticks; nothing else.
local tick = 0
local LAKE_X, LAKE_Z, LAKE_Y = -900, -1500, 11.08 -- Pelagia's lake

local function say(fmt, ...)
    log.info(string.format("[water-entry] " .. fmt, ...))
end
local function stage(name)
    say("STAGE %s tick=%d", name, tick)
end
local function hex(v)
    if type(v) ~= "number" then return tostring(v) end
    return string.format("%08x", math.floor(v) & 0xffffffff)
end
local function addr(v)
    if type(v) == "number" then return v end
    if v == nil then return 0 end
    return struct.address(v)
end

local plan = json.load("plan.json") or {}

local UNDEF = nil
do
    local info = mem.cell_info("DldSysUndefSymbol")
    if info ~= nil then
        local ok, v = pcall(mem.read_u32, info.address)
        if ok then UNDEF = v end
    end
end

local function cstr(p)
    if type(p) ~= "number" or p < 0x10000 then return nil end
    local ok, s = pcall(function()
        local t = {}
        for k = 0, 47 do
            local c = mem.read_u8(p + k)
            if c == 0 then break end
            if c < 32 or c > 126 then return nil end
            t[#t + 1] = string.char(c)
        end
        return table.concat(t)
    end)
    return ok and s or nil
end

-- A packed back-reference: the record it names and the record's sheet type (0, 0 for none).
local function deref(ref)
    local ok, cur, typ = pcall(function()
        local w = mem.read_u32(ref)
        local back = w & 0x3FFFF
        if back == 0 then return 0, 0 end
        local base = mem.read_u32(ref - back)
        if base == 0 or base == UNDEF then return 0, 0 end
        local t = mem.read_u32(base + 8)
        local rs = mem.read_u32(t + 0xC)
        return mem.read_u32(base + 0x10) + ((w >> 18) & 0xFFF) * rs, t
    end)
    if ok then return cur, typ end
    return 0, 0
end
local typeNames = {}
local function typeName(t)
    if t == 0 then return "-" end
    if typeNames[t] == nil then typeNames[t] = cstr(mem.read_u32(t)) or ("type" .. hex(t)) end
    return typeNames[t]
end

-- a condition list's control rows, as CheckControlDef walks them (0x30 a row, ended by kind 1)
local function rowsText(rows)
    if rows == 0 then return "none" end
    local out = {}
    for r = 0, 15 do
        local a = rows + r * 0x30
        local kind = mem.read_u32(a)
        if kind == 1 then break end
        local mlo, mhi = mem.read_u32(a + 0x18), mem.read_u32(a + 0x1C)
        local vlo = mem.read_u32(a + 0x20)
        local s = string.format("kind %02x [%g, %g]", kind, mem.read_f32(a + 4), mem.read_f32(a + 0xC))
        if mlo ~= 0 or mhi ~= 0 then
            s = s .. string.format(" mask %08x%08x value %08x invert %d", mhi, mlo, vlo, mem.read_u32(a + 0x28))
        end
        out[#out + 1] = s
    end
    if #out == 0 then return "always" end
    return table.concat(out, ", ")
end

local listed = {}
local function dumpList(kind, list)
    if list == 0 or listed[list] then return end
    listed[list] = true
    for k = 0, 31 do
        local e = list + k * 8
        if kind == "cond" then
            local rows = deref(e)
            if rows == 0 then break end
            local child, ct = deref(e + 4)
            say("LIST %s entry %d: %s -> %s %s", hex(list), k, rowsText(rows), typeName(ct), hex(child))
        else
            local child, ct = deref(e)
            if child == 0 then break end
            say("LIST %s entry %d: weight %g -> %s %s", hex(list), k, mem.read_f32(e + 4), typeName(ct), hex(child))
        end
    end
end

local place, phaseName = "init", "init"
local trees = {}
local depth, parts, lists, open = 0, nil, {}, {}
local function finishTree()
    local key = table.concat(parts, " ")
    trees[key] = (trees[key] or 0) + 1
end

-- the object whose table the walk runs for: ExecAnimeTableInfo's objHandle (a motion's events) or ExecEff's obj
-- (an effect kicked by script or layout; 0: at the camera)
local playerObj, agroObj = 0, 0
local rootObj, rootVia = nil, nil
local function who(obj)
    if obj == nil then return "?" end
    if obj == 0 then return "camera" end
    if obj == playerObj then return "player" end
    if obj == agroObj then return "agro" end
    local ok, s = pcall(function()
        local cc = addr(game.call.GetCharacterClass(obj))
        local lc = addr(game.call.GetLayoutClass(obj))
        local p = mem.read_u32(lc + 0x134)
        return string.format("obj %s chartype %s at %.0f,%.0f,%.0f", hex(obj),
            cc ~= 0 and tostring(mem.read_u16(cc + 0x370)) or "-", mem.read_f32(p), mem.read_f32(p + 4),
            mem.read_f32(p + 8))
    end)
    return ok and s or ("obj " .. hex(obj))
end
hook.add("ExecAnimeTableInfo", function(a)
    rootObj, rootVia = addr(a.objHandle), "anim"
end, function() rootObj, rootVia = nil, nil end)
hook.add("ExecEff", function(a)
    rootObj, rootVia = addr(a.obj), "eff"
end, function() rootObj, rootVia = nil, nil end)

hook.add("charaGeometryStepBridge", function(a)
    local node = math.floor(a.nodeArg) & 0xFFFFFFFF
    if depth == 0 then
        parts, lists = {}, {}
        parts[1] = "[" .. tostring(rootVia) .. " " .. who(rootObj) .. "]"
    end
    local cur, t = deref(node)
    local tn = typeName(t)
    local s = string.rep(">", depth) .. tn .. "@" .. hex(node)
    -- the entry of the enclosing list this node is (a condition entry's child ref is the entry + 4)
    local up = lists[depth]
    if up ~= nil and node >= up.list and node < up.list + 0x100 then
        s = s .. string.format("[e%d]", (node - up.list) // 8)
    end
    s = s .. "=" .. hex(cur)
    if tn:find("condition") then
        dumpList("cond", cur)
        lists[depth + 1] = { list = cur }
    elseif tn:find("random") then
        dumpList("random", cur)
        lists[depth + 1] = { list = cur }
    elseif tn == "eff-def" and cur ~= 0 then
        -- EffKind: the child at +4, the focus at +8, the condition at +0x28
        local cond, ctp = deref(cur + 0x28)
        local child, chtp = deref(cur + 4)
        s = s .. string.format("{cond %s %s child %s %s}", typeName(ctp), hex(cond), typeName(chtp), hex(child))
    end
    parts[#parts + 1] = s
    depth = depth + 1
    open[depth] = #parts
end, function(a, r)
    local i = open[depth]
    if parts ~= nil and i ~= nil and parts[i] ~= nil then
        parts[i] = parts[i] .. ((type(r) == "number" and r ~= 0) and "+" or "-")
    end
    depth = depth - 1
    if depth <= 0 then
        depth = 0
        if parts ~= nil then finishTree() end
        parts = nil
    end
end)

local acc = {}
local function bump(key)
    acc[key] = (acc[key] or 0) + 1
end
hook.observe("sePlay", function(cs)
    for i = 1, #cs do bump("sePlay " .. hex(cs[i].soundID)) end
end)
hook.observe("SequenceKickSE", function(cs)
    for i = 1, #cs do bump("SequenceKickSE node " .. hex(cs[i].node) .. " ret " .. (cs[i].ret ~= 0 and 1 or 0)) end
end)
-- an SE record's flags (+8: bits 0..4 the voice, 5..11 the volume, 14..15 the tick, 16..17 the emitter test) and its
-- emitter's voice id, as sePlay3D reads them
local function seText(node)
    local ok, s = pcall(function()
        local flags = mem.read_u32(node + 8)
        local em = deref(node + 4)
        local vid = "-"
        if em ~= 0 then vid = hex(mem.read_u32(mem.read_u32(em + 0x1C) + 4)) end
        return string.format("flags %08x emitter %s voiceId %s", flags, hex(em), vid)
    end)
    return ok and s or "?"
end
hook.observe("sePlay3D", function(cs)
    for i = 1, #cs do
        local h = addr(cs[i].soundHandle)
        bump("sePlay3D " .. hex(h) .. " " .. seText(h) .. " ret " .. (cs[i].ret ~= 0 and 1 or 0))
    end
end)
hook.observe("animeTableKickEffKind", function(cs)
    for i = 1, #cs do bump("animeTableKickEffKind node " .. hex(cs[i].node) .. " ret " .. hex(cs[i].ret)) end
end, 1024)

local function flush(phase, ticks)
    local keys = {}
    for k in pairs(trees) do keys[#keys + 1] = k end
    table.sort(keys)
    for _, k in ipairs(keys) do say("TREE %s %s x%d: %s", place, phase, trees[k], k) end
    keys = {}
    for k in pairs(acc) do keys[#keys + 1] = k end
    table.sort(keys)
    for _, k in ipairs(keys) do say("CALLS %s %s: %s x%d", place, phase, k, acc[k]) end
    say("END %s %s: %d ticks", place, phase, ticks)
    trees, acc = {}, {}
end

local function playerCC()
    local ok, v = pcall(function() return addr(game.call.GetCharacterClass(game.call.GAMEUTIL_get_player_obj())) end)
    return ok and v or 0
end
local function fallLine(i)
    local cc = playerCC()
    if cc == 0 then return end
    local x, y, z, yaw, hp, grip, mode = colossus.player()
    say("FALL %s +%d: y %.3f %s fallDistance %.3f fallDownDamage %.3f top %.3f hitGround %d hitWaterSurface %d " ..
        "waterIn %d depth %.3f intrusion %.3f surface %.3f", place, i, y, tostring(mode), mem.read_f32(cc + 0x520),
        mem.read_f32(cc + 0x51C), mem.read_f32(cc + 0x10B4), mem.read_u8(cc + 0x35D), mem.read_u8(cc + 0x361),
        mem.read_u8(cc + 0x362), mem.read_f32(cc + 0x10C4), mem.read_f32(cc + 0x10CC), mem.read_f32(cc + 0x10C8))
end

local function phase(name, n, fn)
    trees, acc = {}, {}
    phaseName = name
    local lastMode = nil
    for i = 0, n - 1 do
        if fn then fn(i) end
        coroutine.yield()
        local x, y, z, yaw, hp, grip, mode = colossus.player()
        if name == "entry" and i < 24 then fallLine(i) end
        if mode ~= lastMode then
            say("%s %s +%d: %s at %.2f,%.2f,%.2f", place, name, i, tostring(mode), x, y, z)
            lastMode = mode
        end
    end
    flush(name, n)
end

local function hold(x, y, z, n)
    for _ = 1, n do
        colossus.place_player(x, y, z, 0)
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
            return colossus.terrain(0, x, z)
        end
    end
    return nil
end

-- the fall: held 30 over the surface, then let fall (150 ticks), plan.falls times; then the stick forward (240)
local function fallSwim(x, surface, z, holdTicks)
    for k = 1, plan.falls or 1 do
        hold(x, surface + 30, z, k == 1 and holdTicks or 120)
        phase(k == 1 and "entry" or ("entry" .. k), 150)
    end
    colossus.sticks { ly = -1, ticks = 240 }
    phase("swim", 240)
end

local FIELD_X, FIELD_Z = 150, -294 -- open ground east of the shrine
local function modBodies()
    stage("mod")
    assert(goTo(FIELD_X, FIELD_Z, 1800), "no ground at the field")
    local best = nil
    for cx = FIELD_X - 30, FIELD_X + 60, 15 do
        for cz = FIELD_Z - 45, FIELD_Z + 45, 15 do
            local lo, hi, ok = 1e9, -1e9, true
            for dx = -15, 15, 5 do
                for dz = -15, 15, 5 do
                    local g = colossus.terrain(0, cx + dx, cz + dz)
                    if g then lo, hi = math.min(lo, g), math.max(hi, g) else ok = false end
                end
            end
            if ok and (best == nil or hi - lo < best.hi - best.lo) then best = { x = cx, z = cz, lo = lo, hi = hi } end
        end
    end
    assert(best, "no square with ground")
    local X, Z = best.x, best.z
    local g0 = assert(goTo(X, Z, 900), "no ground at the square")
    say("square: centre %.1f,%.1f ground %.2f, %.2f..%.2f over the 30 x 30 (colossus.terrain every 5)", X, Z, g0,
        best.lo, best.hi)
    local places = plan.places or { { name = "ON", bed = "lake", over = 4 } }
    for _, p in ipairs(places) do
        place = p.name
        stage(place)
        local surface = (p.deep and (g0 + p.deep)) or (best.hi + (p.over or 4))
        local body = { x = X, z = Z, w = p.w or 30, d = p.d or 30, y = surface, bed = p.bed }
        water.add("pond", body)
        say("%s: body surface %.2f bed %s", place, surface, tostring(p.bed))
        fallSwim(X, surface, Z, 300)
        water.remove("pond")
        hold(X, g0 + 3, Z, 60)
    end
end

local started = false
mod.on_state_loaded(function() started = true end)

local function main()
    stage("start")
    say("DldSysUndefSymbol %s", hex(UNDEF))
    while not started do coroutine.yield() end
    local steady = 0
    while steady < 300 do
        local x, y, z, yaw, hp, grip, mode = colossus.player()
        steady = (mode == "DEFAULT" and (hp or 0) > 0) and steady + 1 or 0
        coroutine.yield()
    end
    stage("in-play")
    -- a body far under the world, never answering, so the water hooks are in for the game's lake too
    water.add("hooks", { x = 0, z = 0, w = 1, d = 1, y = -5000 })
    if plan.game ~= false then
        place = "GAME"
        stage("GAME")
        fallSwim(LAKE_X, LAKE_Y, LAKE_Z, 400)
    end
    modBodies()
    water.remove("hooks")
    stage("done")
end

local co = coroutine.create(main)
mod.on_tick(function()
    tick = tick + 1
    pcall(function() playerObj = addr(game.call.GAMEUTIL_get_player_obj()) end)
    pcall(function()
        local s = agro.state()
        agroObj = s and addr(s.obj) or 0
    end)
    if coroutine.status(co) ~= "suspended" then return end
    local ok, err = coroutine.resume(co)
    if not ok then
        say("FAILED: %s", tostring(err))
        stage("failed")
    end
end)
