-- The Beach Episode probe,
-- headless from a New Game, enabled with mods_examples/beach_episode alone (its groups
-- built by its make_mod.py):
--   ground     on arrival at the mound: the dug chip's state (terrain.chips), the world's segment variation and the
--              ground pieces' stages over the chip (placed.stage_at), and terrain.ground on a grid over the chip's
--              square (height and what answers), for comparing with the game's own ground off the pond;
--   ball       the ball's place and height over 300 ticks in the pond (ball.state);
--   run-ups    running jumps at the rope from each start of plan.starts (how far back from the dug pond's lip, and
--              across), the jump pressed at each place of plan.jumps: each run-up's end, the jump's place, his speed
--              before a catch and the push it took; the catch rate and, with plan.let_go, the drops into the pond by
--              the jump's place; while he holds, the stick pushed up the rope (plan.stick_hold ticks) and where his
--              grip is on the rope (its distance from the anchor and the held node) each tick, so a climb or a slide
--              along it shows; after the first drop into the pond, the swim east and the walk out up the shore;
--   rest       beside the lounger, from each camera start of plan.rest_starts (the right stick held, or none), the
--              action button: the camera (gcGlobalVar.cameraPos) each tick until 240 ticks into the rest;
--   pond music (plan.pond_music, when beach_episode has its music file) music.get() every 5 ticks of the whole run:
--              a walk in from outside its circle, the pond, the run-ups, the swim, the rests and a walk out; the
--              mod's track on its channel and its volume through the fade in and the fade out, and the ambient
--              channel (the game's own stream, its volume) the whole time.
-- Test aids, all listed in the write-up: colossus.place_player (to the site and to each start), with
-- playerEnableDeath 0 only while a teleport holds him. The pad is the probe's (colossus.sticks, colossus.press: the
-- jump triangle, the grab R1 held, every button let go after a catch, the stick for the swim and the walks in and
-- out). Between run-ups the probe waits for the rope to hang still.
local tick, fails = 0, 0
local plan = json.load("plan.json") or {}
local LIP = plan.lip
local LINE_Z = plan.line_z
local POND = json.load("pond.json") -- the pond as approved, not read from the mod
POND.x0, POND.x1, POND.z0, POND.z1 = math.huge, -math.huge, math.huge, -math.huge
for _, p in ipairs(POND.outline) do
    POND.x0, POND.x1 = math.min(POND.x0, p[1]), math.max(POND.x1, p[1])
    POND.z0, POND.z1 = math.min(POND.z0, p[2]), math.max(POND.z1, p[2])
end

local function say(fmt, ...)
    log.info(string.format("[beach] " .. fmt, ...))
end
local function wait(n)
    for _ = 1, n do coroutine.yield() end
end
local function check(label, ok, detail)
    if not ok then fails = fails + 1 end
    say("%s: %s%s", label, ok and "PASS" or "FAIL", detail and (" (" .. detail .. ")") or "")
end
local function pl()
    local ok, x, y, z, yaw, hp, grip, mode = pcall(colossus.player)
    if not ok then return nil end
    local v = player.get()
    local name, phase = player.resting()
    return { x = x, y = y, z = z, yaw = yaw, mode = mode, hp = hp, grip = grip, motion = v.motion or "?", rest = name,
        phase = phase }
end
local function u32(name) return mem.read_u32(mem.cell_info(name).address) end
local function death(on) mem.write_u32(mem.cell_info("playerEnableDeath").address, on and 1 or 0) end
local function fmt3(v) return v and string.format("(%.2f, %.2f, %.2f)", v[1], v[2], v[3]) or "-" end
local function hdist(ax, az, bx, bz) return math.sqrt((ax - bx) ^ 2 + (az - bz) ^ 2) end
local function steadyPlay(n)
    local steady = 0
    while steady < n do
        local p = pl()
        local playing = u32("vschedGameTimeExec") == 1 and u32("__gameMode") & 1 == 0
        steady = (playing and p and p.mode == "DEFAULT" and p.hp > 0) and steady + 1 or 0
        coroutine.yield()
    end
end
local function goTo(x, z, yaw, maxTicks, minY)
    death(false)
    for i = 1, maxTicks or 900 do
        colossus.place_player(x, 400, z, yaw)
        coroutine.yield()
        local y = i >= 30 and placed.ground(x, z, 60)
        if y and y > (minY or -1e9) then
            for _ = 1, 30 do
                colossus.place_player(x, 400, z, yaw)
                coroutine.yield()
            end
            y = placed.ground(x, z, 60) or y
            colossus.place_player(x, y + 0.2, z, yaw)
            return y
        end
    end
    return nil
end
-- The dug chip's collision answers the ground at a place (terrain.chips lists only the calling mod's chips, and the
-- chip is beach_episode's).
local CHIP_SRC = string.format("chip %d,%d", plan.chip[1], plan.chip[2])
local function dugAt(x, z)
    local _, src = terrain.ground(x, z)
    return src == CHIP_SRC
end
-- To a place at the site, once the dug chip's collision stands there (at most 1800 ticks).
local function toSite(x, z, yaw)
    local y = goTo(x, z, yaw, 1800, -20)
    for _ = 1, 1800 do
        if dugAt(x, z) then break end
        colossus.place_player(x, (y or 0) + 0.2, z, yaw)
        coroutine.yield()
    end
    y = placed.ground(x, z, 60) or y
    colossus.place_player(x, y + 0.2, z, yaw)
    return y
end
local stickSense = 1
local function stickToward(x, z, ticks, scale)
    local cam = cell.gcGlobalVar.cameraPos
    local p = pl()
    local fx, fz = p.x - cam[0], p.z - cam[2]
    local fl = math.max(0.001, math.sqrt(fx * fx + fz * fz))
    fx, fz = fx / fl, fz / fl
    local dx, dz = x - p.x, z - p.z
    local fwd = dx * fx + dz * fz
    local side = (dx * fz - dz * fx) * stickSense
    local m = math.max(0.001, math.abs(fwd), math.abs(side)) / (scale or 1)
    colossus.sticks { lx = side / m, ly = -fwd / m, ticks = ticks }
end
-- The stick for a world heading (wx, wz), camera-relative, turned by the learned error `steerRot` (radians, the
-- camera-from-its-place heading against the way he actually goes).
local steerRot = 0
local function stickHeading(wx, wz, ticks)
    local c, s = math.cos(-steerRot), math.sin(-steerRot)
    local hx, hz = wx * c + wz * s, -wx * s + wz * c
    local cam = cell.gcGlobalVar.cameraPos
    local p = pl()
    local fx, fz = p.x - cam[0], p.z - cam[2]
    local fl = math.max(0.001, math.sqrt(fx * fx + fz * fz))
    fx, fz = fx / fl, fz / fl
    local fwd = hx * fx + hz * fz
    local side = (hx * fz - hz * fx) * stickSense
    local m = math.max(0.001, math.abs(fwd), math.abs(side))
    colossus.sticks { lx = side / m, ly = -fwd / m, ticks = ticks }
end
-- Learns the error from the way he went over the last ticks (dx, dz) against the heading asked (wx, wz); only from a
-- run (over 2 a second), held within 30 degrees.
local function steerLearn(dx, dz, wx, wz)
    local d = math.sqrt(dx * dx + dz * dz)
    if d < 0.15 then return end
    local e = math.atan(dx, dz) - math.atan(wx, wz)
    e = (e + math.pi) % (2 * math.pi) - math.pi
    steerRot = math.max(-0.52, math.min(0.52, steerRot + 0.3 * math.max(-0.5, math.min(0.5, e))))
