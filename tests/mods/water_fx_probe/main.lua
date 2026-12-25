-- Headless test of the sounds and effects at water, from a New Game. Each stage
-- logs "STAGE <name>"; each phase logs one "FX <place> <phase>" line per call key with its count, so the game's lake
-- (GAME) and a mod body on flat open ground (MOD) can be compared phase by phase:
--   entry  the fall into the water, 150 ticks; float  held still, 150; swim  the stick forward, 300;
--   under  the player held on the bed so the game camera goes under the surface, 450; up  held above it, 150.
local tick = 0
local DEEP_Y = nil
local LAKE_X, LAKE_Z, LAKE_Y = -900, -1500, 11.08 -- Pelagia's lake
local BED_X, BED_Y, BED_Z = -895, -7.31, -1522     -- its deepest bed sampled (18.39 under the surface)

local function say(fmt, ...)
    log.info(string.format("[water-fx] " .. fmt, ...))
end
local function stage(name)
    say("STAGE %s tick=%d", name, tick)
end

local function hex(v)
    if type(v) ~= "number" then return tostring(v) end
    return string.format("%08x", math.floor(v) & 0xffffffff)
end
local function num(v)
    return type(v) == "number" and v or 0
end

-- the calls of each observed function, by key, in the phase now running
local acc = {}
local function bump(key)
    acc[key] = (acc[key] or 0) + 1
end
local function obs(name, keyOf, max)
    hook.observe(name, function(cs)
        for i = 1, #cs do bump(name .. " " .. keyOf(cs[i])) end
        if cs.dropped and cs.dropped > 0 then bump(name .. " dropped") end
    end, max or 1024)
end
local function flagsOf(node)
    if type(node) ~= "number" or node == 0 then return "-" end
    return string.format("%08x", mem.read_u32(node + 8))
