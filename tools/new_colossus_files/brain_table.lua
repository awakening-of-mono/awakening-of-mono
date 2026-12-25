-- @TITLE@'s brain as data (main.lua's BRAIN_KIND "table"): modes, the motion each plays, and the transitions between
-- them. colossus.brain() lays this table out as the game's own script records and the game's script data system runs
-- it every tick, as it runs the sixteen colossi's (docs_site/docs/tutorials/table-brain.md).
--
-- A transition is taken when its `when` conditions all hold (or one of `any`), no sooner than `after` seconds into
-- the mode; the first one that holds, in list order, wins. Conditions are the game's own, by name. main.lua fills
-- `arena` from data/placement.json.

local HEAD = { 12 } -- Bone_KAO: the swipe lands at the head

return {
    start = "idle",
    arena = { x = 110, z = -230, r = 45 },

    -- How each motion plays: `face` turns the body toward the player (degrees a second), `speed` walks it ahead (world
    -- units a second), `blows` strike at fractions of a one-shot motion.
    motions = {
        stand = { anim = "stand", face = 30 },
        hold = { anim = "stand", rate = 0.1 },
        walk = { anim = "walk", rate = 0.30, speed = 4.0, face = 25 },
        swipe = { anim = "atk", loop = false, ["then"] = "stand",
                  blows = { at = { 0.5 }, nodes = HEAD, damage = 15, radius = 3 } },
        shake = { anim = "stand", add = "add_common_reaction", add_every = 45 },
    },

    modes = {
        idle = {
            motion = "stand",
            look = "player",
            go = {
                { to = "shake", when = { { "PlayerBossParentOverTime", 0.3 } } },
                { to = "swipe", after = 1.0, when = { { "LessDistanceToPlayerWorldXZ", 30 } } },
                { to = "approach", after = 1.5, when = { { "OverDistanceToPlayerWorldXZ", 30 } } },
            },
        },
        approach = {
            motion = "walk",
            go = {
                { to = "shake", when = { { "PlayerBossParentOverTime", 0.3 } } },
                { to = "idle", when = { { "LessDistanceToPlayerWorldXZ", 25 } } },
                { to = "idle", after = 8 },
            },
        },
        swipe = {
            motion = "swipe",
            look = "player",
            go = {
                { to = "idle", after = 1.0, when = { { "MyselfMotionCheck", "swipe", expect = false } } },
            },
        },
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
    },
}
