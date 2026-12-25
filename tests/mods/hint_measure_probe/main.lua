-- Headless measurement of the in-fight hints, run with --boss <n>: the
-- colossus's hint table when createHintWork reads it, the hint index (game int work 14), each hint shown (the hint
-- work's play flag through SCRConditionHintPlayFunc, the event demo and its caption) and the player's deaths. The
-- player stands still. Each line logs "[hint-measure]".
local tick = 0
local function say(fmt, ...) log.info(string.format("[hint-measure] " .. fmt, ...)) end
local function u32(a) return mem.read_u32(a) end
local function backref(ref)
    local w = u32(ref)
    local back = w & 0x3FFFF
    if back == 0 then return 0, 0 end
    return u32(ref - back), (w >> 18) & 0xFFF
end
local function watch(name, fn, max)
    local ok, err = pcall(hook.observe, name, function(calls)
        for _, c in ipairs(calls) do
            local ok2, e2 = pcall(fn, c)
            if not ok2 then say("%s: %s", name, tostring(e2)) end
        end
    end, max or 64)
    if not ok then say("observe %s refused: %s", name, tostring(err)) end
end
local function args(c)
    local t = {}
    for k, v in pairs(c) do
        t[#t + 1] = string.format("%s=%s", k, math.type(v) == "integer" and string.format("%x", v & 0xFFFFFFFF)
            or (type(v) == "number" and string.format("%.3f", v) or tostring(v)))
    end
    table.sort(t)
    return table.concat(t, " ")
end

watch("createHintWork", function(c)
    local ref = c.hintDefRef
    local cont = backref(ref)
    if cont == 0 then say("createHintWork tick %d obj %08x: no hint table", tick, c.charaObj) return end
    local base, n = u32(cont + 0x10), u32(cont + 0x0C)
    say("createHintWork tick %d obj %08x: %d hint(s) at %08x, index (game int work 14) %d", tick, c.charaObj, n, base,
        game.call._gameIWorkChk(14))
    for i = 0, n - 1 do
        local e = base + i * 0x1C
        say("  hint %d: enable %08x show %08x first %.1f s repeat %.1f s clear %08x clearFunc %08x", i,
            backref(e), backref(e + 4), mem.read_f32(e + 8), mem.read_f32(e + 12), backref(e + 16), backref(e + 20))
    end
end)
watch("startHintWork", function() say("startHintWork tick %d, index %d", tick, game.call._gameIWorkChk(14)) end)
watch("SCRConditionHintPlayFunc", function(c)
    if c.ret ~= 0 then say("SCRConditionHintPlayFunc tick %d -> %d, index %d", tick, c.ret, game.call._gameIWorkChk(14)) end
end, 256)
for _, n in ipairs({ "SCRFuncStartEventDemo", "createScrEventDemoManager", "waitSheetAndShowCaption",
    "DisplayCaptionTableBlock", "DisplayCaptionTableChild", "calculateEntryWeights" }) do
    watch(n, function(c) say("%s tick %d %s", n, tick, args(c)) end)
end
watch("st_dispcaption", function(c)
    local w = c.line
    say("line spawned tick %d: tex %08x row %d span %.2f fade %.2f/%.2f", tick, u32(w), u32(w + 12),
        mem.read_f32(w + 24), mem.read_f32(w + 28), mem.read_f32(w + 32))
end)

local lastMode, lastIdx
mod.on_tick(function()
    tick = tick + 1
    local ok, x, y, z, yaw, hp, grip, m = pcall(colossus.player)
    if ok and m ~= lastMode then
        say("player mode %s at tick %d (hp %.1f)", tostring(m), tick, hp or -1)
        lastMode = m
    end
    local idx = game.call._gameIWorkChk(14)
    if idx ~= lastIdx then
        say("hint index %d at tick %d", idx, tick)
        lastIdx = idx
    end
    if tick % 1800 == 0 then say("tick %d", tick) end
    if tick == 30000 then say("STAGE done tick=%d", tick) end
end)
