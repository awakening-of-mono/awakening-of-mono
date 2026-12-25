-- dip_fox's brain: it walks up to the player, crouches, leaps and smashes its head into the ground where the player
-- stood, then is stuck there for a while with its tail a ramp from the ground up into its rump: the way up. One state at a time,
-- ticked once a game tick by the fight. The motions play as host-held loops at RATE frames a tick (real time for
-- motions written at 30 frames a second), and the brain moves on from each at a fraction of its length.
local Brain = {}
Brain.__index = Brain

-- Two weak points: the sigil on the broken tower in the middle of the back, then the one on the crown.
-- `groups` names the collision groups they follow (the back sigil Bone_HARA, the head sigil Bone_KAO).
Brain.POINTS = {
    { name = "back sigil", part = 1, groups = { 9 } },
    { name = "head sigil", part = 2, groups = { 12 } },
}
Brain.STAGES = {
    { open = { 1 }, walk_speed = 3.0, rest = 240, hit = 30, stuck = 1.0, grip_drain = -0.3 },
    { open = { 2 }, walk_speed = 3.6, rest = 180, hit = 36, stuck = 0.8, grip_drain = -0.4 },
}

-- The rig (tools/make_dip_fox_gltf.py --rig prints these): node numbers are Dormin's, the joints mapped onto them.
local ROOT, HEAD = 0, 12
Brain.TAIL = { 47, 48, 49, 50, 51, 52, 78, 55, 56, 57, 58, 59 }
Brain.TAIL_RADIUS = { 1.2, 1.492, 1.744, 1.921, 1.998, 1.971, 1.854, 1.656, 1.394, 1.089, 0.768, 0.466 }
Brain.FEET = { 4, 8, 17, 34 } -- the four spike tips
local ROOT_REST = 8.0                       -- the root above the tips standing, model units
local IMPACT = { 0.0, -3.79, 10.10 }        -- where the head meets the ground, body-local model units
local SLAM_AT = 0.35                        -- of the slam's length
local JUMP_BELOW = { { 0.0, 5.0 }, { 0.15, 7.4 }, { 0.45, 4.2 }, { 0.75, 4.6 }, { 1.0, 5.8 } }
-- the motions: the game's name for each (the import map's), and the fraction of its length the brain moves on at
local M = { stand = "stand", walk = "walk", crouch = "squat_start", jump = "jump", slam = "atk",
            stuck = "squat_loop", recover = "squat_end" }
local RATE = 0.5
Brain.RATE = RATE
Brain.DEATH_SECONDS = 3.0                   -- the generator's death motion (whistle), lying still after it
local CROUCH_END = 1.0 / 1.2                -- the crouch's last fifth holds still
local JUMP_HEIGHT = 9                       -- world units at the top of the leap
local JUMP_MAX = 45                         -- the farthest the root leaps, world units
local BLOW_RADIUS = 2.0                     -- scale-1 units round the impact; the host scales it
local TURN_SPEED = 0.8                      -- degrees a tick
local FACE = 12                             -- degrees: near enough to face the player to leap
local LET_GO_TICKS = 30
local LEAN_MAX = 15                         -- degrees: the most the body leans with the ground
local LEAN_RATE = 0.05                      -- of the way to the ground's slope, each tick
local HEAD_LOW = { -4.02, -0.24 }           -- the head's lowest point from the head joint stuck, model units (y, z)
local HEAD_CLEAR = 0.3                      -- world units: the head's lowest point over its ground, pressed
local SINK = 2.0                            -- world units: the most a spike tip sinks into its ground, pressed
local PRESS_RATE = 0.15                     -- of the way, each tick
local PRESS_TICKS = 120                     -- into the stuck loop: then the height is held, as a placed root is (a
                                            -- player on the body is thrown off by every move of it)
-- The game's own particles at the impact (colossus.effect): rows of Dormin's particle sheet DORMIN_PARTICLE, which
-- the group holds: the dust Dormin's feet raise, the broken ground and the shock ring.
local SLAM_EFFECTS = { "MINO_FOOT_DUST", "GROUND_DEST_BROKEN_16", "SHOCKWAVE_ADD" }

