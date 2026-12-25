-- A deprecated call (tools/mod_lua_api.txt "@deprecated"): colossus.music, deprecated in mod API 2 and gone in 3.
-- Called twice, a tick apart, once the title is up; the log holds its deprecation line once, before the first call's
-- result. With nil it is music.stop, which nothing is playing to answer.
local START = 600
local ticks, calls = 0, 0

mod.on_tick(function()
    ticks = ticks + 1
    if ticks < START or calls >= 2 then
        return
    end
    calls = calls + 1
    local ok, err = pcall(colossus.music, nil, 0)
    log.info(string.format("api probe: colossus.music call %d at tick %d: %s", calls, ticks,
        ok and "ok" or tostring(err)))
end)
