-- Cenobia as the mount in Agro's place (docs_site tutorial "Another mount"). Once the player is in the world, Agro is
-- made again as Cenobia: her own skeleton and motions, moving as she moves in her fight; Agro's whistle and saddle.
-- Her armour, separate models hung on her as in her fight, is armour.lua's.
local CENOBIA = require("cenobia_drive")
local armour = require("armour")

local asked = false

mod.on_tick(function()
    if asked then
        local m = agro.mount_state()
        if m.state == "failed" then
            log.warn("Cenobia could not be the mount: " .. tostring(m.reason))
            asked = nil
        elseif m.state == "ready" and asked == true then
            log.info("Cenobia is the mount")
            asked = "done"
        end
        if m.state == "ready" then armour.tick(m.obj) end
        return
    end
    if asked == nil then return end
    local a = agro.state()
    local ok, _, _, _, _, hp, _, mode = pcall(colossus.player)
    local world = creatures.state()  -- unlocked once play runs in the world (not during the opening)
    if not a or not ok or mode ~= "DEFAULT" or hp <= 0 or not world.active or world.locked then return end
    -- Another mod may hold the mount already: give way with a warning.
    local done, why = pcall(agro.mount, CENOBIA)
    if not done then
        log.warn("Cenobia could not be the mount: " .. tostring(why))
        asked = nil
        return
    end
    asked = true
end)

mod.on_unload(armour.off)
