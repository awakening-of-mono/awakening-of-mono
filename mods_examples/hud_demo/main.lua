-- hud_demo: step 10's input actions, on-screen text and shapes, sounds and game text
-- (docs_site/docs/tutorials/input-screen-sound-text.md).

-- --8<-- [start:input]
-- Two actions with default buttons; the player can bind others in the Mods window.
input.action("ping", { pad = "l3", key = "P" })
input.action("panel", { pad = "r3", key = "H" })
-- --8<-- [end:input]

-- --8<-- [start:text]
-- text/en.txt and text/fr.txt set "hud_demo.title" and replace the first climbing hint when the mod loads;
-- text.set does the same from Lua, here in every language at once.
text.set("hud_demo.pings", "Pings: %d")
log.info(string.format("title in %s: %s", text.language(), text.get("hud_demo.title") or "none"))
log.info("the grab hint now reads: " .. (text.get("C:02664d2a:0", "en") or "none"))
local found = text.find("colossus", "en")
log.info(string.format("%d English strings mention a colossus; the first is %s", #found,
    found[1] and found[1].id or "none"))
-- --8<-- [end:text]

local pings, shown, tick = 0, true, 0
log.info(string.format("settings: corner %s, opacity %.1f, sounds %s", settings.get("corner"),
    settings.get("opacity"), settings.get("sound") and "on" or "off"))

-- --8<-- [start:tick]
mod.on_tick(function()
    tick = tick + 1
    if input.pressed("ping") then
        pings = pings + 1
        -- A sound of the mod's own on even pings, the game's "decide" sound effect on odd ones; the player's
        -- "Ping sounds" setting (mod.json "settings", the Mods page) turns both off.
        local quiet = not settings.get("sound")
        if quiet then
            log.info("ping sounds are off")
        elseif pings % 2 == 0 then
            sound.play("bell.ogg", { volume = 0.8 })
        else
            sound.play("chime.wav")
            sound.play_se("SeList_decide")
        end
        log.info(string.format("ping %d at tick %d (%s)", pings, tick, input.binding("ping")))
    end
    if input.released("panel") then
        shown = not shown
        log.info("panel " .. (shown and "shown" or "hidden"))
    end
    if not shown then
        return
    end
    local w, h = screen.size()
    -- A panel in the corner the player chose on the Mods page, clear of the HUD, scaled with the display.
    local x, y = settings.get("corner") == "Top left" and 30 or w - 330, 30
    screen.rect(x, y, 300, 96, { color = 0x101820, alpha = settings.get("opacity") })
    screen.rect(x, y, 300, 96, { color = 0xD8C8A0, fill = false, width = 2 })
    screen.text(x + 16, y + 12, text.get("hud_demo.title") or "hud_demo", { size = 30, color = 0xF0E6C8 })
    screen.text(x + 16, y + 54, string.format(text.get("hud_demo.pings"), pings), { size = 24 })
    screen.line(x + 16, y + 48, x + 284, y + 48, { color = 0xD8C8A0, alpha = 0.8, width = 1.5 })
    if tick % 600 == 1 then
        log.info(string.format("drawing on a %.0f x %.0f screen at tick %d", w, h, tick))
    end
end)
-- --8<-- [end:tick]
