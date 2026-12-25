-- The settings this mod declares for the Mods page (not built yet). Until it is, the current values come from
-- data/settings.json when that file exists, else from the defaults below.
local M = {}

M.declared = {
    { key = "start_from", type = "choice", label = "Start from",
      options = { { value = "title", label = "Custom Colossi on the title screen, with the stats below" },
                  { value = "save", label = "A loaded game, with its own stats" } },
      default = "title" },
    { key = "difficulty", type = "choice", label = "Difficulty",
      options = { { value = "normal", label = "Normal" }, { value = "hard", label = "Hard" } },
      default = "normal" },
    { key = "weak_point_glow", type = "toggle", label = "Weak points glow", default = true },
    -- A person needs about 90 s from the slam to the rump's crest: about 20 s round to the tail's tip and about 70 s
    -- climbing its 44-unit top at the game's climb speed.
    { key = "stuck_seconds", type = "slider", label = "Seconds its head stays stuck", min = 30, max = 240, step = 5,
      default = 100 },
    { key = "shake_strength", type = "slider", label = "Shake strength", min = 0, max = 2, step = 0.25,
      default = 1 },
    { key = "after_fight", type = "choice", label = "After the fight",
      options = { { value = "return", label = "Back to where the fight started" },
                  { value = "title", label = "Back to the title screen" } },
      default = "return" },
}

-- The current values: each declared key, from data/settings.json if it holds a valid one.
function M.load()
    local ok, saved = pcall(json.load, "settings.json")
    if not ok or type(saved) ~= "table" then
        saved = {}
    end
    local values = {}
    for _, s in ipairs(M.declared) do
        local v = saved[s.key]
        local valid = false
        if s.type == "toggle" then
            valid = type(v) == "boolean"
        elseif s.type == "slider" then
            valid = type(v) == "number" and v >= s.min and v <= s.max
        elseif s.type == "choice" then
            for _, o in ipairs(s.options) do
                valid = valid or v == o.value
            end
        end
        values[s.key] = valid and v or s.default
    end
    return values
end

return M