local function wrap(a)
    while a > math.pi do a = a - 2 * math.pi end
    while a < -math.pi do a = a + 2 * math.pi end
    return a
end

local function piecewise(t, u)
    for k = 2, #t do
        if u <= t[k][1] then
            local f = (u - t[k - 1][1]) / (t[k][1] - t[k - 1][1])
            return t[k - 1][2] + (t[k][2] - t[k - 1][2]) * f
        end
    end
    return t[#t][2]
end

-- opts: scale, difficulty, shake_strength, stuck_seconds, home {x, z, r}, log, trace, tail (tail.lua's), damage
-- (a function: the player's damage taken so far)
function Brain.new(h, opts)
    local self = setmetatable({}, Brain)
    for k, v in pairs(opts) do self[k] = v end
    self.h = h
    self.stage = 0
    self.state = "idle"
    self.timer = 0
    self.cooldown = 120
    self.remaining = {}
    self.stabs = 0
    self.slams = 0
    self.fwd = 1 -- +1 when the head is on the body's local +z, measured at setup
    self.lean = { 0, 0 } -- degrees: the body tilted toward its front (lz) and its side (lx) with the ground
    self.lean_to = { 0, 0 }
    return self
end

function Brain:setup()
    local x, y, z = colossus.node(self.h, HEAD)
    local _, _, lz = self:to_local(x, y, z)
    self.fwd = lz >= 0 and 1 or -1
    self.log("the head is %.1f along the body's local z: forward is %sz", lz * self.scale, self.fwd > 0 and "+" or "-")
end

function Brain:to_local(x, y, z)
    local rx, ry, rz, yaw = colossus.position(self.h)
    local a = math.rad(yaw)
    local c, s = math.cos(a), math.sin(a)
    local dx, dy, dz = x - rx, y - ry, z - rz
    return (c * dx - s * dz) / self.scale, dy / self.scale, (s * dx + c * dz) / self.scale
end

-- The ground's slope under the four feet, body-local: the game stands the body on its highest foot's ground, so on a
-- slope the motion's level body leaves the downhill feet, the head and the tail's tip above the ground. Measured once a
-- tick (terrain answers nil inside the pose); the body leans toward it over about a second.
function Brain:measure_slope()
    local pts = {}
    for _, n in ipairs(Brain.FEET) do
        local x, y, z = colossus.node(self.h, n)
        local g = colossus.terrain(self.h, x, z)
        if not g then return end
        local lx, _, lz = self:to_local(x, y, z)
        pts[#pts + 1] = { lx * self.scale, lz * self.scale, g }
    end
    local function slope(i)
        local mid = 0
        for _, q in ipairs(pts) do mid = mid + q[i] / #pts end
        local a, b = { 0, 0, 0 }, { 0, 0, 0 }
        for _, q in ipairs(pts) do
            local s = q[i] > mid and a or b
            s[1], s[2], s[3] = s[1] + q[i], s[2] + q[3], s[3] + 1
        end
        if a[3] == 0 or b[3] == 0 then return 0 end
        local d = a[1] / a[3] - b[1] / b[3]
        local deg = math.deg(math.atan((a[2] / a[3] - b[2] / b[3]) / d))
        return math.max(-LEAN_MAX, math.min(LEAN_MAX, deg))
    end
    self.lean_to = { slope(2), slope(1) }
    for i = 1, 2 do self.lean[i] = self.lean[i] + (self.lean_to[i] - self.lean[i]) * LEAN_RATE end
end

-- Inside the pose: the whole body turned about its root onto the ground's slope (the feet, head and tail with it).
function Brain:pose_lean()
    local _, _, _, yaw = colossus.position(self.h)
    local a = math.rad(yaw)
    local c, s = math.cos(a), math.sin(a)
    -- a positive turn about (vz, 0, -vx) lowers the side the body-local direction v points to
    if math.abs(self.lean[1]) > 0.01 then colossus.pose_rotate(self.h, ROOT, c, 0, -s, -self.lean[1]) end
    if math.abs(self.lean[2]) > 0.01 then colossus.pose_rotate(self.h, ROOT, -s, 0, -c, -self.lean[2]) end
end

-- A body-local place (scale 1) in the world.
function Brain:to_world(lx, lz)
    local rx, _, rz, yaw = colossus.position(self.h)
    local a = math.rad(yaw)
    local c, s = math.cos(a), math.sin(a)
    lx, lz = lx * self.scale, lz * self.scale
    return rx + c * lx + s * lz, rz - s * lx + c * lz
end

-- The player from the body: the angle to turn to face them and their distance across the ground from the root.
function Brain:player_place()
    local lx, ly, lz = colossus.player_local(self.h)
    lx, lz = lx * self.fwd, lz * self.fwd
    return { turn = math.atan(lx, lz), dist = math.sqrt(lx * lx + lz * lz) * self.scale, y = ly }
end

function Brain:params()
    return Brain.STAGES[self.stage]
end

function Brain:enter_stage(n)
    self.stage = n
    local p = self:params()
    colossus.weak_open(self.h, p.open)
    for _, i in ipairs(p.open) do self.remaining[i] = colossus.weak_state(self.h, i) end
    local names = {}
    for _, i in ipairs(p.open) do names[#names + 1] = Brain.POINTS[i].name end
    self.log("stage %d: %s open", n, table.concat(names, " and "))
end

function Brain:stage_cleared()
    for _, i in ipairs(self:params().open) do
        if colossus.weak_state(self.h, i) > 0.01 then return false end
    end
    return true
end

function Brain:set(state, motion, opts)
    if self.trace then
        local x, y, z, yaw = colossus.position(self.h)
        self.log("state %s -> %s (%s) at (%.1f, %.1f, %.1f) yaw %.0f", self.state, state, tostring(motion), x, y, z, yaw)
    end
    self.state = state
    self.timer = 0
    if motion then
        opts = opts or {}
        opts.rate = opts.rate or RATE
        opts.blend = opts.blend or 8
        colossus.motion(self.h, motion, opts)
    end
end

-- The current motion's progress, 0..1.
function Brain:progress()
    local _, frame, frames = colossus.motion_state(self.h)
    if frames <= 0 then return 0 end
    return frame / frames
end

function Brain:check_stabs()
    for _, i in ipairs(self:params().open) do
        local rem = colossus.weak_state(self.h, i)
        if rem < (self.remaining[i] or rem) - 0.001 then
            self.stabs = self.stabs + 1
            self.log("%s stabbed: %.2f left", Brain.POINTS[i].name, rem)
            colossus.add_motion(self.h, "add_magic_reaction")
            self:camera()
        end
        self.remaining[i] = rem
    end
end

function Brain:camera()
    for _, name in ipairs({ "BOSS_JITTER", "PLAYER_ACCUMULATE_ATTACK_CAM_VIB" }) do
        if colossus.camera_shake(name) then return name end
    end
end

-- On the body and not standing on it: any mode but standing and running.
function Brain:held()
    local on, group = colossus.player_on(self.h)
    local _, _, _, _, _, _, mode = colossus.player()
    return on and mode ~= "DEFAULT" and mode ~= "RUN", on, group
end

function Brain:on_tail(group)
    if group == 0 then return true end
    for _, n in ipairs(Brain.TAIL) do
        if n == group then return true end
    end
    return false
end

-- The gap between the ground and the underside of the tail at each joint (its height less its radius), as one line.
function Brain:tail_line()
    local parts = {}
    for k, y in ipairs(self.tail:heights()) do
        parts[k] = string.format("%.1f", y - Brain.TAIL_RADIUS[k] * self.scale)
    end
    return table.concat(parts, " ")
end

-- The posed head's lowest point in the world: the head joint and the point's offset from it in the stuck pose.
function Brain:head_low()
    local hx, hy, hz = colossus.node(self.h, HEAD)
    local _, _, _, yaw = colossus.position(self.h)
    local a, off = math.rad(yaw), HEAD_LOW[2] * self.scale * self.fwd
    return hx + math.sin(a) * off, hy + HEAD_LOW[1] * self.scale, hz + math.cos(a) * off
end

-- Each spike tip over the ground under it, and the follow height: the root where the game would stand it (its
-- highest foot's ground plus the clearance).
function Brain:tips()
    local _, ry = colossus.position(self.h)
    local gaps, follow = {}, nil
    for k, n in ipairs(Brain.FEET) do
        local x, y, z = colossus.node(self.h, n)
        local g = colossus.terrain(self.h, x, z)
        if not g then return nil end
        gaps[k] = y - g
        local r = ry - gaps[k] + self.clearance
        follow = follow and math.max(follow, r) or r
    end
    return gaps, follow
end

-- From the slam's impact through the stuck loop the head is driven onto the ground under it: the game stands the body
-- on its highest foot, so where the ground falls away under the head (or the plane of the feet does not reach it) the
-- head would hang above it. The root is held lower until the head's lowest point lies HEAD_CLEAR over its ground,
-- the spike tips sinking at most SINK into theirs; eased over the slam's end and the stuck loop's first PRESS_TICKS, so
-- the body settles rather than drops, and then held still for the climb.
function Brain:press_head()
    local h = self.h
    local x, y, z = self:head_low()
    local g = colossus.terrain(h, x, z)
    local gaps = self:tips()
    if not g or not gaps then return end
    local drop = y - g - HEAD_CLEAR
    for _, gap in ipairs(gaps) do drop = math.min(drop, gap + SINK) end
    local rx, ry, rz, yaw = colossus.position(h)
    colossus.place(h, { x = rx, z = rz, y = ry - drop * PRESS_RATE, yaw = yaw })
    self.pressed = true
end

-- Recovering, the root eases back up to where the game stands it, then is followed again.
function Brain:release_head(last)
    if not self.pressed then return end
    local rx, ry, rz, yaw = colossus.position(self.h)
    local _, follow = self:tips()
    if last or not follow or math.abs(follow - ry) < 0.05 then
        colossus.place(self.h, { x = rx, z = rz, yaw = yaw })
        self.pressed = false
    else
        colossus.place(self.h, { x = rx, z = rz, y = ry + (follow - ry) * PRESS_RATE, yaw = yaw })
    end
end

-- The head's lowest point over the ground under it, the spike tips over theirs and the lean, as one line.
function Brain:head_line()
    local x, y, z = self:head_low()
    local g = colossus.terrain(self.h, x, z)
    local gaps = self:tips() or {}
    local tips = {}
    for k, v in ipairs(gaps) do tips[k] = string.format("%.1f", v) end
    return string.format("the head's lowest point %s over its ground; the tips %s over theirs; leaning %.1f forward, "
        .. "%.1f to the side (the ground %.1f, %.1f)", g and string.format("%.1f", y - g) or "?",
        table.concat(tips, " "), self.lean[1], self.lean[2], self.lean_to[1], self.lean_to[2])
end

function Brain:tick()
    local h, p = self.h, self:params()
    self.timer = self.timer + 1
    self.cooldown = math.max(0, self.cooldown - 1)
    self:check_stabs()
    if self:stage_cleared() and self.stage < #Brain.STAGES then
        self:enter_stage(self.stage + 1)
    end
    local held, on, group = self:held()
    -- The tail settles while the player is on it or the body is stuck with them on it anywhere.
    self.tail.settle = on and (self:on_tail(group) or self.state == "stuck")
    self.tail.sway = (self.state == "walk" or self.state == "turn") and 6 or (self.state == "idle" and 4 or 1)
    self.tail.lie = self.state == "stuck"
    self.tail:measure_ground()
    self:measure_slope()
    self.off_body = held and 0 or (self.off_body or 0) + 1
    local s = self.state
    local busy = s == "crouch" or s == "jump" or s == "slam" or s == "stuck" or s == "recover"
    if held and not busy and s ~= "shake" then
        self:set("shake", M.stand)
        return
    end
    local me = self:player_place()
    local reach = IMPACT[3] * self.scale
    if s == "shake" then
        if self.off_body >= LET_GO_TICKS then
            colossus.shake(h, nil)
            self.cooldown = p.rest
            self:set("idle", M.stand)
            return
        end
        local t = (self.timer - 1) % 400
        if t == 0 and self.shake_strength > 0 then
            colossus.shake(h, p.grip_drain * self.shake_strength, 50)
        elseif t == 100 then
            colossus.shake(h, nil)
        end
    elseif s == "idle" then
        if self.cooldown > 0 then return end
        if math.abs(math.deg(me.turn)) > FACE then
            self:set("turn", M.walk)
        elseif me.dist > reach + JUMP_MAX * 0.8 then
            self:set("approach", M.walk)
        else
            self:crouch(me)
        end
    elseif s == "turn" or s == "approach" then
        local x, _, z, yaw = colossus.position(h)
        local step = math.max(-TURN_SPEED, math.min(TURN_SPEED, math.deg(me.turn) * (s == "turn" and 1 or 0.05)))
        yaw = yaw + step
        if s == "approach" then
            local a = math.rad(yaw)
            local v = p.walk_speed / 60 * self.fwd
            local nx, nz = x + math.sin(a) * v, z + math.cos(a) * v
            if (nx - self.home.x) ^ 2 + (nz - self.home.z) ^ 2 < self.home.r ^ 2 then x, z = nx, nz end
        end
        colossus.move(h, x, z, yaw)
        if s == "turn" and math.abs(math.deg(me.turn)) < 3 then
            self:set("idle", M.stand)
        elseif s == "approach" and (me.dist <= reach + JUMP_MAX * 0.6 or self.timer > 1200) then
            self:set("idle", M.stand)
        elseif self.timer > 600 then
            self:set("idle", M.stand)
        end
    elseif s == "crouch" then
        if self:progress() >= CROUCH_END - 0.02 then self:leap() end
    elseif s == "jump" then
        local u = math.min(1, self.timer / self.jump.ticks)
        local j = self.jump
        local x, z = j.x0 + (j.x1 - j.x0) * u, j.z0 + (j.z1 - j.z0) * u
        local g = colossus.terrain(h, x, z) or j.g0
        local y = g + self.clearance + self.scale * piecewise(JUMP_BELOW, u) + JUMP_HEIGHT * math.sin(math.pi * u)
        colossus.place(h, { x = x, z = z, y = y, yaw = j.yaw })
        if u >= 1 then
            colossus.place(h, { x = j.x1, z = j.z1, yaw = j.yaw }) -- on the ground again, followed
            self:set("slam", M.slam, { blend = 2 })
            self.struck = false
        end
    elseif s == "slam" then
        if not self.struck and self:progress() >= SLAM_AT then
            self.struck = true
            self:impact()
        end
        if self.struck then self:press_head() end
        if self.struck and self.timer > 6 and self.after then
            self.after.ticks = self.after.ticks - 1
            if self.after.ticks <= 0 then
                local _, _, _, _, hp, _, mode = colossus.player()
                local took = self.damage() - self.after.damage
                self.log("slam %d: %s, damage taken %.1f, player mode %s, hp %.1f", self.slams,
                    took > 0 and "HIT" or "MISS", took, mode, hp)
                self.after = nil
            end
        end
        if self:progress() >= 0.95 then
            colossus.eye(h, "calm")
            self.stuck_ticks = math.floor(self.stuck_seconds * 60 * p.stuck)
            self:set("stuck", M.stuck, { blend = 3 })
            self.log("stuck for %.1f s; the gap under the tail at each joint: %s; %s", self.stuck_ticks / 60,
                self:tail_line(), self:head_line())
        end
    elseif s == "stuck" then
        if self.timer < PRESS_TICKS then self:press_head() end
        if self.timer % 120 == 0 then
            local _, _, g = colossus.player_on(h)
            self.log("stuck %d s: the gap under the tail at each joint: %s; player on group %s; tail IK poses %d; %s",
                self.timer // 60, self:tail_line(), tostring(g), self.tail.t, self:head_line())
        end
        -- The workbench's "hold the stuck pose" switch keeps it stuck for a climb tested by hand.
        local held = workbench and workbench.toggles and workbench.toggles().hold_stuck
        if held and self.timer >= self.stuck_ticks then self.stuck_ticks = self.timer + 1 end
        if self.timer >= self.stuck_ticks then
            self.log("recovering; the gap under the tail at each joint: %s", self:tail_line())
            self:set("recover", M.recover, { blend = 3 })
        end
    elseif s == "recover" then
        self:release_head(self:progress() >= 0.95)
        if self:progress() >= 0.95 then
            self.cooldown = p.rest
            self:set("idle", M.stand, { blend = 4 })
        end
    end
end

-- The crouch: the aim is where the player stands now; the eyes turn angry.
function Brain:crouch(me)
    local px, _, pz = colossus.player()
    self.aim = { x = px, z = pz }
    colossus.eye(self.h, "angry")
    self:set("crouch", M.crouch, { blend = 6 })
    self.log("crouch: the player %.1f from the root, the head lands %.1f ahead of it", me.dist, IMPACT[3] * self.scale)
end

-- The leap: the root flies so the head comes down on the aim.
function Brain:leap()
    local x0, y0, z0, yaw = colossus.position(self.h)
    local dx, dz = self.aim.x - x0, self.aim.z - z0
    local d = math.sqrt(dx * dx + dz * dz)
    if d > 0.01 then yaw = math.deg(math.atan(dx * self.fwd, dz * self.fwd)) end
    local reach = IMPACT[3] * self.scale
    local go = math.max(-12, math.min(JUMP_MAX, d - reach))
    local a = math.rad(yaw)
    local fx, fz = math.sin(a) * self.fwd, math.cos(a) * self.fwd
    local x1, z1 = x0 + fx * go, z0 + fz * go
    -- inside the arena: the leap is cut short at its edge
    local hx, hz = x1 - self.home.x, z1 - self.home.z
    local hd = math.sqrt(hx * hx + hz * hz)
    if hd > self.home.r then x1, z1 = self.home.x + hx / hd * self.home.r, self.home.z + hz / hd * self.home.r end
    local g0 = colossus.terrain(self.h, x0, z0) or (y0 - self.scale * 5.0 - self.clearance)
    self.jump = { x0 = x0, z0 = z0, x1 = x1, z1 = z1, yaw = yaw, g0 = g0, ticks = math.floor(1.2 * 60) }
    self.log("leap %.1f toward the aim %.1f away (yaw %.0f)", go, d, yaw)
    self:set("jump", M.jump, { blend = 2 })
end

-- The head meets the ground: a blow round it through the game's damage path, and the ground shakes.
function Brain:impact()
    local h, p = self.h, self:params()
    self.slams = self.slams + 1
    local x, z = self:to_world(IMPACT[1] * self.fwd, IMPACT[3] * self.fwd)
    local px, _, pz = colossus.player()
    local across = math.sqrt((px - x) ^ 2 + (pz - z) ^ 2)
    local dmg = p.hit * (self.difficulty == "hard" and 1.5 or 1)
    -- the blow and the dust sit on the ground under the head: at the impact the root still stands on its highest
    -- foot's ground (press_head lowers it from here on), which can leave the posed head (IMPACT's height) above it
    local _, ry = colossus.position(h)
    local g = colossus.terrain(h, x, z)
    local at = { IMPACT[1] * self.fwd, g and (g - ry) / self.scale + 0.3 or IMPACT[2], IMPACT[3] * self.fwd }
    local d = colossus.hurt_player(h, { at = at, radius = BLOW_RADIUS, damage = dmg, power = 2 })
    local shake = self:camera()
    local fx = {}
    for _, name in ipairs(SLAM_EFFECTS) do
        local ok, ex, ey, ez = colossus.effect(h, name, { at = at })
        fx[#fx + 1] = ok and string.format("%s at (%.1f, %.1f, %.1f)", name, ex, ey, ez)
            or string.format("%s not kicked (%s)", name, tostring(ex))
    end
    self.log("slam %d: effects %s; %s", self.slams, table.concat(fx, ", "), self:head_line())
    self.after = { ticks = 20, damage = self.damage() }
    self.log("slam %d: the head down at (%.1f, %.1f); the player %.1f from it across the ground, %.1f from the "
        .. "blow's centre (radius %.1f): %s; camera %s", self.slams, x, z, across, d, BLOW_RADIUS * self.scale,
        d <= BLOW_RADIUS * self.scale and "in range" or "out of range", tostring(shake))
end

-- The fight is over: no shaking, the tail flat and still. The fall itself is the death cutscene's (main.lua).
function Brain:die()
    colossus.shake(self.h, nil)
    self:release_head(true)
    self.tail.lie, self.tail.sway, self.tail.settle = true, 0, false
    self.state = "dead"
end

return Brain
