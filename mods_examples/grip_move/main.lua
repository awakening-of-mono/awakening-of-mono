-- A new grip move. groups/grip_move is written by
-- tools/make_grip_move_mod.py; this file only names its defs. Once the player is in the world, the group's motion,
-- its transitions and the GRIP2 control row with the action button join the player's own tables.
local asked = false

mod.on_tick(function()
    if asked then
        local s = player.motion_state()
        if s.state == "failed" then
            log.warn("grip move: " .. tostring(s.reason))
            asked = nil
        elseif s.state == "ready" and asked == true then
            log.info("grip move: ready")
            asked = "done"
        end
        return
    end
    if asked == nil then return end
    local ok, _, _, _, _, hp, _, mode = pcall(colossus.player)
    local world = creatures.state()
    if not ok or mode ~= "DEFAULT" or hp <= 0 or not world.active or world.locked then return end
    -- Another mod may hold it already (two mounts, two motion grafts): give way with a warning.
    local done, why = pcall(player.motions, {
        group = "grip_move",
        orient = "GM_PLAYER_GRIP_MOVE",      -- into the move from the grip's motions, and its way back
        motions = "GM_PLAYER_GRIP_MOVE",     -- 1 the move
        modes = "GM_PLAYER_CONTROL_MODE",    -- 1 the game's GRIP2 row with the action button's row added
        replace = { ControlMode_PLAYER_GRIP2 = 1 },
    })
    if not done then
        log.warn("grip move: " .. tostring(why))
        asked = nil
        return
    end
    asked = true
end)
