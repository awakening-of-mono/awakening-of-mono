-- The effect probe, headless from a New Game on the field:
--   measure   the loaded particle rows, one row's record as the game holds it (effect.info), and that row played at a
--             place: its live particles each few ticks until its emitter ends, and the free particle records after;
--   mod       a mod effect from the same row with the mod's count, max_live, life, size, colour and a texture of
--             another loaded row, played on the player: every live particle's life, size and colour against the
--             mod's, the spawned count, the most alive at once, the end, the free records back, the record freed;
--   stop      an endless mod effect at a place, stopped by effect.stop: it ends and its particles return;
--   forget    effect.forget of both: no mod record held, every one built freed;
--   mod-texture (plan.mod_texture, with the terrain_pit sample enabled) a mod effect whose texture is the sample's own,
--             by each name the plan lists, played at its chip;
--   colossus  (plan.colossus) a colossus spawned from its stage: a row of its own sheet, endless on its highest node,
--             newborn particles at the node before and after the colossus moves; then the colossus despawned while
--             the effect plays: the emitter removed with the stage's sheet, the copy freed, no crash.
-- Test aids, all listed in the write-up: colossus.place_player (to the spot and to hold the player there),
-- colossus.spawn / place / despawn (the colossus the effect hangs on).
local tick = 0
local plan = json.load("plan.json") or {}

local function say(fmt, ...)
    log.info(string.format("[effect-probe] " .. fmt, ...))
end
local function wait(n)
    for _ = 1, n do coroutine.yield() end
end
local function pl()
    local ok, x, y, z, yaw, hp, grip, mode = pcall(colossus.player)
    if not ok then return nil end
    return { x = x, y = y, z = z, yaw = yaw, mode = mode, hp = hp }
end
local function u32(name) return mem.read_u32(mem.cell_info(name).address) end
local function steadyPlay(n)
    local steady = 0
    while steady < n do
        local p = pl()
        local playing = u32("vschedGameTimeExec") == 1 and u32("__gameMode") & 1 == 0
        steady = (playing and p and p.mode == "DEFAULT" and p.hp > 0) and steady + 1 or 0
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
local function near(a, b, tol) return a ~= nil and b ~= nil and math.abs(a - b) <= (tol or 1e-4) end
-- After a play ends: every particle record it held is back in the game's free pool or held by another emitter.
local function recordsBack(label, id)
    local s = effect.state(id)
    check(label, not s.alive and s.records_seen > 0 and s.records_free + s.records_reused == s.records_seen,
        string.format("%d records held, %d free now, %d in other emitters", math.tointeger(s.records_seen),
            math.tointeger(s.records_free), math.tointeger(s.records_reused)))
end

local SHOWN = { "count", "endless", "rate", "rate_random", "life", "life_random", "fade_in", "fade_out", "speed",
    "speed_random", "spread", "gravity", "size", "size_random", "grow", "grow_accel", "color_r", "color_g", "color_b",
    "color_r_random", "color_r_change", "alpha", "blend", "attach", "orient", "texture_slot" }
