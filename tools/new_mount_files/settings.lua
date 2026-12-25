-- The settings this mod declares for the Mods page. Until the page shows them, the current values come from
-- data/settings.json when that file exists, else from the defaults below.
local M = {}

M.declared = {
    { key = "speed", type = "slider", label = "Mount speed", min = 0.25, max = 3, step = 0.25, default = 1 },
}

function M.load()
    local ok, saved = pcall(json.load, "settings.json")
    if not ok or type(saved) ~= "table" then
        saved = {}
    end
    local values = {}
    for _, s in ipairs(M.declared) do
        local v = saved[s.key]
        values[s.key] = (type(v) == "number" and v >= s.min and v <= s.max) and v or s.default
    end
    return values
end

return M
