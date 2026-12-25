-- terrain_pit: the open-world chip 31,28 (north-east of the shrine's bridge, X -200..-100, Z 100..200) becomes a
-- stone floor with a pit, streamed by the game at both detail layers, with its own collision in place of the game's
-- ground there. See README.md.
local done = false

mod.on_tick(function()
    if done then
        return
    end
    -- Once play has begun (the title's attract demo is not play).
    local ok, _, _, _, _, hp = pcall(colossus.player)
    if not ok or hp == nil or hp <= 0 then
        return
    end
    terrain.replace { x = 31, z = 28, group = "pit", collision = "TERRAIN_PIT" }
    log.info("chip 31,28 is the pit's from the next time it streams in")
    done = true
end)
