-- A headless probe of an imported colossus's own motion table:
-- from its row on the title's Custom Colossi list into play, it spawns MOTFOX_P from this mod's group "fox"
-- (the Fox with 26 named animations, import/), plays every motion by name and every old slot name, each held at its
-- first pose, and logs what plays (motion_state), whether the game's leg IK runs on it, and the head's place against
-- the hip: each added animation turns the chest 3 degrees more than the last. Then the import's per-motion defaults
-- (loop, rate, blends) with no options given. Every result line starts "[mtab]"; the run ends with "PROBE done".
local tick = 0
local function say(fmt, ...)
    log.info(string.format("[mtab] " .. fmt, ...))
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

local AT = { x = 110, z = -230 }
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

local HIP, HEAD = 0, 12 -- Bone_KOSI, Bone_KAO (the import keeps Dormin's node numbers)
local NAMED = { "Survey", "Walk", "Run", "slam_windup_long", "slam_release", "roar_short", "roar_long", "look_left",
    "look_right", "sniff_ground", "shake_head", "tail_flick", "pounce_ready", "pounce_leap", "land_heavy",
    "step_in_place", "prowl_slow", "prowl_fast", "sit_down", "sit_loop", "stand_up", "stretch", "yawn", "scratch",
    "hurt_left", "hurt_right" }
local SLOTS = { "stand", "turn_r", "turn_l", "back", "walk", "atk", "jump", "whistle", "squat_whistle", "squat_start",
    "squat_loop", "squat_end" }

local function held(h, name)
    local ok, err = pcall(colossus.motion, h, name, { loop = true, rate = 0, blend = 0 })
    if not ok then
        say("PLAY %s: ERROR %s", name, tostring(err))
        return
    end
    wait(10)
    local st, frame, frames, ik = colossus.motion_state(h)
    local hx, hy, hz = colossus.node(h, HIP)
    local kx, ky, kz = colossus.node(h, HEAD)
    say("PLAY %s: playing %s frame %.1f of %d, ik %s, head - hip (%.3f, %.3f, %.3f)", name, st, frame, frames,
        tostring(ik), kx - hx, ky - hy, kz - hz)
end

-- A motion with no options: its import defaults. Logs the motion playing every 5 ticks until it leaves `name`.
local function defaults(h, name)
    colossus.motion(h, "Survey", { loop = true, rate = 0.225, blend = 0 })
    wait(10)
    colossus.motion(h, name)
    local t, last = 0, nil
    repeat
        coroutine.yield()
        t = t + 1
        local st, frame, frames = colossus.motion_state(h)
        if t % 5 == 1 or st ~= last then
            say("DEFAULTS %s t=%d: playing %s frame %.2f of %d", name, t, st, frame, frames)
        end
        if last == name and st ~= name then
            say("DEFAULTS %s: left after %d ticks for %s", name, t, st)
            return
        end
        last = st
    until t >= 600
    say("DEFAULTS %s: still %s after %d ticks", name, last, t)
end

local function run()
    waitPlay()
    say("PROBE in-play tick=%d", tick)
    colossus.entry_done("motion_table_probe")
    travel(AT.x, AT.z + 50)
    wait(60)
    local h = assert(colossus.spawn { group = "motion_table_probe/fox", object = "MOTFOX_P", x = AT.x, z = AT.z,
        scale = 3, feet = { 4, 8, 16, 33 } })
    repeat
        coroutine.yield()
        local st, why = colossus.state(h)
        assert(st ~= "failed", tostring(why))
    until st == "ready"
    say("PROBE ready tick=%d", tick)
    mem.write_u32(mem.cell_info("playerEnableDeath").address, 0)
    local hx, _, hz, hyaw = colossus.position(h)
    for _, n in ipairs(NAMED) do held(h, n) colossus.move(h, hx, hz, hyaw) end
    for _, n in ipairs(SLOTS) do held(h, n) colossus.move(h, hx, hz, hyaw) end
    local ok, err = pcall(colossus.motion, h, "no_such_motion")
    say("PLAY no_such_motion: %s", ok and "played (wrong)" or tostring(err))
    defaults(h, "slam_windup_long")
    defaults(h, "roar_short")
    defaults(h, "hurt_left")
    defaults(h, "prowl_fast")
    colossus.add_motion(h, "add_common_reaction")
    wait(20)
    say("add_common_reaction requested: playing %s", (colossus.motion_state(h)))
    colossus.collapse(h)
    wait(120)
    say("collapse: playing %s", (colossus.motion_state(h)))
    mem.write_u32(mem.cell_info("playerEnableDeath").address, 1)
    colossus.despawn(h)
    while colossus.state(h) ~= "gone" do coroutine.yield() end
    say("PROBE done tick=%d", tick)
end

colossus.register_fight { id = "motion_table_probe", name = "Motion table probe", entry = "title", info = "A test" }

local co = coroutine.create(function()
    chooseOnTitle()
    repeat coroutine.yield() until colossus.entry()
    run()
end)
mod.on_tick(function()
    tick = tick + 1
    if coroutine.status(co) == "suspended" then
        local ok, err = coroutine.resume(co)
        if not ok then say("FAILED: %s", tostring(err)) end
    end
end)
