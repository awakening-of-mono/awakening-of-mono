-- The step 9 probe: at each tick in data/probe.json's `at`, scans EE
-- memory and the heap window for each byte pattern in `find` (name = hex, as the file holds it) and logs where each
-- lies, so a headless run shows which version of a replaced group's file the game loaded.
local cfg = json.load("probe.json") or {}
local at = cfg.at or { 1500 }
local finds = cfg.find or {}

local function say(fmt, ...)
    log.info(string.format("[asset-scan] " .. fmt, ...))
end

local function words(hex)
    local w = {}
    for i = 1, #hex, 8 do
        local b = {}
        for k = 0, 3 do b[k + 1] = tonumber(hex:sub(i + 2 * k, i + 2 * k + 1), 16) end
        w[#w + 1] = b[1] | b[2] << 8 | b[3] << 16 | b[4] << 24
    end
    return w
end

local names, pats = {}, {}
for name, hex in pairs(finds) do
    names[#names + 1] = name
end
table.sort(names)
for i, name in ipairs(names) do pats[i] = words(finds[name]) end

local function scan()
    local hits = {}
    for i = 1, #pats do hits[i] = {} end
    for a = 0x00100000, 0x03FFFFFC, 4 do  -- EE RAM and the host heap window above it (ps2_memory.h)
        local ok, v = pcall(mem.read_u32, a)
        if ok then
            for i, p in ipairs(pats) do
                if v == p[1] then
                    local same = true
                    for k = 2, #p do
                        local ok2, v2 = pcall(mem.read_u32, a + 4 * (k - 1))
                        if not ok2 or v2 ~= p[k] then same = false break end
                    end
                    if same then hits[i][#hits[i] + 1] = string.format("0x%08x", a) end
                end
            end
        end
        if a % 0x40000 == 0 then coroutine.yield() end
    end
    return hits
end

local tick, job, startedAt = 0, nil, 0
local pending = {}
for _, t in ipairs(at) do pending[#pending + 1] = t end

mod.on_tick(function()
    tick = tick + 1
    if job then
        local ok, res = coroutine.resume(job)
        if not ok then
            say("scan FAILED: %s", tostring(res))
            job = nil
        elseif coroutine.status(job) == "dead" then
            job = nil
            for i, name in ipairs(names) do
                say("tick %d (scan from %d): %s at %d place(s) %s", tick, startedAt, name, #res[i],
                    table.concat(res[i], " "))
            end
        end
        return
    end
    if #pending > 0 and tick >= pending[1] then
        table.remove(pending, 1)
        startedAt = tick
        job = coroutine.create(scan)
    end
end)
