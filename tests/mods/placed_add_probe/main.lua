-- The placed add probe: in the shrine hall after a New Game, headless.
-- 1. The rows the area's script makes (create flag 0): every one standing is listed; one with a layout class is hidden
--    (its access switch off, as SCRFuncSetDispFlagGameObj hides one), refused a move, and restored.
-- 2. placed.add of a script animation (HOME_EFF, resident in the hall; the shore's waves WAVE_LWS tried without their
--    ground-piece stage and only logged), a script character (the girl, GIRL_A, resident in the hall) and a save
--    altar (CHECK_NML, resident with F4_COMMON_LAYOUT).
-- 3. placed.add of this mod's own model (groups/block: AOM_BLOCK, imported with tools/import_gltf.py --arena): placed,
--    and its collision read by a ray straight down and a ray across.
-- Then placed.restore and the rays again. No test aid: the probe only reads and calls placed.
local tick = 0
local fails = 0
local function say(fmt, ...)
    log.info(string.format("[placed-add-probe] " .. fmt, ...))
end
local function check(label, ok, detail)
    if not ok then fails = fails + 1 end
    say("%s: %s%s", label, ok and "PASS" or "FAIL", detail and (" (" .. detail .. ")") or "")
end
local function wait(n)
    for _ = 1, n do coroutine.yield() end
end
local function f(v)
    return v and string.format("%.2f", v) or "-"
end
local function player()
    local ok, x, y, z, yaw, hp, grip, mode = pcall(colossus.player)
    if not ok then return nil end
    return { x = x, y = y, z = z, hp = hp, mode = mode }
end
local function u32(name)
    return mem.read_u32(mem.cell_info(name).address)
end
local function waitPlay()
    local steady = 0
    while steady < 300 do
        local p = player()
        local playing = u32("vschedGameTimeExec") == 1 and u32("__gameMode") & 1 == 0
        steady = (playing and p and p.mode == "DEFAULT" and p.hp > 0) and steady + 1 or 0
        coroutine.yield()
    end
