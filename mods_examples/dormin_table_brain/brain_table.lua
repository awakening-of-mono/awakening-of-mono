-- Dormin's brain as data: modes, the motion each plays, and the transitions between them. colossus.brain() lays this
-- table out as the game's own script records and the colossus runs them through the game's script data system,
-- as the sixteen colossi run theirs. The form: docs_site/docs/tutorials/table-brain.md.
--
-- A transition is taken when its `when` conditions all hold (or one of `any`), no sooner than `after` seconds into
-- the mode; the first one that holds, in list order, wins. Conditions and functions are the game's own, by name.
-- A mode's `look` is where the head turns while it runs ("player", a point {x, y, z}, a skeleton node, or false for
-- the head at rest); a mode without one keeps the look of the mode before, as the colossi's modes do.

-- The lower arms and the fingers: an arm blow lands at whichever is nearest the player.
local ARMS = { 15, 32, 16, 18, 20, 22, 24, 26, 33, 35, 37, 39, 41, 43 }
local FEET = { 4, 8 }

return {
    start = "idle",
    -- The open field east of the shrine: walking stays inside this circle.
    arena = { x = 110, z = -230, r = 45 },

    -- How each motion plays. `face` turns the body toward the player (degrees a second), `speed` walks it ahead (world
    -- units a second), `blows` strike at fractions of a one-shot motion, `add` layers an additive motion.
    -- A walk's speed is Dormin's own stride at its rate and scale 3 (its stance foot slides 0.102 a walk frame at scale 1,
    -- colossus.measure_motion), so a standing foot does not skate.
    -- --8<-- [start:motions]
    motions = {
        stand = { anim = "stand", face = 30 },
        -- Held on to, between shakes: the stand at under half its rate, so its sway does not throw a raised sword
        -- (a grip drops into a hang when the ground under it moves fast enough).
        hold = { anim = "stand", rate = 0.1 },
        walk = { anim = "walk", rate = 0.30, speed = 5.5, face = 25 },
        stride = { anim = "walk", rate = 0.38, speed = 7.0, face = 35 },
        attack = { anim = "atk", loop = false, ["then"] = "stand",
                   blows = { at = { 0.42, 0.58 }, nodes = ARMS, damage = 24, radius = 3 } },
        stomp = { anim = "jump", loop = false, ["then"] = "stand",
                  blows = { at = { 0.7 }, nodes = FEET, damage = 18, radius = 4 } },
        shake = { anim = "stand", add = "add_common_reaction", add_every = 45 },
        roar = { anim = "whistle", loop = false, ["then"] = "stand" },
    },
    -- --8<-- [end:motions]

    modes = {
        -- --8<-- [start:idle]
        -- Calm: faces the player, walks up to them, swings when they are near.
        idle = {
            motion = "stand",
            look = "player",
            go = {
                { to = "shake", when = { { "PlayerBossParentOverTime", 0.3 } } },
                { to = "rage", when = { { "LessMyselfLife", 60 } } },
                { to = "attack", after = 1.0, when = { { "LessDistanceToPlayerWorldXZ", 55 } } },
                { to = "approach", after = 1.5, when = { { "OverDistanceToPlayerWorldXZ", 55 } } },
            },
        },
        -- --8<-- [end:idle]
        approach = {
            motion = "walk",
            go = {
                { to = "shake", when = { { "PlayerBossParentOverTime", 0.3 } } },
                { to = "idle", when = { { "LessDistanceToPlayerWorldXZ", 45 } } },
                { to = "idle", after = 8 },
            },
        },
        attack = {
            motion = "attack",
            look = "player",
            go = {
                -- The swing has ended once `atk` is no longer the motion playing.
                { to = "idle", after = 1.0, when = { { "MyselfMotionCheck", "attack", expect = false } } },
            },
        },

        -- Held on to: bursts of shaking that drain the grip, with calm between, until the player lets go. While it
        -- shakes the head goes back to rest; between bursts it looks for the player again.
        -- --8<-- [start:shake]
        shake = {
            motion = "shake",
            look = false,
            every_tick = { { "SetGripDamage", -12 } },
            go = {
                { to = "calm", after = 1.7 },
            },
        },
        calm = {
            motion = "hold",
            look = "player",
            go = {
                { to = "idle", when = { { "PlayerBossParentOverTime", 0.05, expect = false } } },
                { to = "shake", after = 5 },
            },
        },
        -- --8<-- [end:shake]

        -- Below 60% life it roars once, then fights harder: a longer stride, stomps when the player is underfoot,
        -- and shorter calms when held.
        rage = {
            motion = "roar",
            look = { 110, 400, -230 }, -- it roars at the sky above the arena
            go = {
                { to = "fury", after = 1.0, when = { { "MyselfMotionCheck", "roar", expect = false } } },
            },
        },
        fury = {
            motion = "stand",
            look = "player",
            go = {
                { to = "fury_shake", when = { { "PlayerBossParentOverTime", 0.3 } } },
                { to = "stomp", after = 0.5, when = { { "LessDistanceToPlayerWorldXZ", 25 } } },
                { to = "fury_attack", after = 0.6, when = { { "LessDistanceToPlayerWorldXZ", 55 } } },
                { to = "charge", after = 0.8, when = { { "OverDistanceToPlayerWorldXZ", 55 } } },
            },
        },
        charge = {
            motion = "stride",
            go = {
                { to = "fury_shake", when = { { "PlayerBossParentOverTime", 0.3 } } },
                { to = "fury", when = { { "LessDistanceToPlayerWorldXZ", 45 } } },
                { to = "fury", after = 8 },
            },
        },
        fury_attack = {
            motion = "attack",
            go = {
                { to = "fury", after = 1.0, when = { { "MyselfMotionCheck", "attack", expect = false } } },
            },
        },
        stomp = {
            motion = "stomp",
            go = {
                { to = "fury", after = 1.0, when = { { "MyselfMotionCheck", "stomp", expect = false } } },
            },
        },
        fury_shake = {
            motion = "shake",
            look = false,
            every_tick = { { "SetGripDamage", -16 } },
            go = {
                { to = "fury_calm", after = 2.2 },
            },
        },
        fury_calm = {
            motion = "hold",
            look = "player",
            go = {
                { to = "fury", when = { { "PlayerBossParentOverTime", 0.05, expect = false } } },
                { to = "fury_shake", after = 3 },
            },
        },
    },
}
