do -- the first two placed.add calls raise
    local add, n = placed.add, 0
    placed = setmetatable({ add = function(t)
        n = n + 1
        if n <= 2 then error("the probe refuses this one") end
        return add(t)
    end }, { __index = placed })
end
