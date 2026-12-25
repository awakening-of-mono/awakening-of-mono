-- The sound probe: measures the game's music and ambient sound and proves a look's
-- music, fight_music and sound and the music table against the game's own BGM state (its stream channels, their
-- tracks and volumes, the packages standing), headless. Run from a New Game. At the shrine (no warp): the game's state
-- at the shrine and on the field east of it, then music.play / music.stop, a look's sound (one stream, a square's set,
-- none), a zone entered and left, and cutscene steps. With --warp valus (landing before the probe's check at in-play +
-- 900 ticks): the game's fight music as the fight starts, held back by a look's music, swapped by fight_music.
local tick = 0

local function say(fmt, ...)
    log.info(string.format("[sound-probe] " .. fmt, ...))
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
local function steadyPlay(n, anyMode)
    local steady = 0
    while steady < n do
        local p = player()
        local playing = u32("vschedGameTimeExec") == 1 and u32("__gameMode") & 1 == 0
        steady = (playing and p and (anyMode or p.mode == "DEFAULT") and p.hp > 0) and steady + 1 or 0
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
            local y = colossus.terrain(0, x, z)
            if y then
                colossus.place_player(x, y + 1.5, z, 0)
                return y
            end
        end
    end
    return nil
end

local fails = 0
local function check(label, ok, detail)
    if not ok then fails = fails + 1 end
    say("%s: %s%s", label, ok and "PASS" or "FAIL", detail and (" (" .. detail .. ")") or "")
end