end
local function calibrate()
    local p0 = pl()
    local tx, tz = p0.x - 9, p0.z - 2
    for _ = 1, 3 do stickToward(tx, tz, 10); wait(10) end
    local p1 = pl()
    if hdist(tx, tz, p1.x, p1.z) > hdist(tx, tz, p0.x, p0.z) then stickSense = -stickSense end
    say("calibrate: %.2f -> %.2f to go, stick sense %d", hdist(tx, tz, p0.x, p0.z), hdist(tx, tz, p1.x, p1.z),
        stickSense)
    colossus.sticks { ticks = 1 }
    wait(20)
end
-- How far along the rope (from its first node, over the nodes as the last step laid them) the point p lies.
local function alongRope(nodes, p)
    local best, at, run = math.huge, 0, 0
    for i = 1, #nodes - 1 do
        local a, b = nodes[i], nodes[i + 1]
        local d = { b[1] - a[1], b[2] - a[2], b[3] - a[3] }
        local dd = d[1] ^ 2 + d[2] ^ 2 + d[3] ^ 2
        local u = dd > 1e-12 and ((p[1] - a[1]) * d[1] + (p[2] - a[2]) * d[2] + (p[3] - a[3]) * d[3]) / dd or 0
        u = math.max(0, math.min(1, u))
        local q = { a[1] + u * d[1] - p[1], a[2] + u * d[2] - p[2], a[3] + u * d[3] - p[3] }
        local l = math.sqrt(q[1] ^ 2 + q[2] ^ 2 + q[3] ^ 2)
        local seg = math.sqrt(dd)
        if l < best then best, at = l, run + u * seg end
        run = run + seg
    end
    return at
