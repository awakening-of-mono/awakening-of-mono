-- Loaded with require("lib.counter"): modules resolve inside the mod's own folder only.
local counter = {}

function counter.new(start)
    return { value = start or 0 }
end

function counter.step(c)
    c.value = c.value + 1
    return c.value
end

return counter
