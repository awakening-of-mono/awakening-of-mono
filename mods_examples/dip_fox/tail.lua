-- The tail as a worm: a follow-the-leader chain run from colossus.on_pose. The motion has posed the body; each tail
-- joint, from the base out, is turned so its segment points between where the motion put it and where the segment's
-- far end was on the last pose (the lag), with a travelling sway, and kept off the ground. While the player is on the
-- tail (settle), each segment keeps the place it had and the sway and the lay stop: the game throws a player whose
-- ground moves under them into SLOPE and TUMBLE_DOWN (the player's control rows on the ground's velocity change).
local Tail = {}
Tail.__index = Tail

local function sub(a, b) return { a[1] - b[1], a[2] - b[2], a[3] - b[3] } end
local function add(a, b) return { a[1] + b[1], a[2] + b[2], a[3] + b[3] } end
local function mul(a, k) return { a[1] * k, a[2] * k, a[3] * k } end
local function len(a) return math.sqrt(a[1] * a[1] + a[2] * a[2] + a[3] * a[3]) end
local function cross(a, b)
    return { a[2] * b[3] - a[3] * b[2], a[3] * b[1] - a[1] * b[3], a[1] * b[2] - a[2] * b[1] }
end
local function angle(a, b)
    local la, lb = len(a), len(b)
    if la < 1e-6 or lb < 1e-6 then return 0 end
    local d = (a[1] * b[1] + a[2] * b[2] + a[3] * b[3]) / (la * lb)
    return math.acos(math.max(-1, math.min(1, d)))
end
-- a turned about the world's up by deg
local function yawed(a, deg)
    local r = math.rad(deg)
    local c, s = math.cos(r), math.sin(r)
    return { c * a[1] + s * a[3], a[2], -s * a[1] + c * a[3] }
end

local PRESS, PRESS_PITCH = 0.8, 30 -- a lying joint held 0.8 of its radius over the ground; degrees, see pose()

-- opts: nodes (the tail's joints, base first), radius (model units at each joint), scale, lag (0..1 of the last
-- pose kept, default 0.35), settle_lag (default 1), sway (degrees, default 4), log
function Tail.new(h, opts)
    return setmetatable({ h = h, nodes = opts.nodes, radius = opts.radius, scale = opts.scale or 1,
        lag = opts.lag or 0.35, settle_lag = opts.settle_lag or 1, sway = opts.sway or 4, prev = {}, posed = {}, ground = {}, t = 0,
        reach = 0,
        settle = false, log = opts.log, failed = false }, Tail)
end