end
local function inPond(x, z)
    local inside, a = false, POND.outline[#POND.outline]
    for _, b in ipairs(POND.outline) do
        if (a[2] > z) ~= (b[2] > z) and x < (b[1] - a[1]) * (z - a[2]) / (b[2] - a[2]) + a[1] then inside = not inside end
        a = b
    end
    return inside
end

-- ---------------------------------------------------------------- the music (plan.music)
-- Every channel playing a colossus fight's list (by "fight" or "voice"), and the fight package standing, are the
-- fight's: none should play at the pond.
local musicSeen = { samples = 0, fight = 0, fightPkg = 0, where = {} }
local function musicLine()
    local g = music.get()
    local parts = {}
    for i, c in ipairs(g.channels) do
        if c.state ~= 0 then
            parts[#parts + 1] = string.format("ch%d st%d p%d %s/%s vol %.2f%s", i, c.state, c.priority, c.track, c.by,
                c.volume, c.ambient and " AMB" or "")
        end
    end
    for _, p in ipairs(g.packages) do
        parts[#parts + 1] = string.format("pkg %s %s", p.kind, p.name)
    end
    return g, #parts > 0 and table.concat(parts, " | ") or "none"
end
local function musicNote(label, logIt)
    if not plan.music then return end
    local g, text = musicLine()
    musicSeen.samples = musicSeen.samples + 1
    local fight, pkg = false, false
    for _, c in ipairs(g.channels) do
        if c.state ~= 0 and (c.by == "fight" or c.by == "voice") then fight = true end
    end
    for _, p in ipairs(g.packages) do
        if p.kind == "fight" or p.kind == "fight_voices" then pkg = true end
    end
    if fight then
        musicSeen.fight = musicSeen.fight + 1
        musicSeen.where[label] = true
    end
    if pkg then musicSeen.fightPkg = musicSeen.fightPkg + 1 end
    if logIt then say("music %s: %s", label, text) end
end

-- The pond's music (plan.pond_music: the circle beach_episode's main.lua plays it in, its track, volume and fades).
-- Sampled every 5 ticks from on_tick, labelled with the probe's phase.
local PM = plan.pond_music
local phase = "start"
local pmSamples = {}
local function pondMusicSample()
    if not PM then return end
    local p = pl()
    if not p then return end
    local ok, g = pcall(music.get)
    if not ok then return end
    local s = { tick = tick, phase = phase, d = hdist(p.x, p.z, PM.x, PM.z), mode = p.mode, soundLayer = g.sound_layer,
        musicLayer = g.music_layer, n = 0 }
    for _, c in ipairs(g.channels) do
        if c.state ~= 0 then
            s.n = s.n + 1
            if c.track == PM.track then
                s.mod = { vol = c.volume, target = c.target, by = c.by, pri = c.priority, state = c.state }
            elseif c.ambient then
                s.amb = { track = c.track, vol = c.volume, target = c.target, by = c.by, level = c.level or 1 }
            elseif c.by == "fight" or c.by == "voice" then
                s.fight = true
            end
        end
    end
    pmSamples[#pmSamples + 1] = s
end
local function pmText(s)
    return string.format("%d %s d %.1f %s: music %s, ambient %s", s.tick, s.phase, s.d, s.mode,
        s.mod and string.format("%.3f->%.2f st%d", s.mod.vol, s.mod.target, s.mod.state) or "-",
        s.amb and string.format("%s/%s %.3f->%.2f x%.3f", s.amb.track, s.amb.by, s.amb.vol, s.amb.target,
            s.amb.level) or "-")
end
-- The ambient channel's level (music.ambient's share of its volume) against the music: PM.ambient_level while the
-- music holds, 1 before it starts and after it is gone, a straight ramp each way over the music's own fade.
local function ambientLevelChecks(first, rampEnd, leaveAt, gone)
    local want = PM.ambient_level
    if not want then return end
    -- the dip starts with the play request, while the music's channel still stands by
    local asked = first
    for i = first, 1, -1 do
        if pmSamples[i].mod then asked = i end
    end
    local heldN, heldOff, outN, outOff, lo, hi = 0, 0, 0, 0, math.huge, -math.huge
    for i, s in ipairs(pmSamples) do
        if s.amb then
            if i >= (rampEnd or first) and i < (leaveAt or #pmSamples + 1) and s.mod then
                heldN = heldN + 1
                lo, hi = math.min(lo, s.amb.level), math.max(hi, s.amb.level)
                if math.abs(s.amb.level - want) > 0.01 then heldOff = heldOff + 1 end
            elseif i < asked or (gone and i > gone) then
                outN = outN + 1
                if math.abs(s.amb.level - 1) > 0.001 then outOff = outOff + 1 end
            end
        end
    end
    -- the ramps: the ticks from the level's first move to its arrival, each way
    local function ramp(fromI, toLevel)
        local a, b
        for i = fromI, #pmSamples do
            local s = pmSamples[i]
            if s.amb then
                if not a and math.abs(s.amb.level - (toLevel == 1 and want or 1)) > 0.002 then a = i - 1 end
                if a and math.abs(s.amb.level - toLevel) < 0.002 then
                    b = i
                    break
                end
            end
        end
        if not (a and b and a >= 1) then return nil end
        return (pmSamples[b].tick - pmSamples[a].tick) / 60, pmSamples[a].tick, pmSamples[b].tick
    end
    local dIn, inA, inB = ramp(math.max(1, asked - 1), want)
    local dOut, outA, outB
    if leaveAt then dOut, outA, outB = ramp(leaveAt - 1, 1) end
    say("pond music: the ambient level %.3f..%.3f in %d samples with the music held, 1 in %d of %d away from it; the "
        .. "dip from tick %s to %s (%s s), the return from tick %s to %s (%s s)", lo, hi, heldN, outN - outOff, outN,
        tostring(inA), tostring(inB), dIn and string.format("%.2f", dIn) or "-", tostring(outA), tostring(outB),
        dOut and string.format("%.2f", dOut) or "-")
    check("the wind dips under the pond's music", heldN > 0 and heldOff == 0 and outN > 0 and outOff == 0 and dIn and
        math.abs(dIn - PM.fade_in) < 0.2 and dOut and math.abs(dOut - PM.fade_out) < 0.2, string.format("%d of %d "
        .. "samples with the music held at %.2f (+-0.01), %d of %d away at 1; the dip %s s (the music's fade in %.1f), "
        .. "the return %s s (its fade out %.1f)", heldN - heldOff, heldN, want, outN - outOff, outN, dIn and
        string.format("%.2f", dIn) or "-", PM.fade_in, dOut and string.format("%.2f", dOut) or "-", PM.fade_out))
end
-- A fade's length in seconds from the samples i..j of a ramp: the volume's change over the ticks, scaled to the
-- whole level (the fade runs between silence and PM.volume).
local function fadeSeconds(i, j)
    local a, b = pmSamples[i], pmSamples[j]
    local dv = math.abs(b.mod.vol - a.mod.vol)
    if dv < 1e-6 then return nil end
    return PM.volume / (dv / (b.tick - a.tick)) / 60
end
-- The ambient channel over the samples: each stream's steady level with the music and without it, and every gap
-- (samples with no ambient channel) with the phase and the streams before and after it.
local function ambientSummary()
    local level, noAmb, notGame, layer, gaps, gap, lastTrack = {}, 0, 0, 0, {}, nil, nil
    for _, s in ipairs(pmSamples) do
        if s.soundLayer ~= "game" then layer = layer + 1 end
        if not s.amb then
            noAmb = noAmb + 1
            gap = gap or { from = s.tick, phase = s.phase, mode = s.mode, before = lastTrack or "-", music = s.mod ~= nil }
            gap.to = s.tick
        else
            if gap then
                gap.after = s.amb.track
                gaps[#gaps + 1] = gap
                gap = nil
            end
            lastTrack = s.amb.track
            if s.amb.by ~= "ambient" then
                notGame = notGame + 1
            elseif math.abs(s.amb.vol - s.amb.target) < 1e-3 then
                local key = s.amb.track .. (s.mod and " with" or " without")
                local l = level[key] or { n = 0, lo = math.huge, hi = -math.huge }
                l.n, l.lo, l.hi = l.n + 1, math.min(l.lo, s.amb.vol), math.max(l.hi, s.amb.vol)
                level[key] = l
            end
        end
    end
    if gap then
        gap.after = "-"
        gaps[#gaps + 1] = gap
    end
    local rows, mismatch, compared = {}, 0, 0
    for key, l in pairs(level) do
        rows[#rows + 1] = string.format("%s the music: %d samples at %.3f..%.3f", key, l.n, l.lo, l.hi)
        local track, with = key:match("^(.-) (%a+)$")
        if with == "with" then
            local o = level[track .. " without"]
            if o then
                compared = compared + 1
                if math.abs(l.lo - o.lo) > 0.005 or math.abs(l.hi - o.hi) > 0.005 then mismatch = mismatch + 1 end
            end
        end
    end
    table.sort(rows)
    local gl, same = {}, 0
    for _, g in ipairs(gaps) do
        if g.after == g.before then same = same + 1 end
        gl[#gl + 1] = string.format("ticks %d..%d (%s, %s, %s the music): %s -> %s", g.from, g.to, g.phase, g.mode,
            g.music and "with" or "without", g.before, g.after)
    end
    say("pond music: the ambient channel: %s; %d samples with none, in %d gaps: %s", table.concat(rows, "; "), noAmb,
        #gaps, #gl > 0 and table.concat(gl, "; ") or "none")
    return { noAmb = noAmb, notGame = notGame, layer = layer, compared = compared, mismatch = mismatch, gaps = gaps,
        same = same }
end

local function pondMusicChecks()
    local first
    for i, s in ipairs(pmSamples) do
        -- playing (state 4): in standby (1) or opening (3) the stream is not open yet and its slot reads its last level
        if s.mod and s.mod.state >= 4 then
            first = i
            break
        end
    end
    if not first then
        ambientSummary()
        say("pond music: UNMEASURED (no channel played %s in %d samples: beach_episode has no music file)", PM.track,
            #pmSamples)
        return
    end
    local top = PM.volume - 0.005
    -- the walk in: no music before the circle, then a steady ramp to the track's volume
    local s0 = pmSamples[first]
    -- samples a metre or more inside the circle with no channel for the track yet (the mods' ticks run in turn, so the
    -- one at the edge may come before the play)
    local before, rampEnd = 0, nil
    for i = 1, first - 1 do
        if not pmSamples[i].mod and pmSamples[i].d <= PM.enter - 1 then before = before + 1 end
    end
    local down = 0
    for i = first + 1, #pmSamples do
        local s = pmSamples[i]
        if not s.mod then break end
        if s.mod.vol < pmSamples[i - 1].mod.vol - 1e-6 then down = down + 1 end
        if s.mod.vol >= top then
            rampEnd = i
            break
        end
    end
    -- the ramp's slope from its first sample past the start to its last below the top (both inside the fade)
    local fin = rampEnd and rampEnd - first >= 3 and fadeSeconds(first + 1, rampEnd - 1)
    say("pond music: the fade in from tick %d (%s, %.1f from the circle's middle, the circle %.0f) to %s; %s",
        s0.tick, s0.phase, s0.d, PM.enter, rampEnd and tostring(pmSamples[rampEnd].tick) or "never",
        fin and string.format("%.2f s from silence to %.2f", fin, PM.volume) or "no ramp")
    check("the pond's music fades in on the walk in", s0.phase == "walk in" and s0.d <= PM.enter + 1 and before == 0
        and down == 0 and fin and math.abs(fin - PM.fade_in) < 0.15, string.format("first heard at %.1f from the "
        .. "middle (the circle %.0f) on the %s; %d samples inside the circle before it; the ramp %s s (asked %.1f), "
        .. "%d steps down in it", s0.d, PM.enter, s0.phase, before, fin and string.format("%.2f", fin) or "-",
        PM.fade_in, down))
    -- the pond: the track at its volume in every sample from the end of the ramp until the walk out leaves the circle
    local leaveAt
    for i = (rampEnd or first), #pmSamples do
        local s = pmSamples[i]
        if s.phase == "walk out" and s.d > PM.leave then
            leaveAt = i
            break
        end
    end
    local held, off, byPhase = 0, 0, {}
    for i = (rampEnd or first), (leaveAt or #pmSamples + 1) - 1 do
        local s = pmSamples[i]
        local ok = s.mod and s.mod.by == "mod" and math.abs(s.mod.vol - PM.volume) < 0.005 and s.musicLayer == "play"
        byPhase[s.phase] = byPhase[s.phase] or { 0, 0 }
        byPhase[s.phase][1] = byPhase[s.phase][1] + 1
        if ok then
            held = held + 1
            byPhase[s.phase][2] = byPhase[s.phase][2] + 1
        else
            off = off + 1
            if off <= 5 then say("pond music: not held at %s", pmText(s)) end
        end
    end
    local bp = {}
    for k, v in pairs(byPhase) do bp[#bp + 1] = string.format("%s %d/%d", k, v[2], v[1]) end
    table.sort(bp)
    check("the pond's music holds at the pond", held > 0 and off == 0, string.format("%d of %d samples with the track "
        .. "at %.2f, by phase %s", held, held + off, PM.volume, table.concat(bp, ", ")))
    -- the walk out: from the circle's edge a steady fall to silence, then the channel free
    local gone, fout, rise = nil, nil, 0
    if leaveAt then
        for i = leaveAt + 1, #pmSamples do
            local s = pmSamples[i]
            if not s.mod then
                gone = i
                break
            end
            if s.mod.vol > pmSamples[i - 1].mod.vol + 1e-6 then rise = rise + 1 end
        end
        local a, b
        for i = leaveAt, (gone or #pmSamples + 1) - 1 do
            local v = pmSamples[i].mod and pmSamples[i].mod.vol
            if v and v < top and v > 0.005 then
                a = a or i
                b = i
            end
        end
        fout = a and b and b - a >= 2 and fadeSeconds(a, b)
    end
    local after = 0
    for i = (gone or #pmSamples + 1), #pmSamples do
        if pmSamples[i].mod then after = after + 1 end
    end
    say("pond music: left the circle at tick %s, the channel free at tick %s; %s", leaveAt and
        tostring(pmSamples[leaveAt].tick) or "-", gone and tostring(pmSamples[gone].tick) or "never",
        fout and string.format("%.2f s from %.2f to silence", fout, PM.volume) or "no fall")
    check("the pond's music fades out on the walk out", leaveAt ~= nil and gone ~= nil and rise == 0 and after == 0
        and fout and math.abs(fout - PM.fade_out) < 0.15, string.format("left at %s, the channel free %s ticks later, "
        .. "the fall %s s (asked %.1f), %d steps up in it, %d samples with the track after", leaveAt and
        string.format("%.1f", pmSamples[leaveAt].d) or "-", (leaveAt and gone) and
        tostring(pmSamples[gone].tick - pmSamples[leaveAt].tick) or "-", fout and string.format("%.2f", fout) or "-",
        PM.fade_out, rise, after))
    -- the ambience: only the game's own streams on the ambient channel, the sound layer the game's, each stream at the
    -- same level with the music as without it; a gap (no ambient channel) only where the game's dispatcher picks
    -- another stream (the one after it differs from the one before: the ground under him changed)
    local a = ambientSummary()
    check("the area's ambience plays on under the music", a.notGame == 0 and a.layer == 0 and a.compared > 0 and
        a.mismatch == 0 and a.same == 0, string.format("%d samples: %d with a mod's stream on the ambient channel, %d "
        .. "with the sound layer not the game's; %d streams heard both with and without the music, %d at another "
        .. "level with it; %d samples with no ambient channel in %d gaps, %d of them back to the same stream",
        #pmSamples, a.notGame, a.layer, a.compared, a.mismatch, a.noAmb, #a.gaps, a.same))
    ambientLevelChecks(first, rampEnd, leaveAt, gone)
    local fight = 0
    for _, s in ipairs(pmSamples) do
        if s.fight then fight = fight + 1 end
    end
    check("no fight music with the pond's music", fight == 0, string.format("%d of %d samples with a fight's or a "
        .. "colossus voice's channel", fight, #pmSamples))
    -- the trace: the fades sample by sample, else every 120 ticks
    local lines = {}
    for i, s in ipairs(pmSamples) do
        local inFade = (i >= first - 2 and i <= (rampEnd or first) + 2) or (leaveAt and i >= leaveAt - 2 and
            i <= (gone or leaveAt) + 2)
        if inFade or s.tick % 120 < 5 then lines[#lines + 1] = pmText(s) end
        if #lines >= 40 then
            say("pond music trace: %s", table.concat(lines, "; "))
            lines = {}
        end
    end
    if #lines > 0 then say("pond music trace: %s", table.concat(lines, "; ")) end
end

-- Walks toward (x, z) with the stick until within `near` of it or `n` ticks.
local function walkTo(x, z, near, n)
    for _ = 1, n do
        local p = pl()
        if hdist(p.x, p.z, x, z) < near then break end
        stickToward(x, z, 2)
        coroutine.yield()
    end
    colossus.sticks { ticks = 1 }
end

-- ---------------------------------------------------------------- the ground
local function ground()
    -- the world's segment variation and the ground pieces' stages over the chip's square
    local _, _, sq = terrain.chip_at(POND.x, POND.z)
    local st = {}
    for _, fx in ipairs({ 0.05, 0.5, 0.95 }) do
        for _, fz in ipairs({ 0.05, 0.5, 0.95 }) do
            local x, z = sq[1] + (sq[2] - sq[1]) * fx, sq[3] + (sq[4] - sq[3]) * fz
            st[#st + 1] = string.format("(%.0f,%.0f)=%s", x, z, tostring(placed.stage_at(x, z)))
        end
    end
    say("variation %d; ground pieces' stages over the chip: %s", u32("segmentVariationRequest"), table.concat(st, " "))
    -- terrain.ground on a grid over the chip's square: height and what answers (c the dug chip, g the game, s a set)
    local step = plan.grid or 2.0
    local n, chip, game, none = 0, 0, 0, 0
    local z = sq[3]
    while z <= sq[4] + 1e-6 do
        local row = {}
        local x = sq[1]
        while x <= sq[2] + 1e-6 do
            local y, src = terrain.ground(x, z)
            local k = not y and "n" or (src:sub(1, 4) == "chip" and "c" or (src == "game" and "g" or "s"))
            n = n + 1
            if k == "c" then chip = chip + 1 elseif k == "g" then game = game + 1 elseif k == "n" then none = none + 1 end
            row[#row + 1] = y and string.format("%.3f%s", y, k) or "n"
            x = x + step
        end
        say("ground z %.1f x %.1f..%.1f step %.1f: %s", z, sq[1], sq[2], step, table.concat(row, " "))
        z = z + step
        coroutine.yield()
    end
    say("ground grid: %d points, %d the dug chip's collision, %d the game's, %d none", n, chip, game, none)
    -- across the pond along the run's line and its middle: the bed
    for _, zz in ipairs({ LINE_Z, POND.z }) do
        local row = {}
        for x = POND.x0 - 1, POND.x1 + 1, 0.5 do
            local y = terrain.ground(x, zz, 2)
            row[#row + 1] = string.format("%.1f:%s", x, y and string.format("%.2f", y) or "-")
        end
        say("bed along z %.1f: %s", zz, table.concat(row, " "))
    end
    local bed = terrain.ground(POND.deep[1], POND.deep[2], 2)
    check("the dug chip stands", chip > 0 and bed and math.abs(bed - (POND.y - 2.8)) < 0.05, string.format(
        "%d grid points answered by its collision; the bed at its deepest place %s", chip, tostring(bed)))
end

-- ---------------------------------------------------------------- the ball
local BALL = "beach_episode/ball"
local function ballFloat()
    local s
    for _ = 1, 900 do
        s = ball.state(BALL)
        if s then break end
        coroutine.yield()
    end
    if not s then
        check("the ball floats", false, "no ball")
        return
    end
    local ys, first, last, rows = {}, nil, nil, {}
    for i = 1, 300 do
        coroutine.yield()
        s = ball.state(BALL)
        ys[#ys + 1] = s.y
        first = first or { s.x, s.y, s.z }
        last = { s.x, s.y, s.z }
        if i % 60 == 0 then rows[#rows + 1] = string.format("%d: %s", i, fmt3(last)) end
    end
    local lo, hi = math.huge, -math.huge
    for i = 150, 300 do lo, hi = math.min(lo, ys[i]), math.max(hi, ys[i]) end
    say("ball: %s; water bodies %d", table.concat(rows, "; "), #water.list())
    check("the ball floats", hi - lo < 0.05 and math.abs(last[2] - POND.y) < 0.6 and inPond(last[1], last[3]),
        string.format("its centre %.3f..%.3f over ticks 150..300 (the surface %.2f, radius 0.6), drift %.3f, in the "
            .. "pond %s", lo, hi, POND.y, hdist(first[1], first[3], last[1], last[3]), tostring(inPond(last[1], last[3]))))
end

-- ---------------------------------------------------------------- run-ups
local H, CH, anchor
local function findRope()
    for _ = 1, 1200 do
        for _, h in ipairs(colossus.list()) do
            local x, y, z = colossus.position(h)
            if x and hdist(x, z, plan.anchor[1], plan.anchor[3]) < 2.5 then
                local ids = cloth.chains(h)
                if ids[1] and cloth.chain_state(ids[1]).weight > 0 then
                    H, CH, anchor = h, ids[1], { x, y, z }
                    return true
                end
            end
        end
        coroutine.yield()
    end
    return false
end
-- Until the rope hangs still: no node moves more than 0.002 a tick for 30 ticks (at most n ticks).
local function ropeStill(n)
    local prev, still = nil, 0
    for i = 1, n do
        coroutine.yield()
        local s = cloth.chain_state(CH)
        local m = 0
        if prev then
            for k, v in ipairs(s.nodes) do
                local q = prev[k]
                m = math.max(m, math.sqrt((v[1] - q[1]) ^ 2 + (v[2] - q[2]) ^ 2 + (v[3] - q[3]) ^ 2))
            end
            still = m < 0.002 and still + 1 or 0
            if still >= 30 then return i end
        end
        prev = s.nodes
    end
    return nil
end

-- After a teleport: until the camera stands behind him (west of him, within 12), at most n ticks.
local function cameraBehind(n)
    for i = 1, n do
        local c, p = cell.gcGlobalVar.cameraPos, pl()
        local dx, dz = p.x - c[0], p.z - c[2]
        local d = math.sqrt(dx * dx + dz * dz)
        if d > 1 and d < 12 and dx / d > 0.8 then return i end
        coroutine.yield()
    end
end

-- In the pond: swim east to plan.swim_to and walk out up the shore (at most 1500 ticks). He crosses the large
-- invisible horse walls standing in the pond on the way (x about -321 on the run's line).
local swum
local holds = {} -- each hold's grip span along the rope and the nodes it held
local hangs = {} -- each hold's modes, motions, A-B-A flips and root jump (plan.trace_hold)
local function swimOut(tag)
    local was = phase
    phase = "swim"
    local p0 = pl()
    local trace, last, out, crossed = {}, nil, nil, nil
    local slowest, lastX, stuck = 0, p0.x, 0
    for i = 1, 1500 do
        local p = pl()
        stickToward(plan.swim_to[1], plan.swim_to[2], 2)
        local key = p.mode
        if key ~= last then
            trace[#trace + 1] = string.format("%d:%s(%.2f,%.2f,%.2f)", i, p.mode, p.x, p.y, p.z)
            last = key
        end
        if not crossed and p.x > -319.5 then crossed = i end
        if i % 30 == 0 then
            if p.x - lastX < 0.05 and p.mode:find("SWIM") then stuck = stuck + 1 end
            lastX = p.x
            musicNote("swim", i == 60)
        end
        if not p.mode:find("SWIM") and p.y > POND.y + 0.4 and p.x > POND.x and not inPond(p.x, p.z) then
            out = i
            break
        end
        coroutine.yield()
    end
    colossus.sticks { ticks = 1 }
    local p = pl()
    say("swim %s: from %s to %s; past x -319.5 at %s, out at %s, half-seconds with no headway while swimming %d; hp "
        .. "%.0f; trace %s", tag, fmt3({ p0.x, p0.y, p0.z }), fmt3({ p.x, p.y, p.z }), tostring(crossed),
        tostring(out), stuck, p.hp, table.concat(trace, " "))
    check("the swim east and the walk out up the shore", out ~= nil and crossed ~= nil and p.hp > 0,
        string.format("past the horse walls at tick %s, out of the water on the shore at tick %s, standing at %s (%s)",
            tostring(crossed), tostring(out), fmt3({ p.x, p.y, p.z }), p.mode))
    swum = true
    phase = was
end

-- One run-up from `back` west of the lip (`dz` across the rope's line), at the rope along the line from the start to
-- it, the jump pressed once x >= jumpX.
local function runUp(back, dz, jumpX, tag)
    colossus.press("", 0)
    colossus.sticks { ticks = 1 }
    local fromX, fromZ = LIP - back, LINE_Z + dz
    toSite(fromX, fromZ, 90)
    steadyPlay(40)
    local camAt = cameraBehind(300)
    -- plan.start_at: the first run-up waits for this probe tick, so a frame capture's window (AOM_SHOT_FRAMES) can be
    -- set to land in its hold
    while tick < (plan.start_at or 0) do coroutine.yield() end
    death(true)
    -- the line from the start through the rope's anchor
    local ux, uz = anchor[1] - fromX, anchor[3] - fromZ
    local ul = math.sqrt(ux * ux + uz * uz)
    ux, uz = ux / ul, uz / ul
    local function heading(p)
        local off = (p.x - fromX) * uz - (p.z - fromZ) * ux -- to the line's left (+) or right
        local wx, wz = ux - uz * off * 2, uz + ux * off * 2
        local l = math.sqrt(wx * wx + wz * wz)
        return wx / l, wz / l
    end
    local jumped, trace, last = nil, {}, nil
    local held, heldAt, node
    local p
    local peakX = -1e9
    local hist = {}
    local takeoff, landing, ropeZ, takeoffY
    for i = 1, 400 do
        p = pl()
        hist[i] = p
        if not jumped then
            local wx, wz = heading(p)
            if i > 12 and p.mode == "RUN" then
                local q = hist[i - 4]
                steerLearn(p.x - q.x, p.z - q.z, wx, wz)
            end
            stickHeading(wx, wz, 2)
            if p.x >= jumpX then
                colossus.press("triangle", 6)
                jumped = i
                trace[#trace + 1] = string.format("JUMP@%d(%.2f,%.2f,%.2f)", i, p.x, p.y, p.z)
            end
        else
            if i - jumped < 14 then stickHeading(ux, uz, 2) end
            if i - jumped == 6 then colossus.press("r1", 100000) end
            if not takeoff and p.mode == "JUMP" then takeoff, takeoffY = p.x, p.y end
            if not landing and (p.mode == "DIVE_LAND" or p.mode == "DANGER" or p.mode == "CROUCH") then
                landing = p.x
            end
            if not ropeZ and p.x >= anchor[1] - 0.4 then ropeZ = p.z - anchor[3] end
        end
        local key = p.mode .. " " .. p.motion
        if key ~= last then
            trace[#trace + 1] = string.format("%d:%s/%s(%.2f,%.2f)", i, p.mode, (p.motion:gsub("^player_A_", "")),
                p.x, p.y)
            last = key
        end
        peakX = math.max(peakX, p.x)
        coroutine.yield()
        local ok, s = pcall(cloth.chain_state, CH)
        if ok and s.held then
            held, heldAt, node = true, i, s.held_node
            local vok, vb = pcall(u32, "vIntrCount")
            say("run-up %s: caught at probe tick %d, VBlank %s", tag, tick, vok and tostring(vb) or "?")
            musicNote("catch", true)
            break
        end
        if jumped and i - jumped > 90 then break end
        if not jumped and i > 240 then break end
    end
    p = pl()
    local outcome
    if held then
        outcome = "held"
    elseif p.x < LIP + 0.2 and p.y > POND.y + 1 then
        outcome = "edge"
    else
        outcome = "fell"
    end
    say("run-up %s: the rope at x %.2f; from (%.2f, %.2f) back %.1f, across %.2f, jump at x >= %.2f: %s%s; take-off "
        .. "x %s y %s, landing x %s, across the rope's line at it %s; furthest x %.2f; now %s %s; camera behind at %s, "
        .. "steer %.1f deg; trace %s", tag, anchor[1], fromX, fromZ, back, dz, jumpX, outcome,
        held and string.format(" (node %d, tick %d)", node or -1, heldAt) or "",
        takeoff and string.format("%.2f", takeoff) or "-", takeoffY and string.format("%.2f", takeoffY) or "-",
        landing and string.format("%.2f", landing) or "-", ropeZ and string.format("%.2f", ropeZ) or "-", peakX,
        fmt3({ p.x, p.y, p.z }), p.mode, tostring(camAt), math.deg(steerRot), table.concat(trace, " "))
    -- a catch: his speed across, tick by tick (60 a second), over the 60 ticks before it, and the push the grab took
    local push
    if held then
        local sp = {}
        for i = math.max(2, heldAt - 59), heldAt do
            local a, b = hist[i - 1], hist[i]
            sp[#sp + 1] = string.format("%.1f", hdist(a.x, a.z, b.x, b.z) * 60)
        end
        local s = cloth.chain_state(CH)
        local pf, pu = s.push_from or { 0, 0, 0 }, s.push or { 0, 0, 0 }
        push = math.sqrt(pf[1] ^ 2 + pf[3] ^ 2)
        local nd = s.nodes[s.held_node]
        say("run-up %s: the catch on node %d at %s; his speed across before it %s; the push from %s, %.2f across; the "
            .. "node's %s", tag, s.held_node, fmt3(nd), table.concat(sp, " "), fmt3(pf), push, fmt3(pu))
    end
    -- a catch: let go at the far end of the swing and follow the drop into the pond
    local drop
    if held and plan.let_go then
        local s = cloth.chain_state(CH)
        local pf = s.push_from or { 1, 0, 0 }
        local dl = math.sqrt(pf[1] ^ 2 + pf[3] ^ 2)
        local dir = dl > 1e-3 and { pf[1] / dl, pf[3] / dl } or { 1, 0 }
        local best, prev, rising, letAt = -1e9, -1e9, false, nil
        local gripLo, gripHi, nodesSeen, firstNode = math.huge, -math.huge, {}, s.held_node
        -- the grip's place along the rope is grip_along: on the bone it holds, over the bones that posed the collision
        -- it was read from; grip_slip is how far it lies from where the grab put his hands on that same pose. The
        -- nearest point of the grip (read before the step) on the nodes after the step is logged beside them (nearLo,
        -- nearHi): the rope moves between the two, and the free end below the hands bends past the grip, so that one
        -- jumps.
        local nearLo, nearHi, slip = math.huge, -math.huge, 0
        -- with plan.stick_alternate the stick is pushed on every other run-up only, so the holds with and without it
        -- can be told apart
        local n = tonumber(tag:match("%.(%d+)$")) or 0
        local hold = (plan.stick_alternate and n % 2 == 1) and 0 or (plan.stick_hold or 0)
        local htrace, hlast = {}, nil
        -- the hang tick by tick (plan.trace_hold): his mode and motion, and his root against the held node, so a pose or
        -- place alternating between two answers shows
        local modes, motions, flips, prevP, prevNd, jump, jumpAt, rows = {}, {}, 0, nil, nil, 0, nil, {}
        local hist, prevD, jolts, runLen, blips = {}, nil, 0, 0, 0
        -- the camera's height over the world's collision straight under it (from 3 over it): under 0, inside the ground
        local camLow, camLowAt = nil, nil
        for i = 1, plan.hold_max or 600 do
            if i >= 20 and i < 20 + hold then colossus.sticks { lx = 0, ly = -1, ticks = 2 } end
            if i == 20 + hold then colossus.sticks { ticks = 1 } end
            coroutine.yield()
            s = cloth.chain_state(CH)
            if not s.held then break end
            local g = s.grip_along
            if g then gripLo, gripHi = math.min(gripLo, g), math.max(gripHi, g) end
            if s.grip_slip then slip = math.max(slip, s.grip_slip) end
            if s.grip then
                local n = alongRope(s.nodes, s.grip)
                nearLo, nearHi = math.min(nearLo, n), math.max(nearHi, n)
            end
            local q = pl()
            local m = q.mode
            if m ~= hlast or i % 15 == 0 then
                htrace[#htrace + 1] = string.format("%d:%s@%.2f", i, m, g or -1)
                hlast = m
            end
            nodesSeen[s.held_node] = true
            local nd = s.nodes[s.held_node]
            local cp = cell.gcGlobalVar.cameraPos
            local cg = placed.ground(cp[0], cp[2], cp[1] + 3)
            if cg and (camLow == nil or cp[1] - cg < camLow) then
                camLow, camLowAt = cp[1] - cg, string.format("hang tick %d, the camera at %s, the ground %.2f", i,
                    fmt3({ cp[0], cp[1], cp[2] }), cg)
            end
            if plan.trace_hold then
                modes[m] = (modes[m] or 0) + 1
                local mo = (q.motion:gsub("^player_A_", ""))
                motions[mo] = (motions[mo] or 0) + 1
                hist[i] = m .. "/" .. mo
                if i >= 3 and hist[i] == hist[i - 2] and hist[i] ~= hist[i - 1] then flips = flips + 1 end
                -- a blip: a mode/motion held two ticks or less between two others
                if i >= 2 and hist[i] ~= hist[i - 1] then
                    if runLen > 0 and runLen <= 2 and i - runLen > 1 then blips = blips + 1 end
                    runLen = 1
                else
                    runLen = runLen + 1
                end
                -- his root's move against the held node's move this tick (what the rope does not explain), and a
                -- jolt: that move changing by over 0.2 from one tick to the next
                if prevP then
                    local dv = { q.x - prevP[1] - (nd[1] - prevNd[1]), q.y - prevP[2] - (nd[2] - prevNd[2]),
                        q.z - prevP[3] - (nd[3] - prevNd[3]) }
                    local d = math.sqrt(dv[1] ^ 2 + dv[2] ^ 2 + dv[3] ^ 2)
                    if d > jump then jump, jumpAt = d, i end
                    if prevD and math.sqrt((dv[1] - prevD[1]) ^ 2 + (dv[2] - prevD[2]) ^ 2 + (dv[3] - prevD[3]) ^ 2) > 0.2
                    then
                        jolts = jolts + 1
                    end
                    prevD = dv
                end
                prevP, prevNd = { q.x, q.y, q.z }, { nd[1], nd[2], nd[3] }
                if i <= 40 or i % 10 == 0 then
                    rows[#rows + 1] = string.format("%d %s/%s root %s node %s", i, m, mo, fmt3({ q.x, q.y, q.z }),
                        fmt3(nd))
                end
            end
            if i % 60 == 0 then musicNote("swing", i == 60) end
            local along = (nd[1] - anchor[1]) * dir[1] + (nd[3] - anchor[3]) * dir[2]
            best = math.max(best, along)
            if i > 20 + hold and i > (plan.hold_min or 0) and along > 0.3 and along < prev and rising then
                letAt = i
                break
            end
            rising = along > prev
            prev = along
        end
        if plan.trace_hold then
            local ml, mo = {}, {}
            for k, v in pairs(modes) do ml[#ml + 1] = k .. " " .. v end
            for k, v in pairs(motions) do mo[#mo + 1] = k .. " " .. v end
            table.sort(ml)
            table.sort(mo)
            say("run-up %s: the hang: modes %s; motions %s; A-B-A flips (mode/motion back to the one two ticks before) "
                .. "%d, blips (a mode/motion held 2 ticks or less) %d; his root's largest move a tick beyond the held "
                .. "node's %.3f (tick %s), jolts (that move changing by over 0.2 in a tick) %d", tag,
                table.concat(ml, ", "), table.concat(mo, ", "), flips, blips, jump, tostring(jumpAt), jolts)
            say("run-up %s: the hang's ticks: %s", tag, table.concat(rows, "; "))
            hangs[#hangs + 1] = { modes = modes, motions = motions, flips = flips, blips = blips, jump = jump,
                jolts = jolts }
        end
        local nl = {}
        for k in pairs(nodesSeen) do nl[#nl + 1] = tostring(k) end
        s = cloth.chain_state(CH)
        say("run-up %s: the hold, the stick up the rope for %d ticks: the grip %.4f to %.4f along the rope (its "
            .. "nearest point on the nodes after the step %.2f to %.2f), it slipped over the rope at most %.5f, held "
            .. "nodes %s (first %s); the node's speed once the whole push was given %s", tag, hold, gripLo, gripHi,
            nearLo, nearHi, slip, table.concat(nl, ","), tostring(firstNode), fmt3(s.push))
        say("run-up %s: the hold's modes and the grip along the rope: %s", tag, table.concat(htrace, " "))
        if camLow then say("run-up %s: the camera's lowest over the ground under it %.2f (%s)", tag, camLow, camLowAt) end
        holds[#holds + 1] = { span = gripHi - gripLo, near = nearHi - nearLo, slip = slip, nodes = #nl,
            stick = hold > 0 }
        local q = pl()
        colossus.press("", 0)
        local entered, hpMin, body, at = nil, q.hp, nil, nil
        for i = 1, 240 do
            coroutine.yield()
            local w = water.state()
            local r = pl()
            hpMin = math.min(hpMin, r.hp)
            if not entered and w.in_water then entered, body, at = i, w.body, { r.x, r.y, r.z } end
            if entered and i - entered > 30 then break end
        end
        drop = { letAt = letAt, peak = best, at = { q.x, q.y, q.z }, entered = entered, body = body, hp0 = q.hp,
            hpMin = hpMin, push = push }
        say("run-up %s: let go at swing tick %s, the held node %.2f out at its peak, the player at %s; the water at "
            .. "drop tick %s (body %s) at %s; hp %.0f -> lowest %.0f", tag, tostring(letAt), best, fmt3(drop.at),
            tostring(entered), tostring(body), fmt3(at), q.hp, hpMin)
        if entered and body and body:find("pond$") and not swum then swimOut(tag) end
    end
    -- let go, then wait for him to settle and the rope to hang still
    colossus.press("", 0)
    colossus.sticks { ticks = 1 }
    wait(60)
    local still = ropeStill(1500)
    say("run-up %s: the rope still %s ticks after", tag, tostring(still))
    return outcome, jumped, drop
end

-- The grid of run-ups (plan.starts x plan.jumps) at the rope where it hangs.
local drops = { n = 0, pool = 0, hurt = 0 }
local function grid(label)
    local n, got, rows = 0, 0, {}
    local byJump = {}
    for _, st in ipairs(plan.starts) do
        for _, jx in ipairs(plan.jumps) do
            n = n + 1
            local outcome, _, drop = runUp(st[1], st[2], jx, string.format("%s.%d", label, n))
            if outcome == "held" then got = got + 1 end
            if drop then
                local pool = drop.entered and drop.body and drop.body:find("pond$") ~= nil
                drops.n = drops.n + 1
                if pool then drops.pool = drops.pool + 1 end
                if drop.hpMin < drop.hp0 then drops.hurt = drops.hurt + 1 end
                if jx <= (plan.swing_from or -1e9) then
                    drops.early = (drops.early or 0) + 1
                    if pool then drops.earlyPool = (drops.earlyPool or 0) + 1 end
                end
            end
            rows[#rows + 1] = string.format("back %.1f across %.2f jump %.2f: %s%s", st[1], st[2], jx, outcome,
                drop and string.format(" (%s, push %.2f, swing %.2f)", drop.entered and drop.body and "pond"
                    or "no water", drop.push or 0, drop.peak or 0) or "")
            local k = string.format("%.2f", jx)
            byJump[k] = byJump[k] or { 0, 0, 0 }
            byJump[k][2] = byJump[k][2] + 1
            if outcome == "held" then byJump[k][1] = byJump[k][1] + 1 end
            if drop and drop.entered and drop.body and drop.body:find("pond$") then byJump[k][3] = byJump[k][3] + 1 end
        end
    end
    local bj = {}
    for _, jx in ipairs(plan.jumps) do
        local k = string.format("%.2f", jx)
        bj[#bj + 1] = string.format("%.1f short: %d/%d caught, %d into the pond", LIP - jx, byJump[k][1],
            byJump[k][2], byJump[k][3])
    end
    say("run-ups %s (the rope at x %.2f): %d of %d held; by the jump's place %s; %s", label, anchor[1], got, n,
        table.concat(bj, ", "), table.concat(rows, "; "))
    return got, n
end
local function runUps()
    local got, n = grid("r")
    check("the catch from a normal run-up", got >= math.ceil(n * (plan.catch_share or 0.9)), string.format(
        "%d of %d run-ups held (%.0f %%), the rope at x %.2f", got, n, 100 * got / math.max(1, n), anchor[1]))
    if plan.let_go then
        check("a running catch's let-go drops him into the pond", drops.n > 0 and drops.pool == drops.n and
            drops.hurt == 0, string.format(
            "all catches: %d of %d drops into the pond's water, %d with life lost; jumps pressed at x <= %.2f: %d "
            .. "of %d", drops.pool, drops.n, drops.hurt, plan.swing_from or -1e9, drops.earlyPool or 0,
            drops.early or 0))
    end
    if not swum then check("the swim east and the walk out up the shore", false, "no drop into the pond to swim from") end
    if plan.trace_hold then
        local flips, blips, jump, jolts, total, dangle, wall, dangleMo = 0, 0, 0, 0, 0, 0, 0, 0
        for _, h in ipairs(hangs) do
            flips, blips, jump = math.max(flips, h.flips), math.max(blips, h.blips), math.max(jump, h.jump)
            jolts = math.max(jolts, h.jolts)
            for m, n in pairs(h.modes) do
                total = total + n
                if m == "HANG2_GRIP2" or m == "HANG2_GRIP2_START" then dangle = dangle + n end
                if m == "GRIP2" or m == "GRIP2_Y_REVISE" then wall = wall + n end
            end
            for mo, n in pairs(h.motions) do
                if mo == "hang3" or mo == "hang3_loop" then dangleMo = dangleMo + n end
            end
        end
        -- steady: no pose flickering back and forth, and his body moves with the rope (a jolt is allowed at the catch
        -- and where the swing takes his feet to the bank, both the game's own motions)
        check("he hangs steadily: no pose or place alternating", #hangs > 0 and flips == 0 and blips == 0 and
            jolts <= (plan.jolts_max or 4), string.format("over %d hangs: the most in one hang of A-B-A mode/motion "
            .. "flips %d, blips %d, jolts %d; his root's largest move a tick beyond the held node's %.3f", #hangs, flips,
            blips, jolts, jump))
        -- the dangle is the free hang's own motions (hang3, hang3_loop); hang3_to_hang and GRIP2's grip_loop are his
        -- feet going to and resting on a wall (the bank, on a swing back over it)
        check("he dangles on the rope", total > 0 and dangleMo >= total * (plan.dangle_share or 0.8), string.format(
            "of %d hanging ticks, %d in the free hang's motions hang3 and hang3_loop; modes: %d HANG2_GRIP2 or "
            .. "_START, %d GRIP2 or GRIP2_Y_REVISE", total, dangleMo, dangle, wall))
    end
    if #holds > 0 and (plan.stick_hold or 0) > 0 then
        local span, near, slip, moved, with, without, nw, nwo = 0, 0, 0, 0, 0, 0, 0, 0
        for _, h in ipairs(holds) do
            span, near, slip = math.max(span, h.span), math.max(near, h.near), math.max(slip, h.slip)
            if h.nodes > 1 then moved = moved + 1 end
            if h.stick then with, nw = math.max(with, h.span), nw + 1 else without, nwo = math.max(without, h.span), nwo + 1 end
        end
        -- slip: his hands against where the grab put them, on the same pose (float noise only)
        check("he holds where he caught: no climbing or sliding along the rope", span < 0.3 and slip < 0.001 and
            moved == 0, string.format("over %d holds (%d with the stick up the rope for %d ticks, %d without): the "
                .. "grip's place along the rope moved at most %.4f (with the stick %.4f, without %.4f; bound 0.30), it "
                .. "slipped over the rope at most %.5f (bound 0.001); holds whose node changed %d; the nearest point on "
                .. "the nodes after the step moved at most %.2f", #holds, nw, plan.stick_hold, nwo, span, with, without,
                slip, moved, near))
    end
end

-- ---------------------------------------------------------------- rest: the camera
local REST_YAW = plan.rest_yaw or 270
local function cam()
    local c = cell.gcGlobalVar.cameraPos
    return { c[0], c[1], c[2] }
end
-- Where the camera stands against him: its distance, its height over his root and how far along the way his body faces
-- (1: in front of him, 0: at his side, -1: behind his back).
local function view(c, p)
    local dx, dz = c[1] - p.x, c[3] - p.z
    local dl = math.max(1e-6, math.sqrt(dx * dx + dz * dz))
    local face = (dx * math.sin(math.rad(REST_YAW)) + dz * math.cos(math.rad(REST_YAW))) / dl
    return math.sqrt(dx * dx + (c[2] - p.y) ^ 2 + dz * dz), c[2] - p.y, face
end
-- One rest from a camera start: beside the lounger, the camera turned by the right stick (start.rx, start.ry for
-- start.ticks; none: where the earlier part of the probe left it), then the action button; the camera each tick for 240
-- ticks of the rest. A calm view: still (every move under 0.002 a tick) from a tick no later than 60 to 240.
local function restCamera(start)
    local b = plan.beside
    toSite(b[1], b[2], b[3])
    steadyPlay(45)
    death(true)
    if (start.ticks or 0) > 0 then
        colossus.sticks { rx = start.rx or 0, ry = start.ry or 0, ticks = start.ticks }
        wait(start.ticks)
        colossus.sticks { ticks = 1 }
        wait(40)
    end
    local c0 = cam()
    local p0 = pl()
    local d0, h0, f0 = view(c0, p0)
    say("rest %s: beside it %s, the camera at %s, %.2f from him, %.2f over his root, %.2f along the facing he will "
        .. "lie in", start.name, fmt3({ p0.x, p0.y, p0.z }), fmt3(c0), d0, h0, f0)
    colossus.press("circle", 2)
    local at
    for i = 1, 60 do
        coroutine.yield()
        local p = pl()
        if p.mode == "SLEEP" and p.rest == "lounger" then
            at = i
            break
        end
    end
    if not at then
        check("rest " .. start.name .. ": a calm view within a second", false, "no rest")
        return
    end
    local prev, moves, rows = cam(), {}, {}
    local first, last
    for i = 1, 240 do
        coroutine.yield()
        local c = cam()
        moves[i] = math.sqrt((c[1] - prev[1]) ^ 2 + (c[2] - prev[2]) ^ 2 + (c[3] - prev[3]) ^ 2)
        prev = c
        if i == 60 then first = c end
        if i % 60 == 0 then musicNote("rest", i == 120) end
        last = c
        if i % 20 == 0 or i <= 5 then
            local d, h, f = view(c, pl())
            rows[#rows + 1] = string.format("%d: %s, %.2f from him, %.2f over, %.2f along, moved %.3f", i, fmt3(c), d,
                h, f, moves[i])
        end
    end
    local still = 241
    for i = 240, 1, -1 do
        if moves[i] >= 0.002 then break end
        still = i
    end
    local late = 0
    for i = 61, 240 do late = math.max(late, moves[i]) end
    local drift = math.sqrt((last[1] - first[1]) ^ 2 + (last[2] - first[2]) ^ 2 + (last[3] - first[3]) ^ 2)
    local d, h, f = view(last, pl())
    local p = pl()
    say("rest %s camera: lying from +%d at %s; %s", start.name, at, fmt3({ p.x, p.y, p.z }), table.concat(rows, "; "))
    check("rest " .. start.name .. ": a calm view within a second", still <= 60 and drift < 0.02, string.format(
        "still (every move under 0.002 a tick) from tick %d of the rest; largest move a tick over ticks 61..240 %.4f, "
        .. "drift %.3f; it stands %.2f from him, %.2f over his root, %.2f along his facing", still, late, drift, d, h, f))
    colossus.sticks { lx = -1, ly = 0, ticks = 30 }
    wait(300)
    colossus.sticks { ticks = 1 }
end

-- ---------------------------------------------------------------- main
local function main()
    local p0
    repeat
        steadyPlay(120)
        p0 = pl()
    until ((p0.x + 300) ^ 2 + (p0.z + 278) ^ 2) < 400 ^ 2
    say("STAGE in-play tick=%d", tick)
    calibrate()
    if PM then
        -- outside the music's circle, then a walk in to the east shore
        phase = "settle"
        assert(goTo(PM.from[1], PM.from[2], 270), "no ground outside the music's circle")
        steadyPlay(60)
        wait(240)
        phase = "outside"
        wait(120)
        say("STAGE pond-music walk in tick=%d from %.1f", tick, hdist(pl().x, pl().z, PM.x, PM.z))
        phase = "walk in"
        walkTo(PM.to[1], PM.to[2], 1.0, 900)
        phase = "pond"
        wait(PM.stand or 300)
    end
    assert(toSite(LIP - 5, LINE_Z, 90), "no ground at the run-up")
    steadyPlay(60)
    musicNote("arrival", true)
    if plan.ground ~= false then
        say("STAGE ground tick=%d", tick)
        ground()
    end
    if plan.ball ~= false then
        say("STAGE ball tick=%d", tick)
        ballFloat()
    end
    assert(findRope(), "no rope from beach_episode")
    for _ = 1, 600 do
        musicNote("by the rope", false)
        coroutine.yield()
    end
    musicNote("by the rope", true)
    say("STAGE run-ups tick=%d: the rope at %s, chain %d weight %.0f, %d nodes, tip at %s", tick, fmt3(anchor), CH,
        cloth.chain_state(CH).weight, #cloth.chain_state(CH).nodes,
        fmt3(cloth.chain_state(CH).nodes[#cloth.chain_state(CH).nodes]))
    ropeStill(600)
    phase = "run-ups"
    if plan.starts then runUps() end
    say("STAGE rest tick=%d", tick)
    phase = "rest"
    if plan.rest ~= false then
        for _, st in ipairs(plan.rest_starts or { { name = "as left" } }) do restCamera(st) end
    end
    if PM then
        say("STAGE pond-music walk out tick=%d", tick)
        steadyPlay(30)
        phase = "walk out"
        walkTo(PM.out[1], PM.out[2], 1.0, 1500)
        phase = "after"
        wait(PM.after or 300)
        pondMusicChecks()
    end
    if plan.music then
        local w = {}
        for k in pairs(musicSeen.where) do w[#w + 1] = k end
        table.sort(w)
        check("no colossus fight music at the pond", musicSeen.samples > 0 and musicSeen.fight == 0 and
            musicSeen.fightPkg == 0, string.format("%d samples (arrival, by the rope, the catch, the swing, the swim, "
            .. "the rest): a fight's channel playing in %d (%s), a fight's package standing in %d", musicSeen.samples,
            musicSeen.fight, table.concat(w, ","), musicSeen.fightPkg))
    end
    local _, _, sq = terrain.chip_at(POND.x, POND.z)
    say("STAGE done tick=%d fails=%d; variation now %d, the ground pieces' stage at the pond %s, the ground there from %s",
        tick, fails, u32("segmentVariationRequest"), tostring(placed.stage_at(POND.x, POND.z)),
        tostring(select(2, terrain.ground(POND.x, POND.z, 2))))
end

local co = coroutine.create(main)
mod.on_tick(function()
    tick = tick + 1
    if PM and phase ~= "start" and phase ~= "settle" and tick % 5 == 0 then pondMusicSample() end
    if coroutine.status(co) ~= "suspended" then return end
    local ok, err = coroutine.resume(co)
    if not ok then say("STAGE failed: %s", tostring(err)) end
end)
