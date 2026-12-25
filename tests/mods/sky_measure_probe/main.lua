-- The sky measure probe: logs what the game has for the sky and weather at
-- two places. Run from a New Game; with --warp <colossus> it measures the shrine's plain first, then the warp's spot.
-- At each: the placed objects of the sky and weather kinds (their place against the player's), and every N ticks the
-- light, fog, clear colour and glare cells, so a clock (time of day) or a flash shows as a change.
local tick = 0

local function say(fmt, ...)
    log.info(string.format("[sky-measure] " .. fmt, ...))
end
local function wait(n)
    for _ = 1, n do coroutine.yield() end
end
local function player()
    local ok, x, y, z, yaw, hp, grip, mode = pcall(colossus.player)
    if not ok then return nil end
    return { x = x, y = y, z = z, mode = mode, hp = hp }
end
local function u32(name) return mem.read_u32(mem.cell_info(name).address) end
local function f32(name, i) return mem.read_f32(mem.cell_info(name).address + 4 * (i or 0)) end
local function steadyPlay(n, anyMode)
    local steady = 0
    while steady < n do
        local p = player()
        local playing = u32("vschedGameTimeExec") == 1 and u32("__gameMode") & 1 == 0
        steady = (playing and p and (anyMode or p.mode == "DEFAULT") and p.hp > 0) and steady + 1 or 0
        coroutine.yield()
    end
end

local SKYISH = { "SKY", "LIGHTN", "THUNDER", "RAIN", "CLOUD", "WEATHER", "ENV", "STORM", "SUN", "MOON", "WIND" }
local function skyish(o)
    local s = (o.object or "") .. " " .. (o.def or "") .. " " .. (o.part or "")
    for _, k in ipairs(SKYISH) do
        if string.find(s, k, 1, true) then return true end
    end
    return false
end

local function objects(label)
    local p = player()
    local list, more = placed.near(p.x, p.z, 4000)
    local n = 0
    for _, o in ipairs(list) do
        if skyish(o) then
            n = n + 1
            say("%s OBJ %s %s kind %q def %s part %s at (%.1f, %.1f, %.1f) player (%.1f, %.1f, %.1f) resident %s",
                label, o.id, o.object, o.kind, o.def, o.part, o.x, o.y, o.z, p.x, p.y, p.z, tostring(o.resident))
        end
    end
    say("%s %d sky/weather objects of %d near (more %s)", label, n, #list, tostring(more))
end

local function state()
    local g = ambient.get()
    local f = g.fog
    return string.format(
        "fog %d,%d,%d near %.2f far %.1f | amb %.3f,%.3f,%.3f L1 %.3f,%.3f,%.3f L1dir %.1f,%.1f | bg %d,%d,%d clear 0x%08x | flare sw %d level %.3f rgb %.3f,%.3f,%.3f | fs 0x%08x",
        f.color[1], f.color[2], f.color[3], f.near, f.far, g.light.ambient[1], g.light.ambient[2], g.light.ambient[3],
        g.light.lights[1].color[1], g.light.lights[1].color[2], g.light.lights[1].color[3], g.light.lights[1].dir[1],
        g.light.lights[1].dir[2], u32("bgColorR") & 0xFF, u32("bgColorG") & 0xFF, u32("bgColorB") & 0xFF,
        u32("screenClearColor"), u32("solarFlareSw"), f32("solarFlareSolarLevel"), f32("solarFlareColorR"),
        f32("solarFlareColorG"), f32("solarFlareColorB"), u32("fsEffectCurrent"))
end

-- n samples, every `every` ticks; logs a line when the state changes (and the first), and counts the changes.
local function watch(label, n, every)
    local last, changes = nil, 0
    for i = 1, n do
        local s = state()
        if s ~= last then
            changes = changes + (last and 1 or 0)
            say("%s t+%d %s", label, i * every, s)
            last = s
        end
        wait(every)
    end
    say("%s %d changes in %d samples of %d ticks", label, changes, n, every)
end

-- Logs each call of the functions that start a placed script animation, a glare record or a fog volume switch.
local OBSERVED = { "_SCRStartLWS", "SCRFuncStartGameObjectLWS", "SCRFuncStartGameObjectLWSCheckStatus",
    "fsEffectCreateSetScript", "SetFogColAvailableFlag", "setLightParam" }
local function observeAll(label)
    for _, name in ipairs(OBSERVED) do
        local ok, err = pcall(hook.observe, name, function(calls)
            for _, c in ipairs(calls) do
                local parts = {}
                for k, v in pairs(c) do
                    parts[#parts + 1] = string.format("%s=%s", k,
                        type(v) == "number" and string.format(math.type(v) == "integer" and "0x%x" or "%.3f", v) or tostring(v))
                end
                table.sort(parts)
                say("%s CALL tick %d %s %s", label, tick, name, table.concat(parts, " "))
            end
        end, 64)
        if not ok then say("%s observe %s refused: %s", label, name, tostring(err)) end
    end
end

local function main()
    observeAll("ALL")
    placed.watch(true)
    local p0
    repeat
        steadyPlay(120)
        p0 = player()
    until ((p0.x + 300) ^ 2 + (p0.z + 278) ^ 2) < 400 ^ 2
    say("STAGE in-play tick=%d at (%.1f, %.1f, %.1f)", tick, p0.x, p0.y, p0.z)
    local g = ambient.get()
    say("PLACE 1 area %d %s", g.area, g.square)
    objects("PLACE1")
    watch("PLACE1", 120, 30) -- one minute of play at 60 ticks a second
    placed.watch(false)
    local warped = false
    for _ = 1, 9000 do
        coroutine.yield()
        local p = player()
        if p and ((p.x - p0.x) ^ 2 + (p.z - p0.z) ^ 2) > 150 ^ 2 then
            warped = true
            break
        end
    end
    if not warped then
        say("STAGE done tick=%d (no warp)", tick)
        return
    end
    placed.watch(true)
    steadyPlay(300, true)
    wait(120)
    g = ambient.get()
    local p = player()
    say("PLACE 2 area %d %s at (%.1f, %.1f, %.1f)", g.area, g.square, p.x, p.y, p.z)
    objects("PLACE2")
    watch("PLACE2", 1800, 2) -- one minute, every other tick, to catch a flash
    objects("PLACE2-end")
    say("STAGE done tick=%d", tick)
end

local co = coroutine.create(main)
mod.on_tick(function()
    tick = tick + 1
    if coroutine.status(co) ~= "suspended" then return end
    local ok, err = coroutine.resume(co)
    if not ok then say("FAILED: %s", tostring(err)) end
end)
