-- The held loads probe, headless from a New Game:
--   hold    at the shrine, a water body of the probe's own deep under the plain: the swim motions' stage 353 held from
--           the first body to the last, that is, for the session;
--   lake    the player put at Pelagia's lake, where the game streams 353 with the lake's areas (Agro put beside him);
--   back    the player put back at the shrine, where the game lets go of the lake's areas and of 353: no row of the
--           game's still standing round the lake, 353 held by the body alone, Agro's path row;
--   unload  data/phase.json written: the test's watcher (probe.json's "watch") copies main_after.lua over
--           main.lua, the developer mode's file check reloads the mod (its state dropped as a disable drops it), and
--           main_after.lua checks the hold gone.
-- A stage's reference count is the game's own word (stagemanager_checkstageAlreadyLoadRequested); the rows standing are
-- placed.near's resident ones. Test aids: colossus.place_player (playerEnableDeath 0 while a teleport holds him),
-- agro.place.
local tick, fails = 0, 0
local LAKE = { x = -900.0, z = -1500.0, y = 11.08 }
local SWIM = 353

local function say(fmt, ...)
    log.info(string.format("[held] " .. fmt, ...))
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
    return { x = x, y = y, z = z, yaw = yaw, mode = mode, hp = hp }
end
local function u32(name) return mem.read_u32(mem.cell_info(name).address) end
local function death(on) mem.write_u32(mem.cell_info("playerEnableDeath").address, on and 1 or 0) end
local function refs(stage) return game.call.stagemanager_checkstageAlreadyLoadRequested(stage) end
local function steadyPlay(n)
    local steady = 0
    while steady < n do
        local p = pl()
        local playing = u32("vschedGameTimeExec") == 1 and u32("__gameMode") & 1 == 0
        steady = (playing and p and p.mode == "DEFAULT" and p.hp > 0) and steady + 1 or 0
        coroutine.yield()
    end
end
-- The player held over (x, z) until the ground there answers, then put on it.
local function goTo(x, z, top)
    death(false)
    local y
    for i = 1, 1800 do
        colossus.place_player(x, (top or 60) + 30, z, 0)
        coroutine.yield()
        y = i >= 60 and placed.ground(x, z, (top or 60) + 20)
        if y then break end
    end
    for _ = 1, 30 do
        colossus.place_player(x, (y or 0) + 0.2, z, 0)
        coroutine.yield()
    end
    death(true)
    return y
end
-- The game's rows standing within 400 of a place, and their layouts.
local function standing(x, z)
    local objs = placed.near(x, z, 400) or {}
    local n, layouts, seen = 0, {}, {}
    for _, o in ipairs(objs) do
        if not o.added and o.resident then
            n = n + 1
            local l = o.id:match("^(.*)#") or o.id
            if not seen[l] then
                seen[l] = true
                layouts[#layouts + 1] = l
            end
        end
    end
    return n, table.concat(layouts, ",")
end
-- Agro's row of the game's path table (pathAreaTable row 1): its records and their areas.
local function agroPaths()
    local info = mem.cell_info("pathAreaTable")
    local row = info.address + 152
    local n = mem.read_u32(row + 0x90)
    local areas = {}
    for k = 0, math.min(n, 4) - 1 do
        local pd = mem.read_u32(row + k * 36)
        areas[#areas + 1] = pd ~= 0 and tostring(mem.read_u32(pd + 0x1C)) or "-"
    end
    return n, table.concat(areas, ",")
end
local function watchAgro(ticks)
    local most, seen, list = 0, {}, {}
    for _ = 1, ticks do
        coroutine.yield()
        local n, areas = agroPaths()
        most = math.max(most, n)
        if not seen[areas] then
            seen[areas] = true
            list[#list + 1] = areas
        end
    end
    return most, table.concat(list, " | ")
end

local function main()
    local p0
    repeat
        steadyPlay(120)
        p0 = pl()
    until ((p0.x + 300) ^ 2 + (p0.z + 278) ^ 2) < 400 ^ 2
    say("STAGE in-play tick=%d at (%.2f, %.2f, %.2f)", tick, p0.x, p0.y, p0.z)
    local home = { x = p0.x, z = p0.z }
    wait(120)
    local base = refs(SWIM)
    local nLake0, lakeLayouts0 = standing(LAKE.x, LAKE.z)
    say("at the shrine: stage %d refs %d; the game's rows standing round the lake %d (%s)", SWIM, base, nLake0,
        lakeLayouts0)

    -- hold
    local okW, errW = pcall(water.add, "deep", { x = p0.x + 40, z = p0.z + 40, r = 2, y = p0.y - 60 })
    say("water.add deep: %s", okW and "added" or tostring(errW))
    for _ = 1, 900 do
        coroutine.yield()
        if refs(SWIM) > base then break end
    end
    wait(60)
    check("the water body holds stage 353", refs(SWIM) == base + 1, string.format("%d -> %d", base, refs(SWIM)))

    -- lake
    goTo(LAKE.x, LAKE.z, LAKE.y + 30) -- over the lake's middle: he swims, so no steady play is waited for
    wait(300)
    local q = pl()
    local g = placed.ground(q.x + 3, q.z, q.y + 20)
    pcall(agro.place, q.x + 3, (g or q.y) + 0.5, q.z, 0)
    local mostLake, areasLake = watchAgro(300)
    local nLake, lakeLayouts = standing(LAKE.x, LAKE.z)
    local atLake = refs(SWIM)
    say("at the lake: stage %d refs %d; the game's rows standing round it %d (%s); Agro's path row most %d (%s)",
        SWIM, atLake, nLake, lakeLayouts, mostLake, areasLake)
    check("at the lake the game streams stage 353 beside the body's hold", atLake >= 2 and nLake > 0,
        string.format("refs %d, %d rows", atLake, nLake))

    -- back
    goTo(home.x, home.z)
    steadyPlay(30)
    local r = pl()
    local h = placed.ground(r.x + 3, r.z, r.y + 20)
    pcall(agro.place, r.x + 3, (h or r.y) + 0.5, r.z, 0)
    local mostHome, areasHome = watchAgro(300)
    local nLeft, leftLayouts = standing(LAKE.x, LAKE.z)
    say("back at the shrine: stage %d refs %d; the game's rows still standing round the lake %d (%s); Agro's path row "
        .. "most %d (%s)", SWIM, refs(SWIM), nLeft, leftLayouts, mostHome, areasHome)
    check("back at the shrine, stage 353 held by the body alone and nothing of the lake standing", refs(SWIM) == base + 1
        and nLeft == 0 and mostHome <= 4, string.format("refs %d, %d rows, Agro %d", refs(SWIM), nLeft, mostHome))

    -- unload
    json.save("phase.json", { phase = "unload", tick = tick, base = base, fails = fails })
    say("STAGE unload asked tick=%d fails=%d", tick, fails)
    while true do coroutine.yield() end
end

local co = coroutine.create(main)
mod.on_tick(function()
    tick = tick + 1
    if coroutine.status(co) ~= "suspended" then return end
    local ok, err = coroutine.resume(co)
    if not ok then say("STAGE failed: %s", tostring(err)) end
end)
