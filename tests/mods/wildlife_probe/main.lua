-- Headless test of the creatures and agro tables, from a New Game at the
-- shrine. Each stage logs "STAGE <name>"; the counts and positions come from creatures.list and agro.state.
-- In play, not the title's attract demo (whose player also stands in DEFAULT): the game clock runs, the demo bit is
-- clear.
local function inPlay()
    return mem.read_u32(mem.cell_info("vschedGameTimeExec").address) == 1 and
        mem.read_u32(mem.cell_info("__gameMode").address) & 1 == 0
end
local tick = 0

local function say(fmt, ...)
    log.info(string.format("[wl-probe] " .. fmt, ...))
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

local function census(label)
    local st = creatures.state()
    local list = creatures.list()
    local by = {}
    for _, c in ipairs(list) do
        local k = c.kind .. "#" .. c.type
        by[k] = (by[k] or 0) + 1
    end
    local keys = {}
    for k, n in pairs(by) do keys[#keys + 1] = k .. "=" .. n end
    table.sort(keys)
    say("%s: active %s locked %s live %d areas %d | %s", label, tostring(st.active), tostring(st.locked), st.live,
        st.areas, table.concat(keys, " "))
    return list
end
local function showCreature(label, c)
    say("%s: obj %d %s (type %d) at %.2f %.2f %.2f area %d point %d spawn %s", label, c.obj, c.name, c.type, c.x, c.y,
        c.z, c.area, c.point, tostring(c.spawn))
end
local function find(pred)
    for _, c in ipairs(creatures.list()) do
        if pred(c) then return c end
    end
end
local function agroLine(label)
    local a = agro.state()
    if not a then
        say("%s: Agro not in the world", label)
        return nil
    end
    local p = player()
    say("%s: Agro at %.2f %.2f %.2f yaw %.1f speed %.3f riding %s called %s stand_by %s life %.1f | player %s at %.2f %.2f %.2f, %.2f away",
        label, a.x, a.y, a.z, a.yaw, a.speed, tostring(a.riding), tostring(a.called), tostring(a.stand_by), a.life,
        a.player_mode, p.x, p.y, p.z, dist(a, p))
    return a
end

local function main()
    stage("start")
    local steady = 0
    -- In the world: the manager runs unlocked with area tables loaded (the opening's ride stands outside it).
    while steady < 300 do
        local ok, p = pcall(player)
        local st = creatures.state()
        steady = (ok and p.mode == "DEFAULT" and p.hp > 0 and inPlay() and st.active and not st.locked and st.areas > 0)
            and steady + 1 or 0
        if tick % 600 == 0 then
            say("waiting: mode %s areas %d locked %s", ok and p.mode or "?", st.areas, tostring(st.locked))
        end
        coroutine.yield()
    end
    stage("in-play")
    local p0 = player()
    say("player at %.2f %.2f %.2f yaw %.1f", p0.x, p0.y, p0.z, p0.yaw)

    -- A. What the game has.
    for _, k in ipairs(creatures.kinds()) do
        say("kind %d %s | %s | tracked %s pool %d stage %d tail %s loaded %d", k.type, k.kind, k.name,
            tostring(k.tracked), k.pool, k.stage, tostring(k.tail_stage), k.loaded)
    end
    for i = 1, 4 do
        local list = census("census " .. i)
        if i == 4 then
            for _, c in ipairs(list) do showCreature("  out", c) end
        end
        wait(150)
    end
    agroLine("agro at start")
    stage("measure")

    -- B1. A lizard and a bird spawned near the player.
    local p = player()
    local lx, lz = p.x + 6, p.z + 6
    local ly = p.y
    local lizard = creatures.spawn { kind = "lizard", x = lx, y = ly, z = lz }
    local bird = creatures.spawn { kind = "bird", x = p.x - 8, y = p.y + 3, z = p.z + 4, count = 3 }
    say("spawned lizard %d at %.2f %.2f %.2f, birds %d", lizard, lx, ly, lz, bird)
    local got
    for i = 1, 600 do
        coroutine.yield()
        got = find(function(c) return c.spawn == lizard end)
        if got then
            say("lizard made after %d ticks", i)
            break
        end
    end
    if not got then
        say("FAIL: no lizard of spawn %d after 600 ticks", lizard)
    else
        showCreature("lizard", got)
        local first = { x = got.x, z = got.z }
        local moved = 0
        for i = 1, 20 do
            wait(30)
            local c = find(function(x) return x.obj == got.obj end)
            if not c then
                say("lizard gone at sample %d", i)
                break
            end
            moved = math.max(moved, dist(c, first))
            say("lizard +%d: %.2f %.2f %.2f, %.2f from where it was made", i * 30, c.x, c.y, c.z, dist(c, first))
        end
        say("lizard on its own: moved up to %.2f", moved)
        -- Walk the player onto it: a lizard runs from the player.
        local c = find(function(x) return x.obj == got.obj end)
        if c then
            local before = { x = c.x, z = c.z }
            colossus.place_player(c.x - 1.5, c.y + 1, c.z - 1.5, 45)
            local far = 0
            for i = 1, 10 do
                wait(15)
                local d = find(function(x) return x.obj == got.obj end)
                if d then
                    far = math.max(far, dist(d, before))
                    say("lizard with the player beside it +%d: %.2f %.2f %.2f, %.2f from before", i * 15, d.x, d.y, d.z,
                        dist(d, before))
                end
            end
            say("lizard with the player beside it: moved up to %.2f", far)
        end
    end
    local birds = 0
    for _, c in ipairs(creatures.list()) do
        if c.spawn == bird then
            birds = birds + 1
            showCreature("bird", c)
        end
    end
    say("birds of spawn %d out: %d", bird, birds)
    census("after spawns")
    stage("spawn")

    -- B2. Despawn the lizard, take a game creature away, give it back.
    colossus.place_player(p.x, p.y + 1, p.z, p.yaw)
    wait(30)
    creatures.despawn(lizard)
    local goneAt
    for i = 1, 300 do
        coroutine.yield()
        if not find(function(c) return c.spawn == lizard end) then
            goneAt = i
            break
        end
    end
    say("lizard despawned: %s", goneAt and ("gone after " .. goneAt .. " ticks") or "FAIL still out")
    local game = find(function(c) return c.spawn == nil end)
    if game then
        showCreature("taking away", game)
        creatures.remove(game.obj)
        local gone
        for i = 1, 300 do
            coroutine.yield()
            if not find(function(c) return c.obj == game.obj end) then
                gone = i
                break
            end
        end
        say("game creature removed: %s", gone and ("gone after " .. gone .. " ticks") or "FAIL still out")
        census("after remove")
        local n = creatures.restore()
        say("restore undid %d", n)
        local back
        for i = 1, 600 do
            coroutine.yield()
            if find(function(c) return c.area == game.area and c.point == game.point end) then
                back = i
                break
            end
        end
        say("game creature back: %s", back and ("after " .. back .. " ticks") or "not within 600 ticks")
    else
        say("no game creature out to take away")
    end
    census("after restore")
    stage("remove")

    -- C. Agro: away from the player, called, placed, ridden.
    local a = agroLine("agro before")
    if a then
        p = player()
        -- A spot about 30 away on ground near the player's height.
        local ax, ay, az
        for k = 0, 15 do
            local ang = k * math.pi / 8
            local x, z = p.x + 30 * math.sin(ang), p.z + 30 * math.cos(ang)
            local y = colossus.terrain(0, x, z)
            if y and math.abs(y - p.y) < 3 then
                ax, ay, az = x, y, z
                break
            end
        end
        say("agro spot: %s", ax and string.format("%.1f %.1f %.1f", ax, ay, az) or "none")
        if ax then agro.place(ax, ay + 1, az, 0) end
        wait(90)
        agroLine("agro placed")
        agro.call()
        local closest = 1e9
        for i = 1, 30 do
            wait(30)
            local s = agroLine("agro called +" .. i * 30)
            if s then closest = math.min(closest, dist(s, player())) end
        end
        say("agro call: came to within %.2f", closest)
        stage("call")
        -- Mount: stand beside her, facing her, and press triangle (the standing mount).
        local riding = false
        for _, side in ipairs({ -1.1, 1.1 }) do
            a = agro.state()
            local yaw = math.rad(a.yaw)
            local rx, rz = math.cos(yaw), -math.sin(yaw)
            local px, pz = a.x + side * rx, a.z + side * rz
            local face = math.deg(math.atan(a.x - px, a.z - pz))
            colossus.place_player(px, player().y + 0.5, pz, face)
            wait(20)
            colossus.press("triangle", 4)
            for _ = 1, 8 do
                wait(30)
                local s = agroLine("mount side " .. side)
                if s and s.riding then riding = true end
            end
            if riding then break end
        end
        say("mounted: %s", tostring(riding))
        if riding then
            colossus.press("cross", 4)
            colossus.sticks { ly = -1, ticks = 120 }
            for i = 1, 8 do
                wait(15)
                agroLine("riding, stick forward +" .. i * 15)
            end
            local ok, err = pcall(agro.place, 0, 0, 0, 0)
            say("place while riding: %s", ok and "accepted (WRONG)" or ("refused: " .. tostring(err)))
            -- C2. A mod colossus whose table brain changes mode on PlayerRidingHorse.
            local rp = player()
            local cx, cz
            for k = 0, 15 do
                local ang = k * math.pi / 8
                local x, z = rp.x + 70 * math.sin(ang), rp.z + 70 * math.cos(ang)
                local y = colossus.terrain(0, x, z)
                if y and math.abs(y - rp.y) < 6 then
                    cx, cz = x, z
                    break
                end
            end
            say("colossus spot: %s", cx and string.format("%.1f %.1f", cx, cz) or "none")
            local okSpawn, h = pcall(colossus.spawn, { stage = 221, object = "DORMIN_P", x = cx or rp.x + 70,
                z = cz or rp.z, scale = 3, feet = { 2, 4, 6, 8 } })
            say("colossus spawn: %s %s", tostring(okSpawn), tostring(h))
            if okSpawn then
                local st, why
                for _ = 1, 1200 do
                    coroutine.yield()
                    st, why = colossus.state(h)
                    if st == "ready" or st == "failed" then break end
                end
                say("colossus %d: %s %s", h, tostring(st), tostring(why))
                if st == "ready" then
                    colossus.brain(h, {
                        start = "afoot",
                        motions = { stand = { anim = "stand" }, roar = { anim = "whistle" } },
                        modes = {
                            afoot = { motion = "stand", look = false,
                                go = { { to = "mounted", when = { { "PlayerRidingHorse" } } } } },
                            mounted = { motion = "roar", look = false,
                                go = { { to = "afoot", when = { { "PlayerRidingHorse", expect = false } } } } },
                        },
                    })
                    for i = 1, 6 do
                        wait(30)
                        local m = colossus.brain_state(h)
                        local a2 = agro.state()
                        say("brain while riding +%d: mode %s | riding %s player %s", i * 30, tostring(m),
                            tostring(a2 and a2.riding), a2 and a2.player_mode or "?")
                    end
                    -- The bow from the saddle: d-pad right selects the next weapon, square draws.
                    colossus.press("right", 4)
                    wait(40)
                    colossus.press("square", 30)
                    for i = 1, 4 do
                        wait(10)
                        local a2 = agro.state()
                        say("bow riding +%d: player %s riding %s", i * 10, a2 and a2.player_mode or "?",
                            tostring(a2 and a2.riding))
                    end
                    wait(60)
                    -- Off her: triangle dismounts.
                    colossus.press("triangle", 4)
                    for i = 1, 8 do
                        wait(30)
                        local m = colossus.brain_state(h)
                        local a2 = agro.state()
                        say("brain after dismount +%d: mode %s | riding %s player %s", i * 30, tostring(m),
                            tostring(a2 and a2.riding), a2 and a2.player_mode or "?")
                    end
                    colossus.brain(h, nil)
                end
                colossus.despawn(h)
                for _ = 1, 600 do
                    coroutine.yield()
                    if colossus.state(h) == "gone" then break end
                end
                say("colossus %d: %s", h, tostring(colossus.state(h)))
            end
        end
        stage("ride")
    end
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
