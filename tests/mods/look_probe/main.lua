-- The look_at probe: a headless test of colossus.look_at. It registers its
-- own row on the title's Custom Colossi list (the first row: enable no fight mod beside it), spawns a colossus that
-- stands still with the player in front, and gives it targets (the player, then points round its front), each once
-- with the look off and once on, logging how far the face's front is off the target. Test aids, not play: the
-- player's life and grip are topped up and death is off.
-- data/plan.json (optional), defaults for DORMIN_P:
--   { "object": "DORMIN_P", "stage": 221 | "group": "mod/name", "scale": 3, "feet": [2, 4, 6, 8],
--     "angles": [...], "distance": 40, "settle": 60, "span": 60, "rest": 330, "opts": {look_at opts} }
local plan = json.load("plan.json") or {}
local ANGLES = plan.angles or { 0, 20, -20, 35, -35, 50, -50 }
local DIST = plan.distance or 40
local SETTLE, SPAN = plan.settle or 60, plan.span or 60
local REST = plan.rest or 330
local OPTS = plan.opts or { aim_node = 29 }
local AT = { x = 110, z = -230 }

local tick = 0
local function say(fmt, ...)
    log.info(string.format("[look] " .. fmt, ...))
end
local function wait(n)
    for _ = 1, n do coroutine.yield() end
end
local function player()
    local ok, x, y, z, yaw, hp, grip, mode = pcall(colossus.player)
    if not ok then return nil end
    return { x = x, y = y, z = z, yaw = yaw, hp = hp, mode = mode }
end
local function cellU32(name)
    return mem.read_u32(mem.cell_info(name).address)
end

local function chooseOnTitle()
    local function frames()
        local _, _, f = colossus.results_open()
        return f
    end
    local f0 = frames()
    while frames() < f0 + 20 do coroutine.yield() end
    for _ = 1, 20 do
        local f1 = frames()
        colossus.press("r1", 6)
        wait(12)
        local _, _, _, open = colossus.results_open()
        if open then break end
        wait(60)
        if frames() == f1 then colossus.press("start", 6) wait(120) end
    end
    colossus.press("cross", 6)
end

local function waitPlay()
    local steady, frames = 0, -1
    while steady < 120 do
        local p = player()
        local _, _, now = colossus.results_open()
        local playing = cellU32("vschedGameTimeExec") == 1 and cellU32("__gameMode") & 1 == 0
        steady = (playing and p and p.mode == "DEFAULT" and p.hp > 0 and now == frames) and steady + 1 or 0
        frames = now
        coroutine.yield()
    end
end

local function travel(x, z)
    for i = 1, 1800 do
        colossus.place_player(x, 400, z, 0)
        coroutine.yield()
        local y = i >= 90 and colossus.terrain(0, x, z)
        if y then
            colossus.place_player(x, y + 1.5, z, 0)
            return
        end
    end
    error("the ground never streamed in")
end

-- The body's front across the ground, from the ankles to the toe tips (DORMIN_P's Bone_TOE to Bone_TUMASAKI, which
-- the Fox's import maps too).
local function front(h)
    local fx, fz = 0, 0
    for _, pair in ipairs(plan.toes or { { 3, 4 }, { 7, 8 } }) do
        local ax, _, az = colossus.node(h, pair[1])
        local bx, _, bz = colossus.node(h, pair[2])
        fx, fz = fx + bx - ax, fz + bz - az
    end
    local l = math.sqrt(fx * fx + fz * fz)
    return fx / l, fz / l
end

-- Mean of the face's angle off the target (all round and across the ground) and the largest, over SPAN ticks after
-- SETTLE. The player stands in front, facing the colossus, so the camera keeps it in view (an unseen body is not
-- posed); the colossus is held where it stands.
local function measure(h, hold, stand)
    local sum, n, worst, ysum = 0, 0, 0, 0
    for t = 1, SETTLE + SPAN do
        if plan.hold ~= false then colossus.move(h, hold.x, hold.z, hold.yaw) end
        local p = player()
        if p and p.hp < 100 then game.call.setPlayerHp(100) end
        game.call.setPlayerGrip(100)
        if t == 1 or (p and ((p.x - stand.x) ^ 2 + (p.z - stand.z) ^ 2) > 4) then
            colossus.place_player(stand.x, stand.y, stand.z, math.deg(math.atan(hold.x - stand.x, hold.z - stand.z)))
        end
        coroutine.yield()
        if t > SETTLE then
            local s = colossus.look_state(h)
            if s.error >= 0 then
                sum, n, ysum = sum + s.error, n + 1, ysum + s.yaw_error
                worst = math.max(worst, s.error)
            end
        end
    end
    return n > 0 and sum / n or -1, n > 0 and ysum / n or -1, worst, colossus.look_state(h)
end

