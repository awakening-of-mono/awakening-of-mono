-- Box Mount: a model of its own as the mount in Agro's place. Once the player is in the world, Agro is made again
-- with this mod's skeleton, model and motions (its asset group, mod.json "groups"); she keeps the whistle, the riding
-- controls and the game's tables. Each of the game's horse motions plays the gait named here.
local settings = require("settings")
local cfg = settings.load()

local asked = false

mod.on_tick(function()
    if asked then
        local m = agro.mount_state()
        if m.state == "failed" then
            log.warn("Box Mount could not be the mount: " .. tostring(m.reason))
            asked = nil
        elseif m.state == "ready" and asked == true then
            log.info(string.format("Box Mount is the mount: %d horse motions mapped, %d hold", m.mapped, m.held))
            asked = "done"
        end
        return
    end
    if asked == nil then return end
    local ok, _, _, _, _, hp, _, mode = pcall(colossus.player)
    local world = creatures.state()  -- unlocked once play runs in the world (not during the opening)
    if not agro.state() or not ok or mode ~= "DEFAULT" or hp <= 0 or not world.active or world.locked then return end
    -- Another mod may hold it already (two mounts, two motion grafts): give way with a warning.
    local done, why = pcall(agro.mount, {
        group = "box_mount",          -- this mod's asset group
        object = "BOXMOUNT_P",     -- its game object (the import renamed Dormin's)
        gaits = {                -- the gait each horse motion plays, by the import's motion names
            idle = "idle", walk = "walk", canter = "canter", gallop = "gallop", stop = "stop",
            turn_l = "turn_l", turn_r = "turn_r",
        },
        seat = "Bone_OP_g",         -- the node the model's `seat` joint became
        speed = cfg.speed,       -- its travel: 1 = its own motions'
    })
    if not done then
        log.warn("Box Mount could not be the mount: " .. tostring(why))
        asked = nil
        return
    end
    asked = true
end)
