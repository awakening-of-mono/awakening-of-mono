-- A headless probe of a model imported with several textures: from its own
-- row on the title's Custom Colossi list into play, it spawns MTFOX_P from this mod's group "fox" (made by
-- tools/import_gltf.py from the Fox split into four materials, import/map.json), stands the player in front of it so
-- the camera draws it, and logs its weak points by the import's tags. Run the exe with AOM_NMO_TEXDIAG=1: the host
-- loader then logs each surface of the model with the texture it binds ([nmo-texdiag]). Every step logs "PROBE".
local tick = 0
local function say(fmt, ...)
    log.info(string.format("[multitex] " .. fmt, ...))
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

local function run()
    waitPlay()
    say("PROBE in-play tick=%d", tick)
    -- The display and draw sizes graphInit's VRAM blocks are cut by (getFrameBufferSizeTBP).
    local env = mem.cell_info("screenEnv").address
    local dw, dh, sw, sh = mem.read_u32(env), mem.read_u32(env + 4), mem.read_u32(env + 8), mem.read_u32(env + 12)
    local fb = (dw * dh + 2 * sw * sh) >> 6
    say("screen: display %dx%d, draw %dx%d; frame buffers end at block %d, the image block holds %d blocks", dw, dh, sw,
        sh, fb, 16187 - fb)
    colossus.entry_done("multitex_probe")
    travel(AT.x, AT.z + 50)
    wait(60)
    local h = assert(colossus.spawn { group = "multitex_probe/fox", object = "MTFOX_P", x = AT.x, z = AT.z, scale = 3,
        feet = { 4, 8, 16, 33 } })
    repeat
        coroutine.yield()
        local st, why = colossus.state(h)
        assert(st ~= "failed", tostring(why))
    until st == "ready"
    say("PROBE ready tick=%d", tick)
    colossus.motion(h, "stand")
    for i = 1, 6 do
        say("weak point %d (the import's tag %d): %d triangles", i, i, colossus.weak_define(h, i, { part = i }))
    end
    mem.write_u32(mem.cell_info("playerEnableDeath").address, 0)
    local hx, hy, hz, hyaw = colossus.position(h)
    local fx, fz = math.sin(math.rad(hyaw)), math.cos(math.rad(hyaw))
    local sx, sz = hx + 45 * fx, hz + 45 * fz
    for t = 1, 600 do
        colossus.move(h, hx, hz, hyaw)
        local p = player()
        if p and p.hp < 100 then game.call.setPlayerHp(100) end
        if t == 1 or (p and ((p.x - sx) ^ 2 + (p.z - sz) ^ 2) > 4) then
            colossus.place_player(sx, (colossus.terrain(h, sx, sz) or hy) + 1.5, sz,
                math.deg(math.atan(hx - sx, hz - sz)))
        end
        if t % 200 == 0 then
            local x, y, z = colossus.position(h)
            say("tick %d: colossus at (%.1f, %.1f, %.1f), player %s", t, x, y, z, p and p.mode or "?")
        end
        coroutine.yield()
    end
    mem.write_u32(mem.cell_info("playerEnableDeath").address, 1)
    colossus.despawn(h)
    while colossus.state(h) ~= "gone" do coroutine.yield() end
    say("PROBE done tick=%d", tick)
end

colossus.register_fight { id = "multitex_probe", name = "Multi-texture probe", entry = "title", info = "A test" }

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