local function run()
    waitPlay()
    colossus.entry_done("look_probe")
    travel(AT.x, AT.z + 50)
    wait(60)
    local h = assert(colossus.spawn { stage = plan.group == nil and (plan.stage or 221) or nil, group = plan.group,
        object = plan.object or "DORMIN_P", x = AT.x, z = AT.z, scale = plan.scale or 3, feet = plan.feet or { 2, 4, 6, 8 } })
    repeat
        coroutine.yield()
        local st, why = colossus.state(h)
        assert(st ~= "failed", tostring(why))
    until st == "ready"
    colossus.motion(h, "stand")
    wait(120)
    local hx, hy, hz, hyaw = colossus.position(h)
    local hold = { x = hx, z = hz, yaw = hyaw }
    -- The front: the root's yaw (a mod colossus faces its layout's +Z), with the feet's for comparison.
    local tx, tz = front(h)
    local fx, fz = math.sin(math.rad(hyaw)), math.cos(math.rad(hyaw))
    local sx, sz = hx + DIST * fx, hz + DIST * fz
    local stand = { x = sx, y = (colossus.terrain(h, sx, sz) or hy) + 1.5, z = sz }
    say("colossus %d ready at tick %d; front (%.2f, %.2f), from the feet (%.2f, %.2f)", h, tick, fx, fz, tx, tz)
    colossus.look_at(h, nil, OPTS)  -- the rig and its measured node, the head at rest
    -- No death (and so no game-over menu, which stops the world) while the probe runs.
    mem.write_u32(mem.cell_info("playerEnableDeath").address, 0)
    local offSum, onSum, offYaw, onYaw, rows = 0, 0, 0, 0, 0
    -- First the player in front, then points round the front at the same distance and the player's height.
    local targets = { { name = "player", angle = 0 } }
    for _, a in ipairs(ANGLES) do targets[#targets + 1] = { angle = a } end
    for _, tg in ipairs(targets) do
        local r = math.rad(tg.angle)
        local dx, dz = fx * math.cos(r) + fz * math.sin(r), -fx * math.sin(r) + fz * math.cos(r)
        local x, z = hx + DIST * dx, hz + DIST * dz
        local target = tg.name or { x, (colossus.terrain(h, x, z) or hy) + 1.5, z }
        -- On, then off; then the head's return runs out (the gaze waits for it: at least `back` seconds) before the
        -- next target.
        colossus.look_at(h, target, OPTS)
        local onMean, onY, onWorst, s = measure(h, hold, stand)
        colossus.look_at(h, nil)
        local offMean, offY, offWorst = measure(h, hold, stand)
        for _ = 1, REST do
            game.call.setPlayerGrip(100)
            coroutine.yield()
        end
        say("LOOK %s %+4d: off mean %5.1f (across %5.1f) max %5.1f | on mean %5.1f (across %5.1f) max %5.1f | "
            .. "IK turn %6.1f pitch %6.1f, channel %5.2f %5.2f, on target %s, IK passes %d",
            tg.name or "point", tg.angle, offMean, offY, offWorst, onMean, onY, onWorst, s.turn, s.pitch,
            s.channel_turn, s.channel_pitch, tostring(s.executed), s.ik_passes)
        offSum, onSum, offYaw, onYaw, rows = offSum + offMean, onSum + onMean, offYaw + offY, onYaw + onY, rows + 1
    end
    say("LOOK SUMMARY %s, %d targets: mean angle off the target, look off %.1f (across the ground %.1f), look on "
        .. "%.1f (%.1f)", plan.object or "DORMIN_P", rows, offSum / rows, offYaw / rows, onSum / rows, onYaw / rows)
    mem.write_u32(mem.cell_info("playerEnableDeath").address, 1)
    colossus.despawn(h)
    while colossus.state(h) ~= "gone" do coroutine.yield() end
    say("LOOK DONE tick %d", tick)
end

colossus.register_fight { id = "look_probe", name = "Look-at probe", entry = "title", info = "A test" }

-- plan.trace: calls of the pose path, all characters, logged every 120 ticks.
local counts = {}
if plan.trace then
    for _, name in ipairs({ "ExecCharaGeometry", "CalcNodeQuaternionWithIK", "nico_gazeHeadIK4",
        "GetCharacterClassGazeAddMotions" }) do
        counts[name] = 0
        local ok, err = pcall(hook.observe, name, function(calls) counts[name] = counts[name] + #calls end, 64)
        if not ok then say("cannot observe %s: %s", name, tostring(err)) end
    end
end

local co = coroutine.create(function()
    chooseOnTitle()
    repeat coroutine.yield() until colossus.entry()
    run()
end)
mod.on_tick(function()
    tick = tick + 1
    if plan.trace and tick % 120 == 0 then
        local parts = {}
        for k, v in pairs(counts) do parts[#parts + 1] = k .. "=" .. v end
        table.sort(parts)
        say("calls at tick %d: %s", tick, table.concat(parts, " "))
    end
    if coroutine.status(co) == "suspended" then
        local ok, err = coroutine.resume(co)
        if not ok then say("FAILED: %s", tostring(err)) end
    end
end)
