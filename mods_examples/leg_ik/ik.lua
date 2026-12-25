-- A two-bone leg solver in Lua, run from colossus.on_pose: the motion has posed the body, the world matrices are not
-- built yet, and colossus.pose_node / colossus.pose_rotate read and turn the pose being built.
local IK = {}

local function sub(a, b) return { a[1] - b[1], a[2] - b[2], a[3] - b[3] } end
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
local function pos(h, i) return { colossus.pose_node(h, i) } end

-- --8<-- [start:two_bone]
-- Bends the knee (leg[2]) until hip to foot spans hip to target, then swings the hip (leg[1]) so the foot (leg[3])
-- lands on target. Returns false when the target is out of reach; the leg then points at it as far as it goes.
function IK.two_bone(h, leg, target)
    local A, B, C = pos(h, leg[1]), pos(h, leg[2]), pos(h, leg[3])
    local u, v = sub(B, A), sub(C, B)
    local a, b = len(u), len(v)
    local d0 = len(sub(target, A))
    local lo, hi = math.abs(a - b) * 1.001 + 1e-4, (a + b) * 0.999
    local d = math.max(lo, math.min(hi, d0))
    local n = cross(u, v)
    if len(n) > 1e-5 * a * b then
        -- turning the shin about u x v opens the angle at the knee's outside, so the inside angle shrinks
        local cur = math.pi - angle(u, v)
        local want = math.acos(math.max(-1, math.min(1, (a * a + b * b - d * d) / (2 * a * b))))
        colossus.pose_rotate(h, leg[2], n[1], n[2], n[3], math.deg(cur - want))
    end
    C = pos(h, leg[3])
    local AC, AT = sub(C, A), sub(target, A)
    local ax = cross(AC, AT)
    if len(ax) > 1e-6 then
        colossus.pose_rotate(h, leg[1], ax[1], ax[2], ax[3], math.deg(angle(AC, AT)))
    end
    return d0 >= lo and d0 <= hi
end
-- --8<-- [end:two_bone]

-- Ground fitting for several legs: each foot keeps its height above the pose's lowest foot (its swing) over the ground
-- under it, plus `lift`. opts: legs, lift, smooth (0..1 of the change taken each pose), log (a function), every.
function IK.new(h, opts)
    local self = { h = h, legs = opts.legs, lift = opts.lift or 0.4, smooth = opts.smooth or 0.5, off = {},
        log = opts.log, every = opts.every or 0, poses = 0, stats = {} }
    for k = 1, #self.legs do
        self.off[k] = 0
        self.stats[k] = { n = 0, before = 0, after = 0, low0 = math.huge, low1 = math.huge, missed = 0 }
    end
    return setmetatable(self, { __index = IK })
end

function IK:pose()
    local h = self.h
    local feet, lowest = {}, math.huge
    for k, leg in ipairs(self.legs) do
        feet[k] = pos(h, leg[3])
        lowest = math.min(lowest, feet[k][2])
    end
    self.poses = self.poses + 1
    for k, leg in ipairs(self.legs) do
        local C = feet[k]
        local ground = colossus.terrain(h, C[1], C[3])
        if ground then
            local goal = ground + (C[2] - lowest) + self.lift - C[2]
            self.off[k] = self.off[k] + (goal - self.off[k]) * self.smooth
            if not IK.two_bone(h, leg, { C[1], C[2] + self.off[k], C[3] }) then
                self.stats[k].missed = self.stats[k].missed + 1
            end
            local after = pos(h, leg[3])[2]
            local s = self.stats[k]
            s.n = s.n + 1
            s.before = s.before + (C[2] - ground)
            s.after = s.after + (after - ground)
            s.low0 = math.min(s.low0, C[2] - ground)
            s.low1 = math.min(s.low1, after - ground)
        end
    end
    if self.log and self.every > 0 and self.poses % self.every == 0 then
        for k, s in ipairs(self.stats) do
            if s.n > 0 then
                self.log(string.format("[lua-ik] pose %d leg %d: foot above ground mean %.3f -> %.3f, lowest %.3f -> "
                    .. "%.3f (before -> after, %d poses), %d out of reach", self.poses, k, s.before / s.n,
                    s.after / s.n, s.low0, s.low1, s.n, s.missed))
            end
            self.stats[k] = { n = 0, before = 0, after = 0, low0 = math.huge, low1 = math.huge, missed = 0 }
        end
    end
end

return IK
