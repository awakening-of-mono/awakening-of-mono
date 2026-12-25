-- Dormin's brain: one state at a time, ticked once a game tick by the fight. It reads the player's place, picks a
-- state, and drives the colossus through the `colossus` table. Every number that shapes the fight is in STAGES or
-- in the constants below.
local Brain = {}
Brain.__index = Brain

-- --8<-- [start:tables]
-- Six weak points by collision group (one skeleton node each).
Brain.POINTS = {
    { name = "chest", groups = { 10 } },
    { name = "head", groups = { 12, 11, 67, 68, 69 } },
    { name = "left arm", groups = { 14, 15 } },
    { name = "right arm", groups = { 31, 32 } },
    { name = "left thigh", groups = { 1 } },
    { name = "right thigh", groups = { 5 } },
}
-- --8<-- [end:tables]

-- --8<-- [start:stages]
-- Three stages; clearing a stage's points opens the next, each faster and harder on the player.
-- walk_speed (world units a second) is used only when the walk's stance foot does not slide; otherwise the body
-- walks at the walk's own stride at walk_rate, so a standing foot stays where it is. Gripped, the body shakes in
-- bursts the player can wait out: `burst` ticks of shaking (a reaction every `shake_every`, the grip drained each
-- tick) and then `calm` ticks of none.
Brain.STAGES = {
    { open = { 1, 2 }, walk_rate = 0.225, walk_speed = 2.5, turn_rate = 0.225, rest = 150, hit = 18,
      grip_drain = -0.3, shake_every = 50, burst = 100, calm = 300, stomp = false, turn_speed = 0.5 },
    { open = { 3, 4 }, walk_rate = 0.30, walk_speed = 3.2, turn_rate = 0.30, rest = 100, hit = 24,
      grip_drain = -0.4, shake_every = 45, burst = 130, calm = 240, stomp = true, turn_speed = 0.7 },
    { open = { 5, 6 }, walk_rate = 0.38, walk_speed = 4.0, turn_rate = 0.38, rest = 60, hit = 30,
      grip_drain = -0.5, shake_every = 40, burst = 160, calm = 180, stomp = true, turn_speed = 0.9 },
}
-- --8<-- [end:stages]

local BLEND = 8              -- motion frames each switch blends over, so a gripping player is not thrown by a pose snap
-- The lower arms and the hands' fingers: a blow lands at whichever is nearest the player at that frame.
local ATTACK_NODES = { 15, 32, 16, 18, 20, 22, 24, 26, 33, 35, 37, 39, 41, 43 }
local STOMP_NODES = { 4, 8 }    -- the feet
local ATTACK_HIT_AT = { 0.42, 0.58 } -- fractions of `atk` where the arms sweep through
local STOMP_HIT_AT = 0.7
local BLOW_RADIUS = 3            -- scale-1 units; the host scales it
local FACE_TOLERANCE = math.rad(25)
local LET_GO_TICKS = 30          -- off the body this long before the shaking stops

local function angleOf(x, z)
    return math.atan(x, z)
end

local function wrap(a)
    while a > math.pi do a = a - 2 * math.pi end
    while a < -math.pi do a = a + 2 * math.pi end
    return a
end

function Brain.new(h, opts)
    local self = setmetatable({}, Brain)
    self.h = h
    self.scale = opts.scale
    self.difficulty = opts.difficulty
    self.shake_strength = opts.shake_strength
    self.log = opts.log
    self.home = opts.home -- {x, z, r}: the arena it keeps to
    self.trace = opts.trace -- log each state change
    self.stage = 0
    self.state = "idle"
    self.timer = 0
    self.cooldown = 120
    self.frame_hits = {}
    self.remaining = {}
    self.stabs = 0
    self.on_point_cleared = opts.on_point_cleared -- fn(i, name) once a point's life is gone
    self.cleared = {}
    -- From the motions' own root and foot travel (colossus.measure_motion), filled by measure().
    self.walk = { fx = 0, fz = 1 }
    self.stride = 0 -- the stance foot's slide under the body per walk frame, at scale 1
    self.turn = { turn_l = 0, turn_r = 0 }
    self.strikes = nil -- body-local places of the attack nodes at each blow of `atk`
    return self
end