local function dumpInfo(label, info)
    say("%s: record 0x%08x (game 0x%08x)", label, math.tointeger(info.record), math.tointeger(info.game_record))
    for _, lk in ipairs({ "main", "sub" }) do
        local lod = info[lk]
        if lod then
            say("  %s: max_live %d, %d emitter(s)", lk, math.tointeger(lod.max_live), #lod.emitters)
            for i, e in ipairs(lod.emitters) do
                local parts = {}
                for _, k in ipairs(SHOWN) do parts[#parts + 1] = string.format("%s=%.4g", k, e[k]) end
                say("  %s[%d] texture '%s' %s", lk, i, e.texture, table.concat(parts, " "))
            end
        end
    end
end
local function sample(label, id)
    local s = effect.state(id)
    local p1 = s.particles[1]
    say("%s t=%d alive=%s live=%d spawned=%d finished=%d free=%d%s", label, tick, tostring(s.alive),
        math.tointeger(s.live), math.tointeger(s.spawned), math.tointeger(s.finished), math.tointeger(s.free_particles),
        p1 and string.format(" first{life %.3f age %.3f size %.4f rgb %.4f %.4f %.4f alpha %.4f pos %.2f %.2f %.2f}",
            p1.life, p1.age, p1.size, p1.color[1], p1.color[2], p1.color[3], p1.alpha, p1.pos[1], p1.pos[2],
            p1.pos[3]) or "")
    return s
end
-- Waits for a play's emitter to leave the game's lists (or n ticks); returns the ticks it took.
local function waitEnd(id, n, label)
    for i = 1, n do
        local s = effect.state(id)
        if not s.alive then return i end
        if i % 15 == 0 then sample(label, id) end
        coroutine.yield()
    end
    return nil
end

-- ---------------------------------------------------------------- a mod group's own texture (plan.mod_texture)
-- The terrain_pit sample's group, streamed in with its chip (X -200..-100, Z 100..200): its textures are exported
-- under the names its group.json gives. Each name is tried as a mod effect's texture.
local function modTexture(base)
    local names = plan.mod_texture
    say("STAGE mod-texture tick=%d", tick)
    goTo(-115, 185, 3600)
    local bottom
    for _ = 1, 1200 do
        bottom = colossus.terrain(0, -150, 150)
        if bottom and bottom < -3 then break end
        coroutine.yield()
    end
    check("the terrain_pit chip streamed in (its group loaded)", bottom ~= nil and bottom < -3,
        string.format("pit bottom %s", tostring(bottom)))
    -- the field's base may have streamed out here: any loaded row with an emitter
    local info0 = effect.info(base)
    if not (info0 and info0.main and #info0.main.emitters > 0) then
        base = nil
        for _, r in ipairs(colossus.effects()) do
            local inf = effect.info(r)
            if inf and inf.main and #inf.main.emitters > 0 then base, info0 = r, inf break end
        end
    end
    check("a particle row loaded at the chip", base ~= nil, base)
    if not base then return end
    say("mod texture base: %s", base)
    local baseSlot = info0.main.emitters[1].texture_slot
    local found = nil
    for i, name in ipairs(names) do
        local fxName = "probe_modtex_" .. i
        local ok, why = effect.define(fxName, { base = base, texture = name, count = 6, rate = 6, life = 2,
            life_random = 0 })
        local info = ok and effect.info(fxName) or nil
        local e = info and info.main and info.main.emitters[1]
        say("mod texture %s: define %s%s, slot %s", name, tostring(ok), why and (" (" .. why .. ")") or "",
            e and tostring(math.tointeger(e.texture_slot)) or "none")
        if e and e.texture_slot ~= baseSlot and not found then found = { fx = fxName, name = name, slot = e.texture_slot } end
    end
    check("a mod group's texture by name builds a mod effect", found ~= nil,
        found and string.format("%s in store slot %d (the base's slot %d)", found.name, math.tointeger(found.slot),
            math.tointeger(baseSlot)) or "no name resolved")
    if found then
        local p = pl()
        local id = effect.play(found.fx, { world = { p.x, p.y + 2, p.z + 4 } })
        check("it plays", id ~= nil)
        if id then
            wait(30)
            local s = sample("modtex", id)
            check("its particles spawn", s.spawned > 0, string.format("spawned %d", math.tointeger(s.spawned)))
            local took = waitEnd(id, 600, "modtex")
            check("it ends by itself", took ~= nil, string.format("%s ticks", tostring(took)))
            wait(2)
            recordsBack("its particle records all back", id)
        end
    end
    for i = 1, #names do effect.forget("probe_modtex_" .. i) end
    wait(2)
    local pool = effect.pool()
    check("the texture effects freed", pool.held == 0, string.format("built %d freed %d held %d", pool.built,
        pool.freed, pool.held))
end

-- ---------------------------------------------------------------- a colossus's row, on its node; unloaded mid-play
local function colossusEffect(sx, sz)
    say("STAGE colossus tick=%d", tick)
    local gy = goTo(sx, sz, 3600)
    steadyPlay(30)
    local before = {}
    for _, r in ipairs(colossus.effects()) do before[r] = true end
    local cx, cz = sx + 30, sz
    local h, err = colossus.spawn { stage = plan.colossus.stage, object = plan.colossus.object, x = cx, z = cz,
        scale = plan.colossus.scale or 1 }
    check("colossus spawn", h ~= nil, err)
    if not h then return end
    local st
    for _ = 1, 3600 do
        st = colossus.state(h)
        if st ~= "loading" then break end
        coroutine.yield()
    end
    check("colossus ready", st == "ready", st)
    if st ~= "ready" then return end
    wait(30)
    local added = {}
    for _, r in ipairs(colossus.effects()) do
        if not before[r] then added[#added + 1] = r end
    end
    say("rows the colossus's stage brought: %d: %s", #added, table.concat(added, ", ", 1, math.min(#added, 24)))
    local base = nil
    for _, r in ipairs(added) do
        local info = effect.info(r)
        if info and info.main and #info.main.emitters >= 1 then base = r break end
    end
    check("a row of the colossus's own sheet", base ~= nil, base)
    if not base then return end
    -- the node: the highest of the first 40 skeleton nodes, away from the root
    local node, nodeY = nil, -1e9
    for i = 0, 40 do
        local ok, x, y, z = pcall(colossus.node, h, i)
        if ok and type(y) == "number" and y > nodeY then node, nodeY = i, y end
    end
    local _, rx, ry, rz = pcall(colossus.position, h)
    say("colossus root %.2f %.2f %.2f; node %s at y %.2f", rx or 0, ry or 0, rz or 0, tostring(node), nodeY)
    local ok, why = effect.define("probe_colossus", { base = base, endless = true, rate = 20, life = 0.5,
        life_random = 0, speed = 0, speed_random = 0, spread = 0, gravity = 0, gravity_random = 0, max_live = 40 })
    check("define on the colossus's row", ok, why)
    local id, px, py, pz = effect.play("probe_colossus", { colossus = h, node = node })
    check("plays on the colossus's node", id ~= nil, id and string.format("at %.2f %.2f %.2f", px, py, pz) or px)
    if not id then return end
    -- newborn particles against the node, before and after the colossus is moved 12 units
    local function newbornVsNode(label)
        local best = nil
        for _ = 1, 30 do
            coroutine.yield()
            local s = effect.state(id)
            for _, q in ipairs(s.particles) do
                if q.age <= 0.05 then
                    local nx, ny, nz = colossus.node(h, node)
                    local d = math.sqrt((q.pos[1] - nx) ^ 2 + (q.pos[2] - ny) ^ 2 + (q.pos[3] - nz) ^ 2)
                    if not best or d < best.d then best = { d = d, q = q, n = { nx, ny, nz } } end
                end
            end
        end
        check(label, best ~= nil and best.d < 1.0, best and string.format(
            "newborn at %.2f %.2f %.2f, node at %.2f %.2f %.2f, %.3f apart", best.q.pos[1], best.q.pos[2],
            best.q.pos[3], best.n[1], best.n[2], best.n[3], best.d) or "no newborn seen")
        return best
    end
    wait(20)
    local b1 = newbornVsNode("newborn particles at the node")
    colossus.place(h, { x = cx + 12, z = cz })
    wait(20)
    local b2 = newbornVsNode("newborn particles at the node after the colossus moved")
    if b1 and b2 then
        say("node moved %.2f units; newborns moved %.2f", math.sqrt((b2.n[1] - b1.n[1]) ^ 2 + (b2.n[3] - b1.n[3]) ^ 2),
            math.sqrt((b2.q.pos[1] - b1.q.pos[1]) ^ 2 + (b2.q.pos[3] - b1.q.pos[3]) ^ 2))
    end
    -- unload the colossus (its stage, and the sheet the copy's base row lives in) while the effect still plays
    local s0 = sample("colossus fx before despawn", id)
    local pool0 = effect.pool()
    say("pool before despawn: built %d freed %d held %d plays %d", pool0.built, pool0.freed, pool0.held, pool0.plays)
    check("still playing when the colossus goes", s0.alive and s0.live > 0)
    check("despawn", colossus.despawn(h))
    local gone, aliveAt = nil, nil
    for i = 1, 900 do
        local s = effect.state(id)
        if s.alive then aliveAt = i end
        if colossus.state(h) == "gone" then gone = i break end
        coroutine.yield()
    end
    check("colossus gone", gone ~= nil, string.format("after %s ticks", tostring(gone)))
    wait(10)
    local s1 = effect.state(id)
    local pool1 = effect.pool()
    say("pool after despawn: built %d freed %d held %d plays %d free particles %d", pool1.built, pool1.freed,
        pool1.held, pool1.plays, pool1.free_particles)
    check("its emitter removed with the stage", not s1.alive, string.format("last alive at tick %s of the unload",
        tostring(aliveAt)))
    check("its copy freed", pool1.held == pool0.held - 1, string.format("held %d -> %d", pool0.held, pool1.held))
    check("its records back", s1.records_seen > 0 and s1.records_free + s1.records_reused == s1.records_seen,
        string.format("%d seen, %d free, %d reused", math.tointeger(s1.records_seen), math.tointeger(s1.records_free),
            math.tointeger(s1.records_reused)))
    local again, why2 = effect.play("probe_colossus", { world = { sx, gy + 2, sz } })
    check("no longer plays with its base unloaded", again == nil, tostring(why2))
    effect.forget("probe_colossus")
    wait(120)
    check("still running 120 ticks later", pl() ~= nil)
end

local function extras(base)
    if plan.mod_texture then modTexture(base) end
    if plan.colossus then colossusEffect(plan.spot[1], plan.spot[2]) end
end

local function main()
    local p0
    repeat
        steadyPlay(120)
        p0 = pl()
    until ((p0.x + 300) ^ 2 + (p0.z + 278) ^ 2) < 400 ^ 2
    say("STAGE in-play tick=%d", tick)
    local sx, sz = plan.spot[1], plan.spot[2]
    local gy = goTo(sx, sz, 3600)
    assert(gy, "no ground at the spot")
    steadyPlay(60)
    local lo, hi = gy, gy
    for _, d in ipairs({ { 6, 0 }, { -6, 0 }, { 0, 6 }, { 0, -6 } }) do
        local y = colossus.terrain(0, sx + d[1], sz + d[2]) or gy
        lo, hi = math.min(lo, y), math.max(hi, y)
    end
    say("STAGE field tick=%d ground %.3f (within 6 units: %.3f..%.3f)", tick, gy, lo, hi)

    -- ---------------------------------------------------------------- measure
    local rows = colossus.effects()
    say("loaded particle rows: %d", #rows)
    if plan.list then
        for i = 1, #rows, 8 do
            say("  rows %d: %s", i, table.concat(rows, ", ", i, math.min(i + 7, #rows)))
        end
    end
    -- The base: the plan's, else the first row with one emitter that ends by itself and draws a texture. Another
    -- row's different texture is the mod effect's texture.
    local base, baseInfo, fallback = plan.base ~= "" and plan.base or nil, nil, nil
    local texNames = {}
    for _, r in ipairs(rows) do
        local info = effect.info(r)
        if info and info.main then
            for _, e in ipairs(info.main.emitters) do
                if e.texture ~= "" then texNames[e.texture] = texNames[e.texture] or r end
            end
            local e1 = info.main.emitters[1]
            if #info.main.emitters == 1 and e1.endless == 0 and e1.count > 0 then
                if not base and e1.texture ~= "" then base = r end
                fallback = fallback or r
            end
        end
    end
    base = base or fallback
    assert(base, "no particle row suits the probe")
    baseInfo = effect.info(base)
    dumpInfo("game row " .. base, baseInfo)
    local baseTex = baseInfo.main.emitters[1].texture
    local tex = plan.texture ~= "" and plan.texture or nil
    if not tex then
        for name, _ in pairs(texNames) do
            if name ~= baseTex then tex = name break end
        end
    end
    say("textures named by the loaded rows: %s; the mod's: %s", (function()
        local t = {}
        for n, r in pairs(texNames) do t[#t + 1] = n .. "<" .. r end
        table.sort(t)
        return table.concat(t, ", ")
    end)(), tostring(tex))

    local fwd = { sx, gy + 2.5, sz + 4 }
    local pool0 = effect.pool()
    say("pool before: free %d", math.tointeger(pool0.free_particles))
    local gid, gx, gyy, gz = effect.play(base, { world = fwd })
    check("game row plays", gid ~= nil, gid and string.format("id %d at %.2f %.2f %.2f", gid, gx, gyy, gz) or gx)
    if gid then
        for _ = 1, 4 do
            wait(5)
            local s = sample("game", gid)
            for k = 1, math.min(#s.particles, 3) do
                local q = s.particles[k]
                say("  game particle %d: life %.3f age %.3f size %.4f rgb %.4f %.4f %.4f alpha %.4f", k, q.life,
                    q.age, q.size, q.color[1], q.color[2], q.color[3], q.alpha)
            end
        end
        local took = waitEnd(gid, 2400, "game")
        say("game row ended after %s more ticks", tostring(took))
        wait(2)
        recordsBack("game row's particle records all back", gid)
    end

    -- ---------------------------------------------------------------- mod
    local e1 = baseInfo.main.emitters[1]
    local want = { count = 12, max_live = 12, life = 4, size = e1.size * 2 + 0.5, color = { 0.9, 0.15, 0.1 } }
    local def = {
        base = base, texture = tex, max_live = want.max_live, count = want.count, rate = 6, life = want.life,
        life_random = 0, size = want.size, size_random = 0, grow = 0, grow_random = 0, grow_accel = 0,
        color = want.color, color_random = 0, color_change = { 0, 0, 0 },
    }
    local ok, why = effect.define("probe_red", def)
    check("define", ok, why)
    local info = effect.info("probe_red")
    dumpInfo("mod effect probe_red", info)
    local m = info.main.emitters[1]
    check("record holds the mod's values", m.count == 12 and m.endless == 0 and near(m.life, want.life) and
        near(m.size, want.size) and near(m.color_r, 0.9) and near(m.color_g, 0.15) and near(m.color_b, 0.1) and
        info.main.max_live == 12, string.format("count %d life %.3f size %.4f rgb %.3f %.3f %.3f max_live %d", m.count,
        m.life, m.size, m.color_r, m.color_g, m.color_b, info.main.max_live))
    if tex then
        check("texture from another row", m.texture == tex and m.texture_slot ~= e1.texture_slot,
            string.format("'%s' slot %d (base '%s' slot %d)", m.texture, m.texture_slot, e1.texture, e1.texture_slot))
    end
    check("game row untouched", effect.info(base).main.emitters[1].life == e1.life and
        effect.info(base).main.emitters[1].texture_slot == e1.texture_slot)

    local pool1 = effect.pool()
    local id = effect.play("probe_red", { player = true, at = { 0, 1.5, 0 } })
    check("mod effect plays on the player", id ~= nil)
    local maxLive, bad, seen, newest = 0, 0, 0, nil
    local lastSpawned = 0
    local moved, follow = nil, nil
    for i = 1, 900 do
        if i == 60 then
            colossus.place_player(sx + 10, gy + 1.5, sz, 0)
            moved = tick
        end
        local s = effect.state(id)
        if not s.alive then break end
        lastSpawned = math.tointeger(s.spawned)
        maxLive = math.max(maxLive, s.live)
        for _, q in ipairs(s.particles) do
            seen = seen + 1
            if not near(q.life, want.life) or not near(q.size, want.size) then bad = bad + 1 end
            if q.age <= 0.1 then newest = q end
            if moved and tick >= moved + 10 and q.age <= 0.1 and not follow then
                local p = pl()
                follow = { q.pos[1], q.pos[3], p.x, p.z }
            end
        end
        if tick % 20 == 0 then sample("mod", id) end
        coroutine.yield()
    end
    local s = effect.state(id)
    check("mod particles carry life and size", seen > 0 and bad == 0,
        string.format("%d particle readings, %d off", seen, bad))
    check("newborn particles follow the player", follow ~= nil and math.abs(follow[1] - follow[3]) < 2 and
        math.abs(follow[2] - follow[4]) < 2, follow and string.format("born at x %.2f z %.2f, player at x %.2f z %.2f",
        follow[1], follow[2], follow[3], follow[4]) or "none born after the move")
    check("max alive at once within max_live", maxLive > 0 and maxLive <= 12, string.format("max %d", maxLive))
    if newest then
        check("a newborn particle's colour is the mod's", near(newest.color[1], 0.9) and near(newest.color[2], 0.15) and
            near(newest.color[3], 0.1), string.format("age %.3f rgb %.4f %.4f %.4f", newest.age, newest.color[1],
            newest.color[2], newest.color[3]))
    else
        check("a newborn particle seen", false)
    end
    check("mod effect ended by itself", not s.alive)
    wait(2)
    check("it emitted count particles", lastSpawned == want.count, string.format("spawned %d", lastSpawned))
    recordsBack("mod effect's particle records all back", id)

    -- ---------------------------------------------------------------- stop
    ok, why = effect.define("probe_endless", { base = base, endless = true, rate = 4, life = 1, life_random = 0 })
    check("define endless", ok, why)
    local pool2 = effect.pool()
    local id2 = effect.play("probe_endless", { world = fwd })
    check("endless plays", id2 ~= nil)
    wait(90)
    local s2 = sample("endless", id2)
    check("endless still emitting after 90 ticks", s2.alive and s2.finished == 0 and s2.live > 0,
        string.format("live %d", math.tointeger(s2.live)))
    check("effect.stop", effect.stop(id2))
    local took = waitEnd(id2, 600, "endless")
    check("stopped effect ends", took ~= nil, string.format("%s ticks", tostring(took)))
    wait(2)
    recordsBack("stopped effect's particle records all back", id2)

    -- ---------------------------------------------------------------- forget
    local before = effect.pool()
    say("pool before forget: built %d freed %d held %d plays %d", before.built, before.freed, before.held, before.plays)
    check("forget", effect.forget("probe_red") == 1 and effect.forget("probe_endless") == 1)
    wait(2)
    local after = effect.pool()
    say("pool after forget: built %d freed %d held %d plays %d free particles %d", after.built, after.freed, after.held,
        after.plays, after.free_particles)
    check("every mod record freed", after.held == 0 and after.freed == after.built and after.built >= 2 and
        after.plays == 0)
    check("forgotten effect no longer plays", effect.play("probe_red", { world = fwd }) == nil)
    extras(base)
    say("STAGE done tick=%d fails=%d", tick, fails)
end

local co = coroutine.create(main)
mod.on_tick(function()
    tick = tick + 1
    if coroutine.status(co) ~= "suspended" then return end
    local ok, err = coroutine.resume(co)
    if not ok then say("STAGE failed: %s", tostring(err)) end
end)
