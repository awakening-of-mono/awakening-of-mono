-- Runs beside an arena mod: when arena.state() leaves "off" it takes the
-- bytes gameFlagCheckPointSave copies into a save (gameFlags through omakeStat's 0x70 bytes, one run of 0x8F8), and
-- when the arena is "off" again it compares them: one "[story-watch] story hash" line (same or DIFFERS) and a line
-- per changed byte, named by cell. Game flags 626..632 are left out of the hash, as that function clears them in the
-- save image; the game clears 626 on its own a few hundred ticks into play. Same code as tests/mods/arena_probe.
local STORY_CELLS = { "gameFlags", "gameWork", "fruitsFlags", "tailsFlags", "gexsFlags", "omakeStat", "omakeGetFlags",
    "omakeSelectFlags", "savedGameTime", "bossClearCnt", "gameClearCnt", "gameDataExistIcoData", "gameHardMode",
    "savedClock", "timeAttackBestTimes" }
local STORY_SIZE = 0x8F8
local UNSAVED = { [0x4E] = 0xFC, [0x4F] = 0x01 } -- gameFlags bits 626..632

local function say(fmt, ...)
    log.info(string.format("[story-watch] " .. fmt, ...))
end
local function storySnap()
    local base, bytes = mem.cell_info("gameFlags").address, {}
    for o = 0, STORY_SIZE - 1 do bytes[o] = mem.read_u8(base + o) end
    return { base = base, bytes = bytes }
end
local function fnv(snap, mask)
    local h = 2166136261
    for o = 0, STORY_SIZE - 1 do
        local b = snap.bytes[o]
        if mask and UNSAVED[o] then b = b & ~UNSAVED[o] & 0xFF end
        h = ((h ~ b) * 16777619) & 0xFFFFFFFF
    end
    return h
end
local function storyDiff(a, b)
    local cells = {}
    for _, n in ipairs(STORY_CELLS) do cells[#cells + 1] = { name = n, at = mem.cell_info(n).address } end
    local n = 0
    for o = 0, STORY_SIZE - 1 do
        local x, y = a.bytes[o], b.bytes[o]
        if x ~= y then
            local at, c = a.base + o, cells[1]
            for _, e in ipairs(cells) do if e.at <= at then c = e end end
            local unsaved = UNSAVED[o] and (x ~ y) & ~UNSAVED[o] == 0
            say("story diff: %s+0x%X: %02x -> %02x%s", c.name, at - c.at, x, y,
                unsaved and " (game flags 626..632, not saved)" or "")
            n = n + 1
        end
    end
    say("story diff: %d bytes differ", n)
end

local snap0, last = nil, "off"
mod.on_tick(function()
    local st = arena.state()
    if st ~= last then
        if last == "off" and st ~= "off" then
            snap0 = storySnap()
            say("arena %s: story hash %08x", st, fnv(snap0, true))
        elseif st == "off" and snap0 then
            local snap1 = storySnap()
            local h0, h1 = fnv(snap0, true), fnv(snap1, true)
            say("arena off again: story hash %08x (%s)", h1, h1 == h0 and "same" or "DIFFERS")
            storyDiff(snap0, snap1)
            snap0 = nil
        end
        last = st
    end
end)
