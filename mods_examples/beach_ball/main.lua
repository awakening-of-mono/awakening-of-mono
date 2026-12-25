-- Beach Ball: a striped beach ball on the plateau of the shrine cliff, by the tree the shrine_rope mod hangs its rope
-- from, and a small pool beside it to float it in. Run into the ball to push it, swing the sword or shoot it to knock
-- it; it rolls, bounces off what it meets and floats and drifts in the pool.
--
-- The ball is the `ball` table's (docs site: A beach ball): a sphere with a small simulation of its own that finds the
-- ground, the walls and the water with the game's own queries. Its model is import/beach_ball.glb (made by
-- tools/make_ball_gltf.py), built into groups/beach_ball by make_mod.py. The pool is a mod water body with the game's
-- lake surface drawn over it. With the beach_episode mod on, its pond holds a ball of its own and this one adds neither.
local BALL = {
    group = "beach_ball", object = "BEACH_BALL",
    at = { x = -86.0, z = -244.0 },  -- on the plateau, 8 west of the tree's trunk, where the ground is nearly level
    radius = 0.6,     -- a beach ball's size: about a third of the player's height
    mass = 1.0,       -- a push or a hit changes its speed by its strength over this
    bounce = 0.6,     -- the share of its speed into the ground or a wall it keeps back out
    friction = 0.15,  -- rolling friction: it rolls down a slope steeper than this gradient
    drag = 0.1,       -- the air
    water_drag = 3.0, -- the water
    buoyancy = 8.0,   -- floats with an eighth of it under the surface
    push = 1.0,       -- the kick a run into it adds to the runner's speed
    knock = 6.0,      -- the speed a sword or arrow hit gives it
}
-- The pool: a circle of water over the shallow hollow south-west of the ball (its ground -0.33 to 0.18), its
-- surface `depth` over the highest ground under it. Measured on the map, not looked at: move it here. Still water;
-- add `current = {x, z}` (units a second) to drift the ball, as the water table takes one.
local POOL = { x = -91.5, z = -253.5, r = 3.0, depth = 0.8 }
local NEAR, FAR = 150, 220  -- the ball and the pool are up while the player is this near, and go beyond FAR

local up = false
local last  -- the ball's last place and turn of speed, kept while the player is away
local tick, retryAt = 0, 0

local function playerPlace()
    local ok, x, y, z, _, hp = pcall(colossus.player)
    if not ok then return nil end
    return x, y, z, hp
end

-- The highest ground under the pool, or nil while the plateau's ground is not laid out (it stands only in the shrine
-- square's outer segment variation).
local function poolGround()
    local hi
    for a = -POOL.r, POOL.r do
        for b = -POOL.r, POOL.r do
            if a * a + b * b <= POOL.r * POOL.r then
                local y = placed.ground(POOL.x + a, POOL.z + b, 40)
                if not y or y < -20 then return nil end
                hi = math.max(hi or y, y)
            end
        end
    end
    return hi
end

local function bringUp()
    local ground = poolGround()
    local by = placed.ground(BALL.at.x, BALL.at.z, 40)
    if not ground or not by or by < -20 then return false end
    water.add("pool", { x = POOL.x, z = POOL.z, r = POOL.r, y = ground + POOL.depth, current = POOL.current,
        surface = { lake = true } })
    local def = {}
    for k, v in pairs(BALL) do
        if k ~= "at" then def[k] = v end
    end
    def.x = last and last.x or BALL.at.x
    def.y = last and last.y or by + BALL.radius
    def.z = last and last.z or BALL.at.z
    ball.add("beach_ball", def)
    return true
end

-- With Beach Episode on, its pond by the tree north of the shrine holds a beach ball of its own, and this mod's ball
-- and small pool stay away: one ball in the world. A mod cannot call another's script, but it can ask whether it runs.
local function stepAside()
    return mod.enabled("beach_episode")
end

mod.on_tick(function()
    tick = tick + 1
    local x, _, z, hp = playerPlace()
    if not x then return end
    local d = math.sqrt((x - BALL.at.x) ^ 2 + (z - BALL.at.z) ^ 2)
    if stepAside() then
        if up then
            ball.remove("beach_ball")
            water.remove("pool")
            up = false
        end
        return
    end
    if up then
        local s = ball.state("beach_ball")
        if s then last = { x = s.x, y = s.y, z = s.z } end
        if d > FAR then
            ball.remove("beach_ball")
            water.remove("pool")
            up = false
        end
        return
    end
    if tick < retryAt or hp <= 0 or d > NEAR then return end
    local ok, done = pcall(bringUp)
    if not ok then
        log.warn("Beach Ball: not now: " .. tostring(done))
        retryAt = tick + 600
    elseif done then
        up = true
    else
        retryAt = tick + 60  -- the plateau's ground is not laid out yet
    end
end)
