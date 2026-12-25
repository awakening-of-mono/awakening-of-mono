-- Shrine Rope: a rope hanging from a branch of the tree on the cliff at the east edge of the shrine's plateau. Run at
-- it from the cliff top, jump, and hold the grab button in the air: the rope swings from the grab and your weight, and
-- settles by itself when you let go. You do not steer it.
--
-- The rope is a small model of the mod's own (import/shrine_rope.glb, made by tools/make_rope_gltf.py) built over
-- Dormin's files into groups/shrine_rope by make_mod.py. It is spawned as a colossus with no fight: no life bar, no
-- brain, held up by its root at the branch (follow = false). Its import map puts the game's cloth chain on its bones;
-- weight makes that chain carry the player while they hold it.
local ROPE = {
    group = "shrine_rope", object = "SHRINEROPE_P",
    -- The branch: the end of the branch reaching out east from the tree's trunk (-80, 0.9, -249), 0.15 inside the
    -- cliff's lip (-76.3). The game stops a runner 0.9 short of this lip and lands a jump short of it, so a rope past
    -- the lip is caught only now and then; here a running jump pressed 1.1 to 2.3 short of the lip catches it.
    -- Measured on the map, not looked at: move it here.
    at = { x = -76.45, y = 8.0, z = -247.0 },
    weight = 40,     -- the player's weight on the rope, in the rope's nodes (0: the rope ignores the player)
    near = 150,      -- spawned while the player is this near the branch
    far = 220,       -- and let go beyond this
}

local h          -- the rope's colossus handle, while up
-- With Beach Episode on, its own rope hangs by its pond north of the shrine, and this one stays away: one rope in the
-- world. A mod cannot call another's script, but it can ask whether it runs.
local function stepAside()
    return mod.enabled("beach_episode")
end
local retryAt = 0
local tick = 0

local function playerPlace()
    local ok, x, y, z, _, hp, _, mode = pcall(colossus.player)
    if not ok then return nil end
    return x, y, z, hp, mode
end

local function distance(x, z)
    return math.sqrt((x - ROPE.at.x) ^ 2 + (z - ROPE.at.z) ^ 2)
end

mod.on_tick(function()
    tick = tick + 1
    local x, _, z, hp = playerPlace()
    if not x then return end
    if stepAside() then
        if h then
            colossus.despawn(h)
            h = nil
        end
        return
    end
    if h then
        local st, why = colossus.state(h)
        if st == "failed" or st == "gone" then
            if st == "failed" then log.warn("Shrine Rope: the rope could not be made: " .. tostring(why)) end
            h, retryAt = nil, tick + 600
        elseif st == "ready" then
            local chains = cloth.chains(h)
            if chains[1] and cloth.chain_state(chains[1]).weight ~= ROPE.weight then
                cloth.chain_set(chains[1], { weight = ROPE.weight })
            end
            if distance(x, z) > ROPE.far then
                colossus.despawn(h)
                h = nil
            end
        end
        return
    end
    if tick < retryAt or hp <= 0 or distance(x, z) > ROPE.near then return end
    local why
    h, why = colossus.spawn { group = ROPE.group, object = ROPE.object, x = ROPE.at.x, z = ROPE.at.z, y = ROPE.at.y,
        follow = false, scale = 1, points = 1, feet = { 10 } }
    if not h then
        log.warn("Shrine Rope: not now: " .. tostring(why))
        retryAt = tick + 600
    end
end)
