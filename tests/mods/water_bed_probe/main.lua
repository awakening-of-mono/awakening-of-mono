-- Headless test of a water body's bed = "lake", from a New Game. Each stage logs
-- "STAGE <name>"; each phase logs one "BED <place> <phase>" line per call key with its count, so Pelagia's lake (GAME)
-- and a mod body on flat open ground without (OFF) and with (ON) the lake bed can be compared phase by phase:
--   entry  the fall into the water, 150 ticks; swim  the stick forward, 240; bed  held on the bed 18.39 under the
--   surface, 200; wade  (OFF, ON) a body 0.4 over the ground, the stick forward, 240; dry  the body gone, 120.
-- AOM_DIAG_WATER=1 logs the SE and effect condition lists whose rows read a surface's MATERIAL ([water] rows:).
local tick = 0
local LAKE_X, LAKE_Z, LAKE_Y = -900, -1500, 11.08 -- Pelagia's lake
local BED_X, BED_Y, BED_Z = -895, -7.31, -1522     -- its deepest bed sampled (18.39 under the surface)

local function say(fmt, ...)
    log.info(string.format("[water-bed] " .. fmt, ...))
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
obs("sePlay", function(c) return hex(c.soundID) end)
obs("SequenceKickSE", function(c) return "node " .. hex(c.node) end)
obs("SequenceKickParticle", function(c) return "particle " .. hex(c.particleId) end)
obs("create_and_boot_particle_geodisp", function(c) return "node " .. hex(c.node) end)
obs("animeTableKickEffKind", function(c) return "node " .. hex(c.node) .. " ret " .. (num(c.ret) ~= 0 and 1 or 0) end)
obs("animeTableKickSECondKind", function(c) return "node " .. hex(c.node) .. " ret " .. (num(c.ret) ~= 0 and 1 or 0) end)
obs("animeTablePickEffCondKind", function(c) return "node " .. hex(c.node) .. " ret " .. hex(c.ret) end)

local function sampleTick()
    local a = game.call.getPlayerLastAttrStatus()
    if type(a) == "number" then
        local i = math.tointeger(a) or math.floor(a)
        bump(string.format("ground attr %016x (& 0x7c00 = %04x)", i, i & 0x7c00))
    end
end

local function flush(place, phase, ticks)
    local keys = {}
    for k in pairs(acc) do keys[#keys + 1] = k end
    table.sort(keys)
    for _, k in ipairs(keys) do say("BED %s %s: %s x%d", place, phase, k, acc[k]) end
    say("BED %s %s: %d ticks", place, phase, ticks)
    if water ~= nil and place ~= "GAME" then water.state() end
    acc = {}
end

local function player()
    local x, y, z, yaw, hp, grip, mode = colossus.player()
    return { x = x, y = y, z = z, mode = mode, hp = hp }
end

local function phase(place, name, n, fn)
    flush(place, "before-" .. name, 0)
    local lastMode = nil
    for i = 0, n - 1 do
        if fn then fn(i) end
        coroutine.yield()
        sampleTick()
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

-- the game's names of the MATERIAL values (collisionMaterialNames, a table of string pointers)
local function materialNames()
    local info = mem.cell_info("collisionMaterialNames")
    if info == nil then return end
    for _, v in ipairs({ 6, 17, 18 }) do
        local p = mem.read_u32(info.address + v * 4)
        local s = {}
        for k = 0, 31 do
            local c = mem.read_u8(p + k)
            if c == 0 then break end
            s[#s + 1] = string.char(c)
        end
        say("MATERIAL %d (0x%04x) = %s", v, v << 10, table.concat(s))
    end
end

local FIELD_X, FIELD_Z = 150, -294 -- open ground east of the shrine
local function modBodies()
    stage("mod")
    assert(goTo(FIELD_X, FIELD_Z, 1800), "no ground at the field")
    -- the flattest 30 x 30 square near the field (colossus.terrain every 5), as water_fx_probe takes it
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
    for _, place in ipairs({ "OFF", "ON" }) do
        local bed = place == "ON" and "lake" or nil
        stage(place)
        local surface = best.hi + 4
        water.add("pond", { x = X, z = Z, w = 30, d = 30, y = surface, bed = bed })
        hold(X, surface + 30, Z, 300)
        phase(place, "entry", 150)
        colossus.sticks { ly = -1, ticks = 240 }
        phase(place, "swim", 240)
        water.add("pond", { x = X, z = Z, w = 30, d = 30, y = g0 + 18.39, bed = bed })
        phase(place, "bed", 200, function() colossus.place_player(X, g0 + 1, Z, 0) end)
        -- shallows: 0.4 over the ground where the player starts, so he wades (waterDepth under 0.7)
        local gw = colossus.terrain(0, X, Z) or g0
        water.add("pond", { x = X, z = Z, w = 60, d = 60, y = gw + 0.4, bed = bed })
        hold(X, gw + 2, Z, 60)
        colossus.sticks { ly = -1, ticks = 240 }
        phase(place, "wade", 240)
        water.remove("pond")
        hold(X, g0 + 3, Z, 120)
        phase(place, "dry", 120)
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
    materialNames()
    -- a body far under the world, never answering, so the water hooks (and the diagnostics' row listing) are in
    water.add("hooks", { x = 0, z = 0, w = 1, d = 1, y = -5000 })
    stage("GAME")
    hold(LAKE_X, LAKE_Y + 30, LAKE_Z, 400)
    phase("GAME", "entry", 150)
    colossus.sticks { ly = -1, ticks = 240 }
    phase("GAME", "swim", 240)
    phase("GAME", "bed", 200, function() colossus.place_player(BED_X, BED_Y + 1, BED_Z, 0) end)
    modBodies()
    water.remove("hooks")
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