function Tail:pose()
    local h = self.h
    self.t = self.t + 1
    local lag = self.settle and self.settle_lag or self.lag
    local amp = self.settle and 0 or self.sway
    local function pos(i) return { colossus.pose_node(h, i) } end
    self:lay(pos)
    for k = 1, #self.nodes - 1 do
        local A, B = pos(self.nodes[k]), pos(self.nodes[k + 1])
        local u = sub(B, A)
        local L = len(u)
        local d = u
        local prev = self.prev[k]
        if prev and len(sub(prev, B)) < 3 * L then
            local v = sub(prev, A)
            local lv = len(v)
            if lv > 1e-4 then d = add(mul(u, 1 - lag), mul(v, lag * L / lv)) end
        end
        if amp ~= 0 then d = yawed(d, amp * math.sin(self.t * 0.035 - 0.6 * k) * (k / #self.nodes)) end
        local ld = len(d)
        if ld > 1e-6 then
            local T = add(A, mul(d, L / ld))
            -- the ground under the joint, measured by ground() outside the pose (terrain answers nil in here)
            local g = self.ground[k + 1]
            local r = self.radius[k + 1] * self.scale
            local floor = g and g + r * 0.9
            -- lying (the head stuck): the motion's tail is a ramp from the rump down to the ground; a joint it brings
            -- to the ground is pressed onto it (0.8 of its radius over it), the fur squashed, so the ground's own
            -- bumps do not lift the tip out of a player's reach. Joints above that keep the motion's ramp. Pressed
            -- down, a segment turns at most to PRESS_PITCH below level (or the motion's own pitch, if steeper): the
            -- first joint pressed while the one above it kept the ramp turned its segment to 59..68 degrees, which a
            -- walking player cannot climb; capped, the drop is shared by the segments after it.
            local lying = g and self.lie and T[2] < g + r * 1.1
            if lying then floor = g + r * PRESS end
            if floor and (T[2] < floor or lying) then
                local down = floor < T[2]
                T[2] = floor
                if down then
                    local lim = math.sin(math.rad(math.max(PRESS_PITCH, math.deg(math.asin(math.max(-1, math.min(1,
                        -u[2] / L)))))))
                    if (A[2] - T[2]) / L > lim then
                        local hx, hz = d[1], d[3]
                        local hl = math.sqrt(hx * hx + hz * hz)
                        if hl > 1e-6 then
                            local c = math.sqrt(1 - lim * lim) * L / hl
                            T = { A[1] + hx * c, A[2] - lim * L, A[3] + hz * c }
                        end
                    end
                end
                d = sub(T, A)
            end
            local ax = cross(u, d)
            local a = angle(u, d)
            if a > 1e-4 and len(ax) > 1e-9 then
                colossus.pose_rotate(h, self.nodes[k], ax[1], ax[2], ax[3], math.deg(a))
            end
        end
        self.prev[k] = pos(self.nodes[k + 1])
    end
    -- the joints as this pose leaves them, for heights()
    for k, n in ipairs(self.nodes) do self.posed[k] = pos(n) end
end

-- Lying, the whole tail turned at its base so its last joint lies REACH of its radius over the ground under it: the
-- motion's ramp is drawn for level ground, and the ground behind the body can lie lower or higher. Eased in and out.
local REACH, REACH_MAX, REACH_RATE = 1.45, math.rad(25), 0.05
function Tail:lay(pos)
    local n = #self.nodes
    local A, B = pos(self.nodes[1]), pos(self.nodes[n])
    local v = sub(B, A)
    local hl = math.sqrt(v[1] * v[1] + v[3] * v[3])
    if hl < 1e-6 then return end
    local want = self.lie and self.ground[n]
    if self.settle then -- held where it is while the player is on the tail
    elseif want then
        local s = (want + self.radius[n] * self.scale * REACH - A[2]) / len(v)
        local turn = math.atan(v[2], hl) - math.asin(math.max(-0.99, math.min(0.99, s)))
        self.reach = self.reach + (math.max(-REACH_MAX, math.min(REACH_MAX, turn)) - self.reach) * REACH_RATE
    else
        self.reach = self.reach * (1 - REACH_RATE)
    end
    -- a positive turn about (vz, 0, -vx) lowers the end v points to
    if math.abs(self.reach) > 1e-4 then
        colossus.pose_rotate(self.h, self.nodes[1], v[3] / hl, 0, -v[1] / hl, math.deg(self.reach))
    end
end

-- The ground under each joint as the last pose left it; called once a tick, outside the pose.
function Tail:measure_ground()
    for k, n in ipairs(self.nodes) do
        local p = self.posed[k]
        if not p then p = { colossus.node(self.h, n) } end
        self.ground[k] = colossus.terrain(self.h, p[1], p[3])
    end
end

-- Each joint's height above the ground under it, base first, as the last pose left it (for the log).
function Tail:heights()
    local out = {}
    for k, n in ipairs(self.nodes) do
        local p = self.posed[k]
        local x, y, z
        if p then x, y, z = p[1], p[2], p[3] else x, y, z = colossus.node(self.h, n) end
        local g = colossus.terrain(self.h, x, z)
        out[k] = g and (y - g) or -1
    end
    return out
end

return Tail
