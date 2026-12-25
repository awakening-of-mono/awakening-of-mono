-- The step 6a asset probe: for headless runs beside a Dormin fight mod.
-- Every `every` ticks while a colossus is ready it logs the root and the nodes in data/probe.json's `nodes`, and once,
-- 60 ticks after the first is ready, it scans EE memory for each byte pattern in `find` (hex, as the file holds it)
-- and logs where each lies: the bytes a mod file put in game memory, read back.
local cfg = json.load("probe.json") or {}
local nodes = cfg.nodes or { 0, 1, 5, 10, 12 }
local every = cfg.every or 300
local finds = cfg.find or {}

local function say(fmt, ...)
    log.info(string.format("[probe] " .. fmt, ...))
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

-- Word-aligned matches of each pattern in EE RAM, a slice per tick.
local function scan(pats)
    local hits = {}
    for i = 1, #pats do hits[i] = {} end
    local first = {}
    for i, p in ipairs(pats) do first[i] = p[1] end
    for a = 0x00100000, 0x03FFFFFC, 4 do  -- EE RAM and the host heap window above it (ps2_memory.h)
        local ok, v = pcall(mem.read_u32, a)
        if ok then
            for i, p in ipairs(pats) do
                if v == first[i] then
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

local tick, readyAt, scanned = 0, nil, false
local job

mod.on_tick(function()
    tick = tick + 1
    if job then
        if coroutine.status(job) == "suspended" then
            local ok, err = coroutine.resume(job)
            if not ok then say("scan FAILED: %s", tostring(err)) job = nil end
        else
            job = nil
        end
    end
    local h = colossus.list()[1]
    if not h then
        readyAt = nil
        return
    end
    readyAt = readyAt or tick
    local t = tick - readyAt
    if t % every == 0 then
        local x, y, z, yaw = colossus.position(h)
        local parts = { string.format("t %d root (%.3f, %.3f, %.3f) yaw %.3f", t, x, y, z, yaw) }
        for _, i in ipairs(nodes) do
            local nx, ny, nz = colossus.node(h, i)
            parts[#parts + 1] = string.format("n%d (%.3f, %.3f, %.3f)", i, nx, ny, nz)
        end
        say("%s", table.concat(parts, " "))
    end
    if t == 60 and not scanned and #finds > 0 then
        scanned = true
        job = coroutine.create(function()
            local pats = {}
            for i, f in ipairs(finds) do pats[i] = words(f.hex) end
            local hits = scan(pats)
            for i, f in ipairs(finds) do
                say("find %s: %d match(es) %s", f.name, #hits[i], table.concat(hits[i], " "))
            end
        end)
    end
end)
