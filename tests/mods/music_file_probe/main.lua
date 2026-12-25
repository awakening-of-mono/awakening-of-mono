-- The music-file probe: a mod's own WAV (music/tone.wav, made by
-- `python tools/make_mod_music.py tone tests/mods/music_file_probe/music/tone.wav --rate 11025 --loop-start 1`: 330 Hz
-- for 1 s, then 440 Hz, then 550 Hz, its smpl loop 1 s to 3 s) played by music.play, a look's music and sound and,
-- with --warp valus, fight_music, measured on the game's own BGM state. Run from a New Game with AOM_SPU2_DUMP set,
-- then compare the capture with the file: `make_mod_music.py envelope CAPTURE --raw48k`. MARK lines give the ticks.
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


local TONE = "music_file_probe:tone"

-- A mod track's channel and slot, and the stream's reads, every `every` ticks for n ticks.
local function watchTone(n, every, label)
    for i = 0, n - 1 do
        if i % every == 0 then report(string.format("%s +%d", label, i)) end
        coroutine.yield()
    end
end
local function volumes(n, every, track)
    local v = {}
    for i = 1, n do
        local c = chanBy(music.get(), "mod", track)
        if i % every == 0 then v[#v + 1] = c and string.format("%.2f", c.volume) or "-" end
        coroutine.yield()
    end
    return table.concat(v, " ")
end
local function mark(label)
    say("MARK %s tick=%d", label, tick)
end

local function shrinePart()
    -- the game's ambience off, so the capture holds the mod's stream alone
    ambient.set { sound = false, blend = 0 }
    wait(300)
    mark("quiet")

    -- music.define: the file's own smpl loop (1 s to 3 s); a missing file raises
    local full = music.define("tone")
    check("music.define: the track's full name", full == TONE, full)
    local ok, err = pcall(music.play, "music_file_probe:missing")
    check("music.play of a missing file raises", not ok, tostring(err))

    -- music.play, a 2 s fade in; then 10 s looping; then music.stop over 1 s
    mark("play")
    music.play(TONE, { fade = 2 })
    local t = untilState(600, function(g) return chanBy(g, "mod", TONE) ~= nil end)
    check("music.play: a mod channel plays the file's track", t ~= nil, string.format("after %s ticks", tostring(t)))
    say("music.play: volume every 15 ticks: %s", volumes(150, 15, TONE))
    local g = report("music.play")
    local c = chanBy(g, "mod", TONE)
    check("music.play: full volume after the fade, the fight music's priority", c and c.volume > 0.99 and c.priority == 3)
    check("music.play: its stream slot opened the track", streamOf(g, TONE) ~= nil)
    watchTone(600, 120, "looping")
    g = report("after 12.5 s")
    check("still playing after 12.5 s (the file lasts 3 s)", chanBy(g, "mod", TONE) ~= nil and streamOf(g, TONE) ~= nil)
    mark("stop")
    music.stop(1)
    say("music.stop(1): volume every 10 ticks: %s", volumes(90, 10, TONE))
    g = report("music.stop")
    check("music.stop: the mod channel is gone, layer game", chanBy(g, "mod") == nil and g.music_layer == "game")
    wait(240)

    -- the loop from music.define's fields: 2 s to 3 s (the 550 Hz note alone)
    music.define("tone", { loop_start = 2, loop_end = 3 })
    mark("field-loop")
    music.play(TONE, { fade = 0 })
    untilState(600, function(gg) return chanBy(gg, "mod", TONE) ~= nil end)
    watchTone(540, 180, "field loop")
    mark("field-loop-stop")
    music.stop(0)
    wait(240)

    -- loop = false: one pass, then the stream ends
    music.define("tone", { loop = false })
    mark("once")
    music.play(TONE, { fade = 0 })
    untilState(600, function(gg) return chanBy(gg, "mod", TONE) ~= nil end)
    watchTone(420, 60, "once")
    mark("once-stop")
    music.stop(0)
    wait(240)
    music.define("tone") -- back to the file's loop

    -- a look's music, then a look's sound
    mark("look-music")
    ambient.set { music = TONE, sound = false, blend = 0.5 }
    t = untilState(600, function(gg) return chanBy(gg, "mod", TONE) ~= nil end)
    wait(300)
    g = report("look music")
    local m = chanBy(g, "mod", TONE)
    check("look music: a mod channel plays the track", m ~= nil and m.priority == 3 and g.music_layer == "mod",
        string.format("after %s ticks", tostring(t)))
    ambient.set { music = false, sound = TONE, blend = 0.5 }
    mark("look-sound")
    t = untilState(900, function(gg)
        local a = chanBy(gg, "mod", TONE)
        return a ~= nil and a.priority == 1
    end)
    wait(300)
    g = report("look sound")
    check("look sound: the track at the ambient's priority", t ~= nil, string.format("after %s ticks", tostring(t)))
    ambient.reset(0.5)
    mark("reset")
    t = untilState(900, function(gg)
        local a = ambientChan(gg)
        return a ~= nil and a.by == "ambient" and chanBy(gg, "mod") == nil
    end)
    g = report("reset")
    check("reset: the game's ambient back, the mod's gone", t ~= nil, string.format("after %s ticks", tostring(t)))
end

-- With --warp valus: fight_music swaps the fight's own track for the file's, at the fight's own moment.
local function fightPart()
    music.define("tone")
    ambient.set { fight_music = TONE, blend = 1 }
    steadyPlay(120, true)
    local fightAt
    for s, d in ipairs({ false, 40, 25, 12 }) do
        local g = music.get()
        if d and g.colossus then
            local p = player()
            local dx, dz = p.x - g.colossus.x, p.z - g.colossus.z
            local len = math.max(1, math.sqrt(dx * dx + dz * dz))
            goTo(g.colossus.x + dx / len * d, g.colossus.z + dz / len * d, 1200)
        end
        for i = 0, 900 do
            g = music.get()
            if i % 60 == 0 then say("B step %d +%d: %s", s, i, line(g)) end
            if streamOf(g, TONE) then
                fightAt = i
                break
            end
            coroutine.yield()
        end
        if fightAt then break end
    end
    local g = report("fight_music")
    check("fight_music: the fight's record plays the file's track", fightAt ~= nil and chanBy(g, "fight") ~= nil and
        streamOf(g, TONE) ~= nil, string.format("after %s ticks", tostring(fightAt)))
    watchTone(600, 120, "fight_music")
    ambient.reset(0)
end

local function main()
    local p0
    repeat
        steadyPlay(120)
        p0 = player()
    until ((p0.x + 300) ^ 2 + (p0.z + 278) ^ 2) < 400 ^ 2
    say("STAGE in-play tick=%d", tick)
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
