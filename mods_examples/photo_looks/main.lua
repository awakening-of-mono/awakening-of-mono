-- photo_looks: a photo mode filter and preset (its API: docs_site/docs/reference/api/photo.md).

-- A filter: the game's sepia with the Colour tab's controls on top of the player's own.
local ok, why = photo.add_filter({
    id = "dusk",
    name = { en = "Dusk", fr = "Crépuscule", de = "Dämmerung", it = "Crepuscolo", es = "Anochecer", ja = "黄昏" },
    base = "sepia",
    exposure = -0.4,
    contrast = 120,
    saturation = 80,
    temperature = 40,
})
log.info("dusk filter: " .. (ok and "added" or why))

-- A preset in the panel's own units, using the filter above. The player can load it and save it as new.
ok, why = photo.add_preset({
    id = "forbidden_land",
    name = { en = "Forbidden Land", fr = "Terre interdite", de = "Verbotenes Land", it = "Terra proibita",
             es = "Tierra prohibida", ja = "古えの地" },
    filter = "dusk",
    aspect = "2.39:1",
    vignette = 60,
    grain = 20,
    bloom = 150,
})
log.info("forbidden_land preset: " .. (ok and "added" or why))

-- photo.is_open() reads false from on_tick: the game, mods' on_tick included, is frozen while photo mode is open.
log.info("photo mode open at load: " .. tostring(photo.is_open()))
