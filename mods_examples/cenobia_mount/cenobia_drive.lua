-- Cenobia as the mount, moving as she moves in her own fight. Names and
-- numbers only: her model, motions and transition table are read from the player's own game when the mount loads.
return {
    object = "CERBERUS",     -- Cenobia's GameObject
    stage = 281,             -- the stage that holds her
    motion_stage = 263,      -- the stage that holds her motions (CERBERUS_COMMON)
    control = "colossus",    -- her own motions only, by her own transition table
    -- Her motion orient sheets: from each motion, by the key her fight's AI sends, the next motion, the pose it is
    -- taken at and the poses it blends over.
    orient = "CERBERUS,CERBERUS_ALWAYS",
    idle = "stand", walk = "walk_1", run = "run", back = "back",
    -- The keys of her table the pad asks for, by what they do ("#n": row n of the game's orient keys).
    keys = {
        go = "#130",      -- walk on (stand -> walk_start1; walk_1 <-> walk_2; run -> run)
        faster = "#133",  -- the walk's step into the run at its end (walk_2 -> walk_from_run1)
        run = "#146",     -- into the run at once (stand -> run_start)
        slower = "#145",  -- one speed down at the step's end (run -> run_from_walk1, walk_1 -> walk_1_end)
        stop = "#135",    -- stop at once (walk_1 -> walk_1_end, run -> run_end)
        turn_l = "#151", turn_r = "#150",  -- turning while moving (walk_1 -> walk_from_turn_l_2, run -> quickturn)
        spot_l = "#438", spot_r = "#437",  -- turning on the spot (stand -> turn_l_start -> turn_l_1 <-> turn_l_2)
        back = "#426",    -- backing up (stand -> back_start -> back)
        hit = "#260",     -- the charge meeting a wall (any motion -> body_attack -> shake)
    },
    -- Each motion's play speed as her fight plays it (motion speed, measured in her fight); others play at 1.
    speeds = {
        walk_start1 = 0.75, walk_start2 = 0.9, walk_1 = 1.05, walk_2 = 1.05, walk_from_run1 = 0.85,
        walk_from_run2 = 0.94, run_start = 0.73, run = 1.05, run_end = 1.07, run_from_walk1 = 0.94,
        run_from_walk2 = 1.05, turn_l_start = 0.71, turn_l_1 = 0.71, turn_l_2 = 0.71, turn_l_end_1 = 0.71,
        turn_l_end_2 = 0.71, turn_r_start = 0.71, turn_r_1 = 0.71, turn_r_2 = 0.71, turn_r_end_1 = 0.71,
        turn_r_end_2 = 0.71, walk_from_turn_l_1 = 1.05, walk_from_turn_l_2 = 1.05, walk_from_turn_r_1 = 1.05,
        walk_from_turn_r_2 = 1.05, turn_l_from_walk_1 = 1.05, turn_l_from_walk_2 = 1.05, turn_r_from_walk_1 = 1.05,
        turn_r_from_walk_2 = 1.05, quickturn_l_start = 1.15, quickturn_l = 1.15, quickturn_l_end = 1.15,
        quickturn_r_start = 1.15, quickturn_r = 1.15, quickturn_r_end = 1.15,
    },
    -- Her charge (L3, a button nothing answers while riding): her run at her charge's speed for as long as her fight
    -- runs it (0.6 s), then her run_end; what her head and chest meet breaks as her ruins break in her fight.
    charge = { button = "l3", motion = "run", speed = 1.12, time = 0.6, nodes = { "Bone_HEAD", "Bone_MUNE" },
               radius = 1.6 },
    seat = "Bone_KOSI",               -- her body root, mid-back
    seat_offset = { 0, 0.44, 0 },     -- on top of her back at KOSI (her model units)
    bridle = true,                    -- Agro's reins on her, over her head and neck from her mouth to his hands
    bridle_fit = { 0.20, -0.56, -0.72 }, -- the corners of her mouth (her head node's frame, model units; the left
                                         -- rein mirrors x)
}
