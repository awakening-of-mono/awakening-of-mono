-- The world objects probe (the workbench's World object item): a headless
-- round trip of the Placement tab's world objects. In the shrine hall, after a New Game: a hide, a move, an added layout
-- object and an added breakable placed broken are set through workbench.placement (developer mode), saved into
-- data/placement.json, cleared, loaded back, compared field by field, and applied with placed.apply; rays and
-- placed.near show each change in the world; placed.restore puts the hall back. No test aid: the probe only reads.
local HALL = "F4_SUB_COMMON_LAYOUT_INNER_COMMON"
-- #26 is BOSS_STATUE2 (MAMMOTH_STATUE, the statues' collision col/mino_a_statue_colli.clb at the height the rays read)
local HIDE, MOVE = HALL .. "#25", HALL .. "#26"
local MOVE_TO = { x = -300, y = 9.62, z = -312.75, rot = { 0, -90, 0 } }
local WALL = { object = "RUINS_WALL_C", stage = 364, x = -300, y = 9, z = -306.25, broken = true }

local tick = 0
local fails = 0
local function say(fmt, ...)
    log.info(string.format("[world-objects-probe] " .. fmt, ...))
end
local function check(label, ok, detail)
    if not ok then fails = fails + 1 end
    say("%s: %s%s", label, ok and "PASS" or "FAIL", detail and (" (" .. detail .. ")") or "")
end
local function wait(n)
    for _ = 1, n do coroutine.yield() end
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
-- placed.near returns at most what fits in one reply (the hall holds more): ask in a small circle.
local function near(id, x, z)
    for _, o in ipairs(placed.near(x, z, 12)) do
        if o.id == id then return o end
    end
end
-- One of the hall's statues by id: its two rows of statues (x -313.95 and -286.05), 6 apart along z.
local function findStatue(id)
    for _, x in ipairs({ -313.95, -286.05 }) do
        for z = -336, -270, 6 do
            local o = near(id, x, z)
            if o then return o end
        end
    end
end
local function f(v)
    return v and string.format("%.2f", v) or "-"
end
-- The statue's face from the gap 3.25 before it (z), and across x from 6 on its +x side, at its foot + 6.
local function rays(x, y, z, what)
    local hx = placed.ray(x + 6, y + 6, z, x - 6, y + 6, z)
    local _, _, hz = placed.ray(x, y + 6, z + 3.25, x, y + 6, z - 6)
    say("%s: rays at (%.2f, %.2f, %.2f): x %s z %s", what, x, y, z, f(hx), f(hz))
    return hx, hz
end
local function same(a, b)
    return a ~= nil and b ~= nil and math.abs(a - b) < 0.001
end
local function sameObject(a, b)
    if a == nil or b == nil then return false end
    for _, k in ipairs({ "id", "object", "part" }) do
        if (a[k] or "") ~= (b[k] or "") then return false end
    end
    if (a.hide or false) ~= (b.hide or false) or (a.broken or false) ~= (b.broken or false) then return false end
    if (a.stage or -1) ~= (b.stage or -1) then return false end
    for _, k in ipairs({ "x", "y", "z" }) do
        if (a[k] == nil) ~= (b[k] == nil) or (a[k] and not same(a[k], b[k])) then return false end
    end
    if (a.rot == nil) ~= (b.rot == nil) then return false end
    if a.rot then
        for i = 1, 3 do
            if not same(a.rot[i], b.rot[i]) then return false end
        end
    end
    return true
end
local function describe(o)
    return string.format("{id=%s object=%s part=%s stage=%s x=%s y=%s z=%s rot=%s hide=%s broken=%s}", tostring(o.id),
        tostring(o.object), tostring(o.part), tostring(o.stage), f(o.x), f(o.y), f(o.z),
        o.rot and string.format("%g,%g,%g", o.rot[1], o.rot[2], o.rot[3]) or "-", tostring(o.hide),
        tostring(o.broken))
end

local function run()
    waitPlay()
    say("STAGE in-play tick=%d", tick)
    -- the inner hall's rows are laid out some time after play begins
    local hidden, moved
    for _ = 1, 3600 do
        hidden, moved = findStatue(HIDE), findStatue(MOVE)
        if hidden and moved then break end
        coroutine.yield()
    end
    if not hidden or not moved then
        local p = player()
        say("player at (%.1f, %.1f, %.1f)", p and p.x or 0, p and p.y or 0, p and p.z or 0)
        for _, o in ipairs(placed.near(-310, -303, 60)) do say("near %s %s", o.id, o.object) end
        say("STAGE failed: %s or %s is not standing", HIDE, MOVE)
        return
    end
    say("the hall: %s %s %s at (%.2f, %.2f, %.2f); %s %s at (%.2f, %.2f, %.2f)", HIDE, hidden.def, hidden.part,
        hidden.x, hidden.y, hidden.z, MOVE, moved.def, moved.x, moved.y, moved.z)
    local _, faceBefore = rays(hidden.x, hidden.y, hidden.z, "before, the statue to hide")
    local hxBefore = rays(MOVE_TO.x, MOVE_TO.y, MOVE_TO.z, "before, where the statue is moved to")

    local want = {
        { id = HIDE, hide = true },
        { id = MOVE, x = MOVE_TO.x, y = MOVE_TO.y, z = MOVE_TO.z, rot = MOVE_TO.rot },
        { object = hidden.def, part = hidden.part, x = -300, y = 9.62, z = -299.75, rot = { 0, 90, 0 } },
        WALL,
    }
    -- set through the workbench, saved, cleared, loaded back
    local set = workbench.placement { objects = want }
    check("set: four world objects", set.objects and #set.objects == 4, set.objects and tostring(#set.objects))
    for i, o in ipairs(set.objects or {}) do say("set %d: %s", i, describe(o)) end
    local file = workbench.placement_save()
    say("saved to %s", tostring(file))
    local back = json.load("placement.json")
    local saved = back and back.objects or {}
    local allSaved = #saved == 4
    for i = 1, 4 do
        allSaved = allSaved and sameObject(saved[i], want[i])
        say("placement.json %d: %s", i, saved[i] and describe(saved[i]) or "missing")
    end
    check("saved: placement.json holds the four as set", allSaved)
    local cleared = workbench.placement { objects = false }
    check("cleared", cleared.objects == nil or #cleared.objects == 0)
    local loaded = workbench.placement_load()
    local allLoaded = loaded.objects ~= nil and #loaded.objects == 4
    for i = 1, 4 do
        allLoaded = allLoaded and sameObject(loaded.objects[i], want[i])
    end
    check("loaded: workbench.placement_load gives the four back", allLoaded)

    -- what a mod does with them: placed.apply
    local ids, errs = placed.apply(loaded.objects)
    for i = 1, 4 do say("apply %d: %s %s", i, tostring(ids[i]), tostring(errs[i])) end
    check("applied without an error", next(errs) == nil)
    for _ = 1, 600 do
        local n = 0
        for _, a in ipairs(placed.added()) do
            if a.placed or a.state == "failed" then n = n + 1 end
        end
        if n >= 2 then break end
        coroutine.yield()
    end
    wait(60)
    local h = near(HIDE, hidden.x, hidden.z)
    check("the hidden statue", h and h.hidden and not h.resident, h and ("hidden " .. tostring(h.hidden)) or "absent")
    local _, faceHidden = rays(hidden.x, hidden.y, hidden.z, "applied, where the hidden statue stood")
    check("its face is gone", faceBefore ~= nil and (faceHidden == nil or math.abs(faceHidden - faceBefore) > 0.5),
        f(faceBefore) .. " -> " .. f(faceHidden))
    local m = near(MOVE, MOVE_TO.x, MOVE_TO.z)
    check("the moved statue", m and m.moved and math.abs(m.x - MOVE_TO.x) < 0.05 and math.abs(m.z - MOVE_TO.z) < 0.05,
        m and string.format("(%.2f, %.2f, %.2f)", m.x, m.y, m.z) or "absent")
    local hxMoved = rays(MOVE_TO.x, MOVE_TO.y, MOVE_TO.z, "applied, the moved statue")
    check("it stands where it was moved to", hxBefore == nil and hxMoved ~= nil, f(hxBefore) .. " -> " .. f(hxMoved))
    local added = placed.added()
    for _, a in ipairs(added) do
        say("added %s area %s placed %s state %s breakable %s broken %s %s", a.id, a.area, tostring(a.placed), a.state,
            tostring(a.breakable), tostring(a.broken), a.error)
    end
    local statue, wall
    for _, a in ipairs(added) do
        if a.id == ids[3] then statue = a end
        if a.id == ids[4] then wall = a end
    end
    check("the added statue stands", statue and statue.placed and not statue.breakable)
    check("the added wall stands broken", wall and wall.placed and wall.breakable and wall.broken)
    rays(-300, 9.62, -299.75, "applied, the added statue")

    -- restored: the hall as it was
    local n = placed.restore()
    wait(120)
    local r = near(HIDE, hidden.x, hidden.z)
    local _, faceBack = rays(hidden.x, hidden.y, hidden.z, "restored, the statue")
    check("restored", n == 4 and r and r.resident and not r.hidden and same(faceBack and math.floor(faceBack * 100) / 100,
        faceBefore and math.floor(faceBefore * 100) / 100), string.format("%d restored, face %s", n, f(faceBack)))
    say("STAGE done tick=%d fails=%d", tick, fails)
end

local co = coroutine.create(run)
mod.on_tick(function()
    tick = tick + 1
    if coroutine.status(co) ~= "suspended" then return end
    local ok, err = coroutine.resume(co)
    if not ok then say("STAGE failed: %s", tostring(err)) end
end)