-- The state on one line: each channel, each stream slot, the packages, the layers.
local function line(g)
    local parts = {}
    for i, c in ipairs(g.channels) do
        if c.state == 0 then
            parts[#parts + 1] = string.format("ch%d free", i)
        else
            parts[#parts + 1] = string.format("ch%d st%d p%d %s/%s vol %.2f->%.2f step %.3f%s", i, c.state, c.priority,
                c.track, c.by, c.volume, c.target, c.step, c.ambient and " AMB" or "")
        end
    end
    for i, s in ipairs(g.streams) do
        if s.state ~= 0 then
            parts[#parts + 1] = string.format("slot%d st%d %s vol %.2f", i, s.state, s.track, s.volume)
        end
    end
    for _, p in ipairs(g.packages) do
        parts[#parts + 1] = string.format("pkg %s %s %s [%s]", p.kind, p.name, p.square, table.concat(p.tracks, ","))
    end
    parts[#parts + 1] = string.format("layers music %s:%s sound %s:%s fight %s play %s", g.music_layer, g.music,
        g.sound_layer, g.sound, g.fight_music, g.play)
    return table.concat(parts, " | ")
end
local function report(label)
    local g = music.get()
    say("%s: %s", label, line(g))
    return g
end
local function chanBy(g, by, track)
    for _, c in ipairs(g.channels) do
        if c.state ~= 0 and (by == nil or c.by == by) and (track == nil or c.track == track) then return c end
    end
    return nil
end
local function ambientChan(g)
    for _, c in ipairs(g.channels) do
        if c.state ~= 0 and c.ambient then return c end
    end
    return nil
end
local function streamOf(g, track)
    for _, s in ipairs(g.streams) do
        if s.state ~= 0 and s.track == track then return s end
    end
    return nil
end
-- Ticks until f(music.get()) holds (up to n), or nil.
local function untilState(n, f)
    for i = 0, n do
        if f(music.get()) then return i end
        coroutine.yield()
    end
    return nil
end
-- n ticks of the state, logged every `every` ticks.
local function watch(n, every, label)
    for i = 0, n - 1 do
        if i % every == 0 then report(string.format("%s +%d", label, i)) end
        coroutine.yield()
    end
end

local FIELD_X, FIELD_Z = 150, -294 -- open ground east of the shrine (area 44)

local function shrinePart()
    -- A: the game's own at the shrine, then on the field
    watch(600, 120, "A shrine, the game's")
    assert(goTo(FIELD_X, FIELD_Z, 3600), "no ground at the field spot")
    steadyPlay(60)
    watch(900, 150, "A field, the game's")
    local g0 = report("A field")
    local gameAmb = ambientChan(g0)
    check("the game plays an ambient stream on the field", gameAmb ~= nil and gameAmb.by == "ambient",
        gameAmb and gameAmb.track or "none")

    -- music.play with a 2 s fade in, then music.stop over 1 s
    music.play("M14B_01", { fade = 2 })
    local t = untilState(600, function(g) return chanBy(g, "mod", "M14B_01") ~= nil end)
    check("music.play: a mod channel plays M14B_01", t ~= nil, string.format("after %s ticks", tostring(t)))
    local vols = {}
    for i = 1, 150 do
        local c = chanBy(music.get(), "mod", "M14B_01")
        if i % 15 == 0 then vols[#vols + 1] = c and string.format("%.2f", c.volume) or "-" end
        coroutine.yield()
    end
    say("music.play: volume every 15 ticks: %s", table.concat(vols, " "))
    local g = report("music.play")
    local c = chanBy(g, "mod", "M14B_01")
    check("music.play: full volume after the fade, the fight music's priority (3)",
        c and c.volume > 0.99 and c.priority == 3)
    check("music.play: layer play", g.music_layer == "play" and g.play == "M14B_01")
    music.stop(1)
    local down = {}
    for i = 1, 90 do
        local cc = chanBy(music.get(), "mod", "M14B_01")
        if i % 10 == 0 then down[#down + 1] = cc and string.format("%.2f", cc.volume) or "-" end
        coroutine.yield()
    end
    say("music.stop(1): volume every 10 ticks: %s", table.concat(down, " "))
    g = report("music.stop")
    check("music.stop: the mod channel is gone, layer game", chanBy(g, "mod") == nil and g.music_layer == "game")

    -- a look's sound: one stream
    ambient.set { sound = "Wat_amb27", blend = 0.5 }
    t = untilState(600, function(gg) return chanBy(gg, "mod", "Wat_amb27") ~= nil end)
    wait(120)
    g = report("sound Wat_amb27")
    local m = chanBy(g, "mod", "Wat_amb27")
    check("sound stream: a mod channel plays Wat_amb27 at the ambient's priority", m ~= nil and m.priority == 1,
        string.format("after %s ticks", tostring(t)))
    check("sound stream: no game ambient channel", ambientChan(g) == nil)
    ambient.reset(0)
    t = untilState(900, function(gg)
        local a = ambientChan(gg)
        return a ~= nil and a.by == "ambient" and chanBy(gg, "mod") == nil
    end)
    g = report("sound reset")
    check("sound reset: the game's ambient picks again, the mod's gone", t ~= nil,
        string.format("after %s ticks", tostring(t)))

    -- a square's set
    ambient.set { sound = "G2", blend = 0 }
    t = untilState(900, function(gg)
        local a = ambientChan(gg)
        return a ~= nil and a.by == "mod"
    end)
    g = report("sound G2")
    local a = ambientChan(g)
    local inSet = false
    for _, tr in ipairs(music.tracks()) do
        if a and tr.name == a.track then
            for _, sq in ipairs(tr.squares) do
                if sq == "G2" then inSet = true end
            end
        end
    end
    check("sound G2: the game's ambient ticker plays a record of G2's set", a ~= nil and a.by == "mod" and inSet,
        a and a.track or "none")
    ambient.set { sound = false, blend = 0 }
    t = untilState(300, function(gg) return ambientChan(gg) == nil and chanBy(gg, "mod") == nil end)
    wait(600)
    g = report("sound none")
    check("sound none: no ambient channel for 600 ticks", t ~= nil and ambientChan(g) == nil and chanBy(g, "mod") == nil)
    ambient.reset(0)
    t = untilState(900, function(gg)
        local aa = ambientChan(gg)
        return aa ~= nil and aa.by == "ambient"
    end)
    report("sound none reset")
    check("sound none reset: the game's ambient back", t ~= nil, string.format("after %s ticks", tostring(t)))

    -- a zone: music by a colossus's name, no ambient sound
    local p = player()
    ambient.zone("fight", { x = p.x, z = p.z, r = 60, music = "valus", sound = "none", blend = 0.5 })
    wait(240)
    g = report("in the zone")
    check("zone: Valus's fight music (M12B_01) plays, the ambience is off", chanBy(g, "mod", "M12B_01") ~= nil and
        ambientChan(g) == nil and g.music_layer == "mod")
    assert(goTo(p.x + 250, p.z, 3600), "no ground east of the field spot")
    t = untilState(900, function(gg)
        local aa = ambientChan(gg)
        return chanBy(gg, "mod") == nil and aa ~= nil and aa.by == "ambient"
    end)
    g = report("out of the zone")
    check("zone: leaving, the music goes and the game's ambience is back", t ~= nil and g.music_layer == "game",
        string.format("after %s ticks", tostring(t)))
    ambient.zone("fight", nil)

    -- cutscene steps: music through colossus.music (music.play's track) and an ambient step's sound
    local over = false
    local seen = { music = false, quiet = false }
    cutscene.play { name = "sound steps", on_end = function() over = true end,
        { music = "M13B_01" }, { ambient = { sound = false, blend = 0 } }, { wait = 2 },
        { music = false, time = 0.5 }, { wait = 1 } }
    while not over do
        local gg = music.get()
        if chanBy(gg, "mod", "M13B_01") then seen.music = true end
        if gg.sound == "none" and ambientChan(gg) == nil then seen.quiet = true end
        coroutine.yield()
    end
    wait(90)
    g = report("after the cutscene")
    check("cutscene: the music step played M13B_01 and stopped", seen.music and chanBy(g, "mod") == nil)
    check("cutscene: the ambient step silenced the ambience", seen.quiet)
    ambient.reset(0)
    wait(60)
    report("final reset")
end

local function fightPart()
    steadyPlay(120, true)
    -- the fight's music as the fight starts: every 30 ticks until a fight channel plays (up to 3600)
    local t0 = tick
    local fightAt = nil
    -- the restart point first (about 60 units from Valus), then nearer the colossus: 40, 25 and 12 units from it
    local steps = { false, 40, 25, 12 }
    for s, d in ipairs(steps) do
        local g = music.get()
        if d and g.colossus then
            local p = player()
            local dx, dz = p.x - g.colossus.x, p.z - g.colossus.z
            local len = math.max(1, math.sqrt(dx * dx + dz * dz))
            say("B step %d: the colossus at (%.0f, %.0f, %.0f), %.0f away; to %d", s, g.colossus.x, g.colossus.y,
                g.colossus.z, len, d)
            goTo(g.colossus.x + dx / len * d, g.colossus.z + dz / len * d, 1200)
        end
        for i = 0, 900 do
            g = music.get()
            if i % 60 == 0 then say("B step %d +%d: %s", s, i, line(g)) end
            if chanBy(g, "fight") and chanBy(g, "fight").state >= 3 then
                fightAt = tick - t0
                break
            end
            coroutine.yield()
        end
        if fightAt then break end
    end
    check("the game's fight music starts", fightAt ~= nil, string.format("after %s ticks", tostring(fightAt)))
    if not fightAt then return end
    watch(600, 60, "B fight on")
    local g = report("B fight")
    local f = chanBy(g, "fight")
    say("B the fight's track %s at priority %d, volume %.2f", f.track, f.priority, f.volume)

    -- a look's music false: the game's fight music held back
    ambient.set { music = false, blend = 1 }
    local t = untilState(900, function(gg) return chanBy(gg, "fight") == nil end)
    wait(600)
    g = report("music false")
    check("music false: the fight's channel fades out and none starts for 600 ticks", t ~= nil and
        chanBy(g, "fight") == nil and chanBy(g, "mod") == nil, string.format("gone after %s ticks", tostring(t)))
    -- fight_music: the game starts its track again by its conditions, M14B_01 in its place
    ambient.set { fight_music = "M14B_01", blend = 1 }
    t = untilState(1800, function(gg)
        local c = chanBy(gg, "fight")
        return c ~= nil and streamOf(gg, "M14B_01") ~= nil
    end)
    wait(120)
    g = report("fight_music M14B_01")
    check("fight_music: the fight's record plays M14B_01", t ~= nil and streamOf(g, "M14B_01") ~= nil,
        string.format("after %s ticks", tostring(t)))
    -- back to the game's: the fight's own track again
    ambient.set { music = false, blend = 0 }
    untilState(900, function(gg) return chanBy(gg, "fight") == nil end)
    ambient.reset(0)
    t = untilState(1800, function(gg)
        local c = chanBy(gg, "fight")
        return c ~= nil and streamOf(gg, c.track) ~= nil
    end)
    wait(60)
    g = report("fight reset")
    check("reset: the fight's own track plays again", t ~= nil and chanBy(g, "mod") == nil,
        string.format("after %s ticks", tostring(t)))
    say("B total %d ticks", tick - t0)
end

local function main()
    local p0
    repeat
        steadyPlay(120)
        p0 = player()
    until ((p0.x + 300) ^ 2 + (p0.z + 278) ^ 2) < 400 ^ 2
    say("STAGE in-play tick=%d", tick)
    local tr = music.tracks()
    say("music.tracks: %d names", #tr)
    wait(900)
    local p = player()
    if p and ((p.x - p0.x) ^ 2 + (p.z - p0.z) ^ 2) > 150 ^ 2 then
        say("STAGE warped: the fight part")
        fightPart()
    else
        say("STAGE shrine part")
        shrinePart()
    end
    say("STAGE done tick=%d fails=%d", tick, fails)
end

local co = coroutine.create(main)
mod.on_tick(function()
    tick = tick + 1
    if coroutine.status(co) ~= "suspended" then return end
    local ok, err = coroutine.resume(co)
    if not ok then say("STAGE failed: %s", tostring(err)) end
end)