end
-- placed.near in small circles over the hall (one reply holds a limited number)
local function sweep(pred)
    local out, seen = {}, {}
    for x = -330, -270, 15 do
        for z = -380, -250, 15 do
            for _, o in ipairs(placed.near(x, z, 11)) do
                if not seen[o.id] and pred(o) then
                    seen[o.id] = true
                    out[#out + 1] = o
                end
            end
        end
    end
    return out
end
local function nearId(id, x, z)
    for _, o in ipairs(placed.near(x, z, 6)) do
        if o.id == id then return o end
    end
end
local function addedById(id)
    for _, a in ipairs(placed.added()) do
        if a.id == id then return a end
    end
end
local function waitPlaced(ids)
    for _ = 1, 900 do
        local n = 0
        for _, id in ipairs(ids) do
            local a = addedById(id)
            if a and (a.placed or a.state == "failed") then n = n + 1 end
        end
        if n == #ids then return end
        coroutine.yield()
    end
end

local function scriptRows()
    say("STEP 1: rows made by the area's script")
    local made = sweep(function(o) return o.script end)
    say("%d script-made rows standing in the hall", #made)
    -- and anywhere the streamed areas reach
    local seen = {}
    for _, o in ipairs(made) do seen[o.id] = true end
    for x = -1500, 900, 120 do
        for z = -1500, 900, 120 do
            local list = placed.near(x, z, 90)
            for _, o in ipairs(list) do
                if o.script and not seen[o.id] then
                    seen[o.id] = true
                    made[#made + 1] = o
                end
            end
        end
    end
    say("%d script-made rows standing in the streamed areas", #made)
    local pick
    for _, o in ipairs(made) do
        say("script row %s %s kind %s def %s part %s at (%.2f, %.2f, %.2f) shown %s", o.id, o.object, o.kind, o.def,
            o.part, o.x, o.y, o.z, tostring(o.shown))
        if not pick and o.shown then pick = o end
    end
    if not pick then
        say("no script-made row with a layout class is standing: nothing to hide here")
        return
    end
    local okMove, errMove = pcall(placed.move, pick.id, { x = pick.x + 2, y = pick.y, z = pick.z })
    check("move of a script-made row refused", not okMove, tostring(errMove))
    local okHide, errHide = pcall(placed.hide, pick.id)
    check("hide of a script-made row", okHide, okHide and nil or tostring(errHide))
    wait(30)
    local h = nearId(pick.id, pick.x, pick.z)
    check("it is hidden: listed hidden, its access switch off", h and h.hidden and not h.shown,
        h and string.format("hidden %s shown %s", tostring(h.hidden), tostring(h.shown)) or "absent")
    wait(120)
    h = nearId(pick.id, pick.x, pick.z)
    check("it stays hidden 120 ticks on", h and not h.shown, h and ("shown " .. tostring(h.shown)) or "absent")
    local n = placed.restore(pick.id)
    wait(10)
    local r = nearId(pick.id, pick.x, pick.z)
    check("restored: shown again", n == 1 and r and r.shown and not r.hidden,
        string.format("%d restored, shown %s", n, r and tostring(r.shown) or "absent"))
end

local function adds()
    say("STEP 2/3: placed.add")
    local floor = placed.ground(-300, -330, 30)
    say("hall floor at (-300, -330): %s", f(floor))
    local fy = floor or 9.62
    local spots = {
        wave = { object = "WAVE_LWS", part = "WAVE_B", x = -300, y = fy, z = -306 },
        anim = { object = "HOME_EFF", x = -300, y = fy, z = -312 },
        girl = { object = "GIRL_A", x = -300, y = fy, z = -320, rot = { 0, 180, 0 } },
        altar = { object = "CHECK_NML", x = -300, y = fy, z = -328 },
        block = { object = "AOM_BLOCK", group = "block", x = -300, y = fy, z = -341 },
    }
    local before = {}
    for name, s in pairs(spots) do
        before[name] = placed.ground(s.x, s.z, fy + 20)
        say("before, ground at the %s's spot (%.2f, %.2f): %s", name, s.x, s.z, f(before[name]))
    end
    local hxBefore = placed.ray(-310, fy + 1, -341, -290, fy + 1, -341)
    say("before, the ray across the block's spot at y %.2f: %s", fy + 1, f(hxBefore))
    local ids = {}
    for _, name in ipairs({ "wave", "anim", "girl", "altar", "block" }) do
        local ok, id = pcall(placed.add, spots[name])
        say("add %s: %s %s", name, tostring(ok), tostring(id))
        if ok then ids[name] = id end
    end
    local list = {}
    for _, id in pairs(ids) do list[#list + 1] = id end
    waitPlaced(list)
    wait(60)
    for _, name in ipairs({ "wave", "anim", "girl", "altar", "block" }) do
        local a = ids[name] and addedById(ids[name])
        say("added %s %s: kind %s area %s placed %s placements %s state %s error %s", name, tostring(ids[name]),
            a and a.kind or "-", a and a.area or "-", a and tostring(a.placed) or "-", a and tostring(a.placements) or "-",
            a and a.state or "-", a and a.error or "-")
        local s = spots[name]
        local o = ids[name] and nearId(ids[name], s.x, s.z)
        local detail = o and string.format("near: kind %s at (%.2f, %.2f, %.2f)", o.kind, o.x, o.y, o.z) or "not listed"
        if name == "wave" then
            -- measured, not checked: WAVE_LWS is defined in the shore's ground-piece stages, not in the hall's
            say("wave (its stage not given): placed %s, %s", a and tostring(a.placed) or "-", detail)
        else
            check(name .. " stands", a and a.placed and o and o.resident, detail)
        end
        local g = placed.ground(s.x, s.z, fy + 20)
        say("after, ground at the %s's spot: %s (before %s)", name, f(g), f(before[name]))
    end
    local gb = placed.ground(spots.block.x, spots.block.z, fy + 20)
    check("the block's collision: the ground at its middle rose", gb and before.block and gb > before.block + 1,
        f(before.block) .. " -> " .. f(gb))
    local hx = placed.ray(-310, fy + 1, -341, -290, fy + 1, -341)
    -- the block is 10 across, centred on x -300: the ray from -310 meets its side at -305 (before: the far statue)
    check("the block's collision: a ray across it at y + 1 stops at its side", hx ~= nil and math.abs(hx + 305) < 0.1,
        f(hxBefore) .. " -> " .. f(hx))
    wait(300)
    local still = addedById(ids.block)
    check("the block still stands 300 ticks on", still and still.placed and still.placements == 1,
        still and string.format("placements %d removals %d", still.placements, still.removals) or "absent")
    for _, name in ipairs({ "wave", "anim", "girl", "altar" }) do
        local a = ids[name] and addedById(ids[name])
        say("300 ticks on, %s: placed %s placements %s removals %s", name, a and tostring(a.placed) or "-",
            a and tostring(a.placements) or "-", a and tostring(a.removals) or "-")
    end
    local n = placed.restore()
    wait(120)
    local ga = placed.ground(spots.block.x, spots.block.z, fy + 20)
    check("restored: the block's spot is clear again", n >= 4 and (ga == nil or before.block == nil or
        math.abs(ga - before.block) < 0.05), string.format("%d restored, ground %s", n, f(ga)))
end

local function run()
    waitPlay()
    local p = player()
    say("STAGE in-play tick=%d player (%.1f, %.1f, %.1f)", tick, p.x, p.y, p.z)
    -- the inner hall's rows are laid out some time after play begins
    for _ = 1, 3600 do
        if #placed.near(-313.95, -303, 3) > 0 then break end
        coroutine.yield()
    end
    wait(120)
    local ok, err = pcall(scriptRows)
    if not ok then check("step 1 ran", false, tostring(err)) end
    ok, err = pcall(adds)
    if not ok then check("steps 2/3 ran", false, tostring(err)) end
    say("STAGE done tick=%d fails=%d", tick, fails)
end

local co = coroutine.create(run)
mod.on_tick(function()
    tick = tick + 1
    if coroutine.status(co) ~= "suspended" then return end
    local ok, err = coroutine.resume(co)
    if not ok then say("STAGE failed: %s", tostring(err)) end
end)
