-- @TITLE@'s brain: one state at a time, ticked once a game tick by the fight (main.lua). Every number that shapes
-- the fight is in STAGES or in the constants below. The joints take Dormin's node numbers (README.md, "The rig").
--   idle      faces the player; walks up when far, swipes with its head when near; stands still while stood on
--   approach  walks toward the player, inside its home circle
--   swipe     a blow at the head node once the motion is halfway through
--   shake     while the player holds on: bursts of shaking that drain the grip, with calm between
-- With BRAIN_KIND "table" in main.lua the game's script system moves the body (brain_table.lua); this file then only
-- opens the stages and counts the stabs (watch).
local Brain = {}
Brain.__index = Brain

-- The weak points: the triangles the import tagged from each material's aom_weak_point (`part`), and the texture
-- that glows with the point (the map's textures "name").
Brain.POINTS = {
    { name = "back sigil", part = 1, texture = "@ID@_sigil" },
}

-- Stages: clearing a stage's points opens the next. Gripped, the body holds still for `first_calm` ticks, then shakes
-- for `burst` ticks (a reaction every `shake_every`, the grip drained each tick by grip_drain) and rests `calm` ticks,
-- by turns. A new game's gauge is 100 and a climb drains about 3.5 a second by itself, so these leave a player who
-- climbs from one rest spot (the legs' collars, the back) to the next some grip in hand.
Brain.STAGES = {
    { open = { 1 }, walk_speed = 4.0, turn_speed = 0.8, hit = 15, grip_drain = -0.2, shake_every = 30,
      first_calm = 300, burst = 60, calm = 420 },
}

local HEAD_NODE = 12   -- Bone_KAO
local NEAR = 30        -- world units: closer than this, it swipes instead of walking
local SWIPE_AT = 0.5   -- the fraction of the motion where the blow lands
local BLOW_RADIUS = 3  -- scale-1 units; the host scales it
local LET_GO_TICKS = 30
local BLEND = 8

local function wrap(a)
    while a > math.pi do a = a - 2 * math.pi end
    while a < -math.pi do a = a + 2 * math.pi end
    return a
end

function Brain.new(h, opts)
    local self = setmetatable({}, Brain)
    self.h, self.scale, self.log, self.trace = h, opts.scale, opts.log, opts.trace
    self.difficulty, self.shake_strength, self.home = opts.difficulty, opts.shake_strength, opts.home
    self.stage, self.state, self.timer, self.cooldown = 0, "idle", 0, 120
    self.stabs, self.remaining, self.off_body = 0, {}, 0
    return self
end

function Brain:params()
    return Brain.STAGES[self.stage]
end

function Brain:enter_stage(n)
    self.stage = n
    colossus.weak_open(self.h, self:params().open)
    for _, i in ipairs(self:params().open) do
        self.remaining[i] = colossus.weak_state(self.h, i)
    end
    self.log("stage %d open", n)
end

function Brain:set(state, motion, opts)
    if self.trace then self.log("state %s -> %s", self.state, state) end
    self.state, self.timer, self.hit_done = state, 0, false
    if motion then
        opts = opts or {}
        opts.blend = opts.blend or BLEND
        colossus.motion(self.h, motion, opts)
    end
end

-- Stabs and stages: a point that lost life flinches the body; a cleared stage opens the next.
function Brain:watch()
    local cleared = true
    for _, i in ipairs(self:params().open) do
        local rem = colossus.weak_state(self.h, i)
        if rem < (self.remaining[i] or rem) - 0.001 then
            self.stabs = self.stabs + 1
            self.log("%s stabbed: %.2f left", Brain.POINTS[i].name, rem)
            colossus.add_motion(self.h, "add_magic_reaction")
            colossus.camera_shake("PLAYER_ACCUMULATE_ATTACK_CAM_VIB")
        end
        self.remaining[i] = rem
        cleared = cleared and rem <= 0.01
    end
    if cleared and self.stage < #Brain.STAGES then
        self:enter_stage(self.stage + 1)
    end
end

-- The player's bearing from the body's facing (radians, + to its left) and distance (world units).
function Brain:player_place()
    local lx, _, lz = colossus.player_local(self.h)
    return wrap(math.atan(lx, lz)), math.sqrt(lx * lx + lz * lz) * self.scale
end

function Brain:tick()
    local h, p = self.h, self:params()
    self.timer = self.timer + 1
    self.cooldown = math.max(0, self.cooldown - 1)
    self:watch()
    -- Held: on the body and not standing or running on it.
    local _, _, _, _, _, _, mode = colossus.player()
    local held = colossus.player_on(h) and mode ~= "DEFAULT" and mode ~= "RUN"
    self.off_body = held and 0 or self.off_body + 1
    if held and self.state ~= "shake" then
        self:set("shake", "stand", { rate = 0 })
        return
    end
    local bearing, dist = self:player_place()
    local s = self.state
    if s == "shake" then
        if self.off_body >= LET_GO_TICKS then
            colossus.shake(h, nil)
            self.cooldown = 120
            self:set("idle", "stand")
            return
        end
        local t = self.timer - 1 - p.first_calm
        t = t >= 0 and t % (p.burst + p.calm) or -1
        if t == 0 and self.shake_strength > 0 then
            colossus.motion(h, "stand", { rate = 0.225, blend = BLEND })
            colossus.shake(h, p.grip_drain * self.shake_strength, p.shake_every)
        elseif t == p.burst then
            colossus.shake(h, nil)
            colossus.motion(h, "stand", { rate = 0, blend = BLEND })
        end
    elseif s == "idle" then
        -- Stood on (a rest spot, the back): it stands still, so the player can rest there.
        if self.cooldown > 0 or colossus.player_on(h) then return end
        if math.abs(bearing) > math.rad(20) then
            self:set("turn", "turn_l")
        elseif dist > NEAR then
            self:set("approach", "walk")
        else
            self:set("swipe", "atk", { loop = false })
        end
    elseif s == "turn" or s == "approach" then
        if self.timer == 1 then
            local x, _, z, yaw = colossus.position(h)
            self.at = { x = x, z = z, yaw = yaw }
        end
        local at = self.at
        local step = math.max(-p.turn_speed, math.min(p.turn_speed, math.deg(bearing)))
        at.yaw = at.yaw + step
        if s == "approach" then
            local a, v = math.rad(at.yaw), p.walk_speed / 60
            local nx, nz = at.x + math.sin(a) * v, at.z + math.cos(a) * v
            if (nx - self.home.x) ^ 2 + (nz - self.home.z) ^ 2 < self.home.r ^ 2 then
                at.x, at.z = nx, nz
            end
        end
        colossus.move(h, at.x, at.z, at.yaw)
        if (s == "turn" and math.abs(bearing) < math.rad(4)) or (s == "approach" and dist <= NEAR)
            or self.timer > 600 then
            self.cooldown = 20
            self:set("idle", "stand")
        end
    elseif s == "swipe" then
        local _, frame, frames = colossus.motion_state(h)
        if not self.hit_done and frames > 0 and frame >= SWIPE_AT * frames then
            self.hit_done = true
            local damage = p.hit * (self.difficulty == "hard" and 1.5 or 1)
            local d = colossus.hurt_player(h, { node = HEAD_NODE, radius = BLOW_RADIUS, damage = damage })
            if self.trace then self.log("swipe: player %.1f from the head", d) end
        end
        if self.timer > 120 then
            self.cooldown = 90
            self:set("idle", "stand")
        end
    end
end

-- The death: the shaking stopped, the collapse.
function Brain:die()
    colossus.shake(self.h, nil)
    colossus.collapse(self.h)
    colossus.camera_shake("PLAYER_ACCUMULATE_ATTACK_CAM_VIB")
    self.state = "dead"
end

return Brain