end
local sePlays = {}
hook.observe("sePlay", function(cs)
    for i = 1, #cs do
        sePlays[#sePlays + 1] = string.format("sePlay %s -> %s at tick %d", hex(cs[i].soundID), hex(cs[i].ret), tick)
        bump("sePlay " .. hex(cs[i].soundID))
    end
end)
obs("sePlay3D", function(c) return "node " .. hex(c.soundHandle) .. " flags " .. flagsOf(c.soundHandle) end)
obs("seStop", function(c) return "" end)
obs("SequenceKickSE", function(c) return "node " .. hex(c.node) end)
obs("SequenceKickParticle", function(c) return "particle " .. hex(c.particleId) end)
obs("create_and_boot_particle_geodisp", function(c) return "node " .. hex(c.node) end)
obs("animeTableKickEffKind", function(c) return "node " .. hex(c.node) .. " ret " .. (num(c.ret) ~= 0 and 1 or 0) end)
obs("animeTableKickSECondKind", function(c) return "node " .. hex(c.node) .. " ret " .. (num(c.ret) ~= 0 and 1 or 0) end)
obs("soundSetRevMode", function(c) return string.format("clear %d mask %d", num(c.clear), num(c.mask)) end)
obs("updateUnderwaterAmbience", function(c) return "" end)
obs("particleCameraWaterSetup", function(c) return "mode " .. num(c.mode) end)
obs("GetWaterSurfacePositionY", function(c)
    return string.format("group %s y %.0f..%.0f ret %d", hex(c.groupId), num(c.f12), num(c.f13), num(c.ret))
end, 4096)
obs("IsWaterSurfaceExistAround", function(c)
    return string.format("group %s r %.0f ret %d", hex(c.groupId), num(c.radius), num(c.ret))
end, 4096)

-- the 3D SEs' volume over their base volume (se3DTick* write it each tick: 0.6 under water but for bit-28 nodes)
for _, n in ipairs({ "se3DTickOneShot", "se3DTickTrack", "se3DTickTrackOnce" }) do
    hook.observe(n, function(cs)
        for i = 1, #cs do
            local slot = cs[i].slot
            if type(slot) ~= "number" then slot = struct.address(slot) end
            local base, vol = mem.read_f32(slot + 24), mem.read_f32(slot + 28)
            bump(string.format("se3D vol/base %s", base > 0 and string.format("%.2f", vol / base) or "base0"))
        end
    end, 1024)
end

-- the underwater flag, the in-water SE handle's change and the particle manager's water block, per tick
local underTicks, lastUnder = 0, nil
local function fogUnder()
    local p = game.call.getFogUnderWater()
    if type(p) ~= "number" then p = struct.address(p) end
    return mem.read_u32(p)
end
local blkFound, blkY = 0, {}
local function sampleTick(place, phase)
    local a = game.call.getPlayerLastAttrStatus()
    if type(a) == "number" then bump(string.format("ground attr & 0x7c00 = %04x", math.floor(a) & 0x7c00)) end
    local u = fogUnder()
    if u ~= 0 then underTicks = underTicks + 1 end
    if u ~= lastUnder then
        say("%s %s: fogUnderWater %s -> %d at tick %d", place, phase, tostring(lastUnder), u, tick)
        lastUnder = u
    end
    local info = mem.cell_info("globalXformMatrix")
    if info ~= nil then
        local a = info.address
        local found = mem.read_u32(a + 0x80)
        if found ~= 0 then
            blkFound = blkFound + 1
            blkY[string.format("%.2f", mem.read_f32(a + 0x84))] = true
        end
    end
end

local function flush(place, phase, ticks)
    local keys = {}
    for k in pairs(acc) do keys[#keys + 1] = k end
    table.sort(keys)
    for _, k in ipairs(keys) do say("FX %s %s: %s x%d", place, phase, k, acc[k]) end
    for _, s in ipairs(sePlays) do say("FX %s %s: %s", place, phase, s) end
    local ys = {}
    for y in pairs(blkY) do ys[#ys + 1] = y end
    table.sort(ys)
    say("FX %s %s: %d ticks, fogUnderWater up %d, particle water block found %d (surface %s)", place, phase, ticks,
        underTicks, blkFound, table.concat(ys, " "))
    if water ~= nil and place == "MOD" then water.state() end
    acc, sePlays, underTicks, blkFound, blkY = {}, {}, 0, 0, {}
end

local function player()
    local x, y, z, yaw, hp, grip, mode = colossus.player()
    return { x = x, y = y, z = z, mode = mode, hp = hp }
end

-- n ticks of one phase; each tick fn(i) (may be nil) runs first
local function phase(place, name, n, fn)
    flush(place, "before-" .. name, 0)
    local lastMode = nil
    for i = 0, n - 1 do
        if fn then fn(i) end
        coroutine.yield()
        sampleTick(place, name)
        local p = player()
        if p.mode ~= lastMode then
            say("%s %s +%d: %s at %.2f,%.2f,%.2f", place, name, i, p.mode, p.x, p.y, p.z)
            lastMode = p.mode
        end
    end
    flush(place, name, n)
end

local function hold(x, y, z, n)
    for _ = 1, n do
        colossus.place_player(x, y, z, 0)
        coroutine.yield()
    end
end

local function run(place, x, z, surface, bedX, bedY, bedZ, deepen)
    stage(place)
    hold(x, surface + 30, z, 400)
    phase(place, "entry", 150)
    phase(place, "float", 150)
    colossus.sticks { ly = -1, ticks = 300 }
    phase(place, "swim", 300)
    if deepen then deepen() end
    phase(place, "under", 450, function() colossus.place_player(bedX, bedY + 1, bedZ, 0) end)
    phase(place, "up", 150, function() colossus.place_player(bedX, (deepen and DEEP_Y or surface) + 6, bedZ, 0) end)
end

local FIELD_X, FIELD_Z = 150, -294 -- open ground east of the shrine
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

local function modBody()
    stage("mod")
    assert(goTo(FIELD_X, FIELD_Z, 1800), "no ground at the field")
    -- the flattest 30 x 30 square near the field (colossus.terrain every 5)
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
    FIELD_X, FIELD_Z = best.x, best.z
    local g0 = assert(goTo(FIELD_X, FIELD_Z, 900), "no ground at the square")
    say("square: centre %.1f,%.1f ground %.2f, %.2f..%.2f over the 30 x 30 (colossus.terrain every 5)", FIELD_X,
        FIELD_Z, g0, best.lo, best.hi)
    local surface = best.hi + 4
    water.add("pond", { x = FIELD_X, z = FIELD_Z, w = 30, d = 30, y = surface })
    DEEP_Y = g0 + 18.39
    run("MOD", FIELD_X, FIELD_Z, surface, FIELD_X, g0, FIELD_Z, function()
        -- as deep as the lake's bed under its surface, so the camera goes under the same way
        water.add("pond", { x = FIELD_X, z = FIELD_Z, w = 30, d = 30, y = DEEP_Y })
    end)
    water.remove("pond")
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
    flush("shrine", "idle", 0)
    run("GAME", LAKE_X, LAKE_Z, LAKE_Y, BED_X, BED_Y, BED_Z, nil)
    modBody()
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
