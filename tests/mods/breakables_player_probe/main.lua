-- Probe of breakables, headless, from a New Game straight to Cenobia's
-- arena outside her fight: (1) a pole broken animated, its fall's motion in a stage the host loads first; (2) the
-- tower's three rows broken one by one, halves first; (3) an added RUINS_WALL_C hit by the player's sword before
-- placed.breaks_by (the control) and after it. "STAGE done" ends the run.
local tick = 0
local plan = json.load("plan.json") or {}
local STAGE = 364 -- C2_SUB_COMMON_LAYOUT: Cenobia's ruins

local function say(fmt, ...)
    log.info(string.format("[breakables-player] " .. fmt, ...))
end
local function stage(name)
    say("STAGE %s tick=%d", name, tick)
end
local function wait(n)
    for _ = 1, n do
        coroutine.yield()
    end
end
local function player()
    local x, y, z, yaw, hp, grip, mode = colossus.player()
    return { x = x, y = y, z = z, yaw = yaw, hp = hp, grip = grip, mode = mode }
end
local function fmt(v)
    return v and string.format("%.2f", v) or "-"
end
local function tops(x, y, z, what)
    local out = {}
    for _, d in ipairs({ { 0, 0 }, { 2, 0 }, { -2, 0 }, { 0, 2 }, { 0, -2 } }) do
        out[#out + 1] = fmt(placed.ground(x + d[1], z + d[2], y + 60))
    end
    say("%s: tops at (%.2f, %.2f) centre +x -x +z -z: %s", what, x, z, table.concat(out, " "))
end
local began = false
mod.on_state_loaded(function()
    began = true
end)

local attacks, rays = {}, 0
local function watchAttacks()
    local ok, h = pcall(hook.observe, "SendCharaAttackMsg", function(calls)
        for i = 1, #calls do
            local c = calls[i]
            attacks[#attacks + 1] = string.format("from 0x%08x to 0x%08x kind %s", c.attackObj or 0,
                c.targetObj or 0, tostring(c.param5))
        end
    end)
    local ok2, h2 = pcall(hook.observe, "handleCollisionTwoBoneRayWeapon", function(calls)
        rays = rays + #calls
    end)
    say("observe SendCharaAttackMsg %s %s, handleCollisionTwoBoneRayWeapon %s %s", tostring(ok), tostring(h), tostring(ok2),
        tostring(h2))
    return { ok and h or nil, ok2 and h2 or nil }
end
-- The object's animation (its CharacterClass at +0x90: the current motion at +0x250, its frame at +0x258).
local function anim(obj)
    return string.format("anim 0x%08x frame %.2f", mem.read_u32(obj + 0x250), mem.read_f32(obj + 0x258))
end

local function main()
    stage("start")
    while not began do coroutine.yield() end
    local steady = 0
    while steady < 300 do
        local ok, p = pcall(player)
        steady = (ok and p.mode == "DEFAULT" and p.hp > 0) and steady + 1 or 0
        coroutine.yield()
    end
    stage("in-play")
    local deathCell = mem.cell_info("playerEnableDeath").address
    local deathOn = mem.read_u32(deathCell)
    mem.write_u32(deathCell, 0)

    local c = { 1515, -1500 }
    local gy
    for i = 1, 1800 do
        colossus.place_player(c[1], 400, c[2], 0)
        coroutine.yield()
        gy = i >= 30 and colossus.terrain(0, c[1], c[2]) or nil
        if gy then
            for _ = 1, 60 do
                colossus.place_player(c[1], 400, c[2], 0)
                coroutine.yield()
            end
            gy = colossus.terrain(0, c[1], c[2]) or gy
            break
        end
    end
    colossus.place_player(c[1], (gy or 30) + 1.5, c[2], 0)
    wait(900)
    local p = player()
    say("arena: player at (%.2f, %.2f, %.2f)", p.x, p.y, p.z)

    local pole, towers = nil, {}
    local list = placed.near(c[1], c[2], 120)
    for _, o in ipairs(list) do
        if o.breakable or (o.id and o.id:find("#2%d$")) then
            say("near %s %s [%s] %s at (%.2f, %.2f, %.2f) story_flag %s", o.id, o.object, o.kind, o.def, o.x, o.y,
                o.z, tostring(o.story_flag))
        end
        if o.object == "RUINS_POLE_B1" then pole = o end
        if o.object and o.object:find("^RUINS_TOWER_C2") then towers[#towers + 1] = o end
    end
    -- The tower's rows (C2_SUB_COMMON_LAYOUT #25..#27) stand at the area's base: look wider.
    for _, r in ipairs({ 300, 600 }) do
        local wide, more = placed.near(c[1], c[2], r)
        local n = 0
        for _, o in ipairs(wide) do
            if o.object and o.object:find("^RUINS_TOWER_C2") then
                n = n + 1
                say("wide %d: %s %s [%s] %s at (%.2f, %.2f, %.2f) breakable %s story_flag %s", r, o.id, o.object,
                    o.kind, o.def, o.x, o.y, o.z, tostring(o.breakable), tostring(o.story_flag))
                if #towers < 3 and r == 600 then towers[#towers + 1] = o end
            end
        end
        say("wide %d: %d objects (more %s), %d tower rows", r, #wide, tostring(more), n)
    end
    say("near: %d objects, pole %s, tower rows %d", #list, pole and pole.id or "-", #towers)

    -- (1) The pole animated: its motion's stage is loaded first.
    if pole and not plan.skip_pole then
        tops(pole.x, pole.y, pole.z, "pole whole")
        local taker
        local okObs, obs = pcall(hook.observe, "CheckDamageLetter", function(calls)
            for i = 1, #calls do
                taker = taker or calls[i].obj
            end
        end)
        local ok, note = placed.destruct(pole.id)
        say("destruct %s: %s %s", pole.id, tostring(ok), tostring(note))
        for i = 1, plan.pole_ticks or 900 do
            coroutine.yield()
            if i % 30 == 0 then
                tops(pole.x, pole.y, pole.z, string.format("pole %d ticks after", i))
                if taker then say("pole taker 0x%08x %s", taker, anim(taker)) end
            end
        end
        if okObs then hook.remove(obs) end
    end

    -- (2) The tower: each half, then the whole.
    table.sort(towers, function(a, b) return #a.object > #b.object end)
    for _, t in ipairs(towers) do
        tops(t.x, t.y, t.z, t.object .. " before")
        local ok, note = placed.destruct(t.id)
        say("destruct %s %s: %s %s", t.id, t.object, tostring(ok), tostring(note))
        for i = 1, 450 do
            coroutine.yield()
            if i % 150 == 0 then
                tops(t.x, t.y, t.z, string.format("%s %d ticks after", t.object, i))
            end
        end
    end

    -- (3) An added wall hit by the sword: first with no breaks_by (the game's own way), then with it.
    local w = plan.wall or { 1470, 30, -1500 }
    local function swing(what, n)
        attacks, rays = {}, 0
        local obs = watchAttacks()
        local at = plan.stand or { 3, 1.3 }
        for _, yaw in ipairs(plan.yaws or { 0, 90, 180, 270 }) do
            colossus.place_player(w[1] + at[1], w[2] + 1, w[3] + at[2], yaw)
            wait(40)
            colossus.press("square", 6) -- draws the sword
            wait(60)
            for _ = 1, n or 3 do
                colossus.press("square", 6)
                wait(10)
                local q = player()
                say("%s, yaw %d: after a press mode %s at (%.2f, %.2f, %.2f) yaw %.1f", what, yaw, q.mode, q.x, q.y,
                    q.z, q.yaw)
                wait(60)
            end
            say("%s, yaw %d: %d attack(s), %d sword ray(s) so far", what, yaw, #attacks, rays)
        end
        for _, h in ipairs(obs) do hook.remove(h) end
        for i = 1, math.min(#attacks, 12) do
            say("%s: attack %s", what, attacks[i])
        end
    end
    local id = placed.add { object = "RUINS_WALL_C", stage = STAGE, x = w[1], y = w[2], z = w[3] }
    for _ = 1, 1800 do
        local done = false
        for _, a in ipairs(placed.added()) do
            if a.id == id and a.placed then done = true end
        end
        if done then break end
        coroutine.yield()
    end
    wait(60)
    tops(w[1] + 3, w[2], w[3], "added wall whole")
    swing("control (no breaks_by)")
    wait(300)
    local function state()
        for _, a in ipairs(placed.added()) do
            if a.id == id then return tostring(a.broken) end
        end
        return "?"
    end
    say("control: broken %s", state())
    tops(w[1] + 3, w[2], w[3], "added wall after the control swings")
    placed.breaks_by(id, { "sword" })
    swing("breaks_by sword")
    wait(450)
    say("breaks_by: broken %s", state())
    tops(w[1] + 3, w[2], w[3], "added wall after the breaks_by swings")

    say("restore %d", placed.restore())
    for i = 1, 600 do
        coroutine.yield()
        if pole and (i == 120 or i == 300 or i == 600) then
            tops(pole.x, pole.y, pole.z, string.format("pole %d ticks after the restore", i))
            for _, o in ipairs(placed.near(pole.x, pole.z, 1)) do
                say("after the restore: %s %s broken %s story_flag %s", o.id, o.object, tostring(o.broken),
                    tostring(o.story_flag))
            end
        end
    end
    mem.write_u32(deathCell, deathOn)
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