-- --8<-- [start:measure]
-- Plays each motion the brain moves by once and reads its travel. Runs before the fight, a few seconds in all.
function Brain:measure(wait)
    local h = self.h
    local function run(name, loop)
        colossus.measure_motion(h, name, { loop = loop })
        local info
        repeat
            wait(1)
            info = colossus.motion_info(h, name)
        until info.done
        return info
    end
    -- The walk's heading is the opposite of its stance foot's slide. The root's own travel is not used: the game
    -- moves it by the game clock, not by the frames the host steps, so it measures differently at each clock rate.
    local walk = run("walk", true)
    local foot = math.sqrt(walk.foot_forward ^ 2 + walk.foot_side ^ 2)
    if foot > 0.0001 then
        self.walk = { fx = walk.foot_side / foot, fz = walk.foot_forward / foot }
        self.stride = foot
    end
    for _, name in ipairs({ "turn_l", "turn_r" }) do
        self.turn[name] = run(name, false).root_turn
    end
    -- Where the arms and fingers are at each blow of `atk`, body-local: an attack is chosen only when one of them
    -- will pass within a blow's reach of the player.
    colossus.measure_motion(h, "atk", { loop = true })
    local strikes = {}
    repeat
        wait(1)
        local _, frame, frames = colossus.motion_state(h)
        for k, f in ipairs(ATTACK_HIT_AT) do
            if not strikes[k] and frames > 0 and frame >= f * frames then
                local pts = {}
                for _, n in ipairs(ATTACK_NODES) do
                    local ok, x, y, z = pcall(colossus.node, h, n)
                    if ok and x then
                        local lx, ly, lz = self:to_local(x, y, z)
                        pts[#pts + 1] = { n = n, x = lx, y = ly, z = lz }
                    end
                end
                strikes[k] = pts
            end
        end
    until colossus.motion_info(h, "atk").done
    self.strikes = {}
    for _, pts in pairs(strikes) do
        for _, q in ipairs(pts) do self.strikes[#self.strikes + 1] = q end
    end
    local lo, hi = math.huge, -math.huge
    for _, q in ipairs(self.strikes) do lo, hi = math.min(lo, q.y), math.max(hi, q.y) end
    self.log("measured: walk heading (%.2f, %.2f), turn_l %.3f and turn_r %.3f degrees a frame, %d strike places "
        .. "%.1f to %.1f from the root, walk stride %.2f a second at stage 1", self.walk.fx, self.walk.fz,
        self.turn.turn_l, self.turn.turn_r, #self.strikes, lo * self.scale, hi * self.scale,
        self.stride * self.scale * Brain.STAGES[1].walk_rate * 60)
end
-- --8<-- [end:measure]

-- A world place in the body's frame, at scale 1 (as colossus.player_local gives the player).
function Brain:to_local(x, y, z)
    local rx, ry, rz, yaw = colossus.position(self.h)
    local a = math.rad(yaw)
    local c, s = math.cos(a), math.sin(a)
    local dx, dy, dz = x - rx, y - ry, z - rz
    return (c * dx - s * dz) / self.scale, dy / self.scale, (s * dx + c * dz) / self.scale
end

-- The strike place nearest the player: its distance in world units, its bearing and its reach from the root.
function Brain:nearest_strike(me)
    local best
    for _, q in ipairs(self.strikes or {}) do
        local d = math.sqrt((me.x - q.x) ^ 2 + (me.y - q.y) ^ 2 + (me.z - q.z) ^ 2) * self.scale
        if not best or d < best.d then
            best = { d = d, bearing = angleOf(q.x, q.z), reach = math.sqrt(q.x * q.x + q.z * q.z) * self.scale }
        end
    end
    return best
end

function Brain:params()
    return Brain.STAGES[self.stage]
end

-- --8<-- [start:enter-stage]
-- The next stage's points open; the brain roars and starts it.
function Brain:enter_stage(n)
    self.stage = n
    local p = self:params()
    colossus.weak_open(self.h, p.open)
    for _, i in ipairs(p.open) do
        self.remaining[i] = colossus.weak_state(self.h, i)
    end
    self.log("stage %d: %s and %s open", n, Brain.POINTS[p.open[1]].name, Brain.POINTS[p.open[2]].name)
    if n > 1 then
        self:set("roar")
    end
end
-- --8<-- [end:enter-stage]

function Brain:stage_cleared()
    for _, i in ipairs(self:params().open) do
        if colossus.weak_state(self.h, i) > 0.01 then
            return false
        end
    end
    return true
end

-- --8<-- [start:set]
function Brain:set(state, motion, opts)
    if self.trace then
        local x, y, z, yaw = colossus.position(self.h)
        self.log("state %s -> %s (%s) at (%.1f, %.1f, %.1f) yaw %.0f", self.state, state, tostring(motion), x, y, z, yaw)
    end
    self.state = state
    self.timer = 0
    self.frame_hits = {}
    if motion then
        opts = opts or {}
        opts.blend = opts.blend or BLEND
        colossus.motion(self.h, motion, opts)
    end
end
-- --8<-- [end:set]

-- Where the player is: their body-local place and the angle the body must turn to face them.
function Brain:player_place()
    local lx, ly, lz = colossus.player_local(self.h)
    local want = wrap(angleOf(lx, lz) - angleOf(self.walk.fx, self.walk.fz))
    local me = { x = lx, y = ly, z = lz, dist = math.sqrt(lx * lx + lz * lz) * self.scale, turn = want }
    me.strike = self:nearest_strike(me)
    if me.strike then me.strike_turn = wrap(angleOf(lx, lz) - me.strike.bearing) end
    return me
end

-- --8<-- [start:blow]
-- Sends a blow once at each listed point of the current motion, at the listed node nearest the player.
function Brain:blow(at, nodes, damage)
    local _, frame, frames = colossus.motion_state(self.h)
    if frames <= 0 then return end
    for k, f in ipairs(at) do
        if not self.frame_hits[k] and frame >= f * frames then
            self.frame_hits[k] = true
            local px, py, pz = colossus.player()
            local best, bestD
            for _, node in ipairs(nodes) do
                local ok, x, y, z = pcall(colossus.node, self.h, node)
                if ok then
                    local d = (x - px) ^ 2 + (y - py) ^ 2 + (z - pz) ^ 2
                    if not bestD or d < bestD then best, bestD = node, d end
                end
            end
            if best then
                local _, _, _, _, hp = colossus.player()
                local d = colossus.hurt_player(self.h, { node = best, radius = BLOW_RADIUS, damage = damage })
                self.after_blow = { ticks = 3, hp = hp }
                self.log("blow at node %d, frame %.1f of %d: player %.1f from it, hp %.1f", best, frame, frames, d, hp)
            end
        end
    end
end
-- --8<-- [end:blow]

-- --8<-- [start:stabs]
-- A weak point lost life since the last tick: Dormin flinches.
function Brain:check_stabs()
    for _, i in ipairs(self:params().open) do
        local rem = colossus.weak_state(self.h, i)
        if rem < (self.remaining[i] or rem) - 0.001 then
            self.stabs = self.stabs + 1
            self.log("%s stabbed: %.2f left", Brain.POINTS[i].name, rem)
            colossus.add_motion(self.h, "add_magic_reaction")
            colossus.camera_shake("PLAYER_ACCUMULATE_ATTACK_CAM_VIB")
            if self.state ~= "shake" then
                self:set("react", "stand", { rate = 0.225 })
            end
        end
        self.remaining[i] = rem
        if rem <= 0.01 and not self.cleared[i] then
            self.cleared[i] = true
            if self.on_point_cleared then self.on_point_cleared(i, Brain.POINTS[i].name) end
        end
    end
end
-- --8<-- [end:stabs]

function Brain:tick()
    local h, p = self.h, self:params()
    self.timer = self.timer + 1
    self.cooldown = math.max(0, self.cooldown - 1)
    if self.after_blow then
        self.after_blow.ticks = self.after_blow.ticks - 1
        if self.after_blow.ticks == 0 then
            local _, _, _, _, hp, _, mode = colossus.player()
            self.log("after the blow: hp %.1f -> %.1f, mode %s", self.after_blow.hp, hp, mode)
            self.after_blow = nil
        end
    end
    self:check_stabs()
    if self:stage_cleared() and self.stage < #Brain.STAGES then
        self:enter_stage(self.stage + 1)
        return
    end
    -- On the body and not standing on it (player_on is also true for a player stood on a foot). A shaken player
    -- hangs in other modes than GRIP, so any mode but standing and running counts, and only a while off the body
    -- ends the shaking.
    local _, _, _, _, _, _, mode = colossus.player()
    local held = colossus.player_on(h) and mode ~= "DEFAULT" and mode ~= "RUN"
    self.off_body = held and 0 or (self.off_body or 0) + 1
    if held and self.state ~= "shake" and self.state ~= "roar" then
        -- On the body: no attacks; bursts of shaking that drain the grip, every stage harder, with calm between.
        self:set("shake", "stand", { rate = 0.225 })
        return
    end
    local me = self:player_place()
    local s = self.state
    if s == "shake" then
        if self.off_body >= LET_GO_TICKS then
            colossus.shake(h, nil)
            self.cooldown = p.rest
            self:set("idle", "stand")
            return
        end
        local t = (self.timer - 1) % (p.burst + p.calm)
        if t == 0 and self.shake_strength > 0 then
            colossus.shake(h, p.grip_drain * self.shake_strength, p.shake_every)
            if self.trace then self.log("shake burst (%d ticks)", p.burst) end
        elseif t == p.burst then
            colossus.shake(h, nil)
        end
    elseif s == "roar" then
        if self.timer == 1 then
            colossus.motion(h, "whistle", { loop = false, blend = BLEND })
            colossus.camera_shake("PLAYER_ACCUMULATE_ATTACK_CAM_VIB")
        elseif self.timer > 280 then
            self:set("idle", "stand")
        end
    elseif s == "react" then
        if self.timer > 45 then
            self:set("idle", "stand")
        end
    elseif s == "idle" then
        if self.cooldown > 0 then return end
        -- Far: face the walk's heading and approach. Near: turn so an arm's strike place faces the player, and
        -- attack once one of them passes within a blow of the player; too close for the arms, stomp.
        local st = me.strike
        local slack = BLOW_RADIUS * self.scale
        if not st or me.dist > st.reach + slack then
            if math.abs(me.turn) > FACE_TOLERANCE then
                self:start_turn(me.turn)
            else
                self:set("approach", "walk", { rate = p.walk_rate })
            end
        elseif math.abs(me.strike_turn) > math.rad(8) then
            self:start_turn(me.strike_turn, true)
        elseif st.d <= slack then
            self:set("attack", "atk", { loop = false })
        elseif p.stomp and me.dist < st.reach - slack then
            self:set("stomp", "jump", { loop = false })
        else
            self:set("approach", "walk", { rate = p.walk_rate })
        end
    elseif s == "approach" then
        if self.timer == 1 then
            local x, _, z, yaw = colossus.position(h)
            self.at = { x = x, z = z, yaw = yaw }
        end
        local at = self.at
        at.yaw = at.yaw + math.deg(me.turn) * 0.05 -- steer gently while walking
        local speed = self.stride > 0 and self.stride * self.scale * p.walk_rate or p.walk_speed / 60
        local a = math.rad(at.yaw)
        local fx, fz = self.walk.fx, self.walk.fz
        local nx = at.x + (math.cos(a) * fx + math.sin(a) * fz) * speed
        local nz = at.z + (-math.sin(a) * fx + math.cos(a) * fz) * speed
        if (nx - self.home.x) ^ 2 + (nz - self.home.z) ^ 2 < self.home.r ^ 2 then
            at.x, at.z = nx, nz
        end
        colossus.move(h, at.x, at.z, at.yaw)
        local st = me.strike
        if (st and me.dist <= st.reach + BLOW_RADIUS * self.scale * 0.5) or self.timer > 900 then
            self:set("idle", "stand")
        end
    elseif s == "turn" then
        if self.timer == 1 then
            local x, _, z, yaw = colossus.position(h)
            self.at = { x = x, z = z, yaw = yaw }
        end
        local want = self.turn_to_strike and me.strike_turn or me.turn
        local step = math.max(-p.turn_speed, math.min(p.turn_speed, math.deg(want)))
        self.at.yaw = self.at.yaw + step
        colossus.move(h, self.at.x, self.at.z, self.at.yaw)
        if math.abs(want) < math.rad(4) or self.timer > 400 then
            self.cooldown = 20
            self:set("idle", "stand")
        end
    elseif s == "attack" then
        self:blow(ATTACK_HIT_AT, ATTACK_NODES, p.hit * (self.difficulty == "hard" and 1.5 or 1))
        local name = colossus.motion_state(h)
        if self.timer > 30 and not name:find("atk") then
            self.cooldown = p.rest
            self:set("idle", "stand")
        end
    elseif s == "stomp" then
        if self.timer > 1 and not self.frame_hits[1] then
            local _, frame, frames = colossus.motion_state(h)
            if frames > 0 and frame >= STOMP_HIT_AT * frames then
                colossus.camera_shake("PLAYER_ACCUMULATE_ATTACK_CAM_VIB")
            end
        end
        self:blow({ STOMP_HIT_AT }, STOMP_NODES, p.hit * 0.75)
        local name = colossus.motion_state(h)
        if self.timer > 30 and not name:find("jump") then
            self.cooldown = p.rest
            self:set("idle", "stand")
        end
    end
end

-- A turn toward the player: the turn motion cycling under a turn the brain makes, a few degrees a tick. Played
-- once, a turn motion turns the root by its own amount, which cannot aim at the player.
function Brain:start_turn(want, to_strike)
    local p = self:params()
    self.turn_to_strike = to_strike
    local name = "turn_l"
    if self.turn.turn_l ~= 0 and (want > 0) ~= (self.turn.turn_l > 0) then
        name = "turn_r"
    end
    self:set("turn", name, { rate = p.turn_rate })
end

-- --8<-- [start:die]
-- The death: the collapse, the music down, the ground shaken.
function Brain:die()
    colossus.shake(self.h, nil)
    colossus.collapse(self.h)
    colossus.camera_shake("PLAYER_ACCUMULATE_ATTACK_CAM_VIB")
    self.state = "dead"
end
-- --8<-- [end:die]

return Brain
