-- A headless probe of authored neck motion on an imported colossus: from its row on the title's Custom Colossi list
-- into play, it spawns NECKFOX_P from this mod's group "neckfox" (the Fox with Survey copied with the neck bent and
-- twisted by 20 and 40 degrees, import/), holds each at its first pose and logs the neck, head and left eye against
-- the hip, first with no look, then with the gaze on the player (as fox_import asks), then with the look off again.
-- A bend moves the head; a twist about the neck's own length (the axis the head sits on) leaves the head's place and
-- turns the head round it (the eye, an unmapped node, sits on the head). bend_40's options say look false: while it
-- plays the gaze lets go of the head. Every result line starts "[neck]"; the run ends with "PROBE done".
local tick = 0
local function say(fmt, ...)
    log.info(string.format("[neck] " .. fmt, ...))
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

-- Bone_KOSI, Bone_KUBI, Bone_KAO, Bone_EYE_L (the import keeps Dormin's node numbers)
local HIP, NECK, HEAD, EYE = 0, 11, 12, 29
local MOTIONS = { "Survey", "bend_20", "bend_40", "twist_20", "twist_40" }

local function rel(h, n)
    local hx, hy, hz = colossus.node(h, HIP)
    local x, y, z = colossus.node(h, n)
    return x - hx, y - hy, z - hz
end

local function held(h, phase, name)
    colossus.motion(h, name, { loop = true, rate = 0, blend = 0 })
    wait(phase == "look" and 90 or 30)
    local st, frame = colossus.motion_state(h)
    local nx, ny, nz = rel(h, NECK)
    local kx, ky, kz = rel(h, HEAD)
    local ex, ey, ez = rel(h, EYE)
    local look = ""
    if phase == "look" then
        local ls = colossus.look_state(h)
        look = string.format(", look exec %s executed %s turn %.1f pitch %.1f, face off the player %.1f",
            tostring(ls.exec), tostring(ls.executed), ls.turn, ls.pitch, ls.error)
    end
    say("%s %s: playing %s frame %.1f, neck (%.3f, %.3f, %.3f) head (%.3f, %.3f, %.3f) eye (%.3f, %.3f, %.3f)%s",
        phase, name, st, frame, nx, ny, nz, kx, ky, kz, ex, ey, ez, look)
end

local function run()
    waitPlay()
    say("PROBE in-play tick=%d", tick)
    colossus.entry_done("neck_probe")
    travel(AT.x, AT.z + 50)
    wait(60)
    local h = assert(colossus.spawn { group = "neck_probe/neckfox", object = "NECKFOX_P", x = AT.x, z = AT.z,
        scale = 3, feet = { 4, 8, 16, 33 } })
    repeat
        coroutine.yield()
        local st, why = colossus.state(h)
        assert(st ~= "failed", tostring(why))
    until st == "ready"
    say("PROBE ready tick=%d", tick)
    mem.write_u32(mem.cell_info("playerEnableDeath").address, 0)
    local hx, _, hz, hyaw = colossus.position(h)
    for _, n in ipairs(MOTIONS) do held(h, "off", n) colossus.move(h, hx, hz, hyaw) end
    -- --8<-- [start:look]
    -- EYE is Bone_EYE_L (node 29), a child of the head held on the face's front.
    colossus.look_at(h, "player", { aim_node = EYE, face = "rest", turn = 60, up = 30, down = 45 })
    -- --8<-- [end:look]
    wait(120)
    for _, n in ipairs(MOTIONS) do held(h, "look", n) colossus.move(h, hx, hz, hyaw) end
    colossus.look_at(h, nil)
    wait(330)
    for _, n in ipairs(MOTIONS) do held(h, "after", n) colossus.move(h, hx, hz, hyaw) end
    mem.write_u32(mem.cell_info("playerEnableDeath").address, 1)
    colossus.despawn(h)
    while colossus.state(h) ~= "gone" do coroutine.yield() end
    say("PROBE done tick=%d", tick)
end

colossus.register_fight { id = "neck_probe", name = "Neck probe", entry = "title", info = "A test" }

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
