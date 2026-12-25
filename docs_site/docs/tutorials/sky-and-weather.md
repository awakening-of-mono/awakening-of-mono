# Sky and weather

The game has **no weather system and no time of day**. The sun never moves and the light of an area never changes
while you stand in it. What it has:

- **One sky dome** for the whole world, with its clouds and the sun's glow painted on it.
- **Malus's storm**, the only weather in play: over his square a dark sky fades in over the normal one, and lightning
  flashes. Each flash is a quick flash of the fog toward a pale grey, with the bolt model.
- Rain only inside the opening cutscene, and the ending's sky change inside its own cutscene. Neither exists in play.

A mod brings the storm and the opening's rain anywhere, turns the sky on and off or puts a model of its own in place
of it, through the fields `sky`, `lightning` and `rain` of a **look** (the same look as
[Fog and light](fog-and-light.md)), and plays the lightning on demand with `weather.lightning`.

!!! note "Early API"
    The `weather` calls, and the `sky`, `lightning` and `rain` fields of a look, are experimental: they may change in
    any release, and [API changes](../reference/api_changes.md) lists each break.

## The sky in a look

```lua
ambient.set { sky = "malus" }    -- Malus's dark sky over the world's, fading in as at his fight
ambient.set { sky = "none" }     -- no dome: the fog colour behind the land
ambient.set { sky = "world" }    -- the world's dome alone (at Malus's square, his dark sky switched off)
ambient.reset()                  -- the game's sky again
```

<figure id="three-skies" class="aom-panels" markdown style="--ratio: 960 / 800; --columns: 3">

-   **`sky = "world"`**

    ![The shrine's tower over a green field, under a pale sky with loose grey clouds.](../assets/media/docs/learn/sky-world.webp)

-   **`sky = "malus"`**

    ![The same view under a heavier blue-green sky full of dark clouds.](../assets/media/docs/learn/sky-malus.webp)

-   **`sky = "none"`**

    ![The same view before a flat pale colour with no clouds at all.](../assets/media/docs/learn/sky-none.webp)

<figcaption markdown>

One place under three skies: the world's dome, Malus's sky over it, and no dome, which leaves the fog colour. The light on
the land stays the same: the near-black of Malus's fight comes from his fog and light too, `use = "malus"`.

</figcaption>
</figure>

`sky` is not blended: the dark sky has its own fade-in, the others change at once.

A sky of your own is a model in one of your mod's asset groups (`mod.json` `"groups"`), named as `placed.add` names
one:

```lua
ambient.set { sky = { object = "MY_SKY", group = "sky", scale = 1 } }
```

The world's dome is hidden and your model stands where the dome stands. The dome only moves when the world is loaded
again (a warp, a load); your model goes with it.

## Lightning

```lua
ambient.set { lightning = true }    -- the storm flashes here, on and on, until reset
weather.lightning()                 -- one pass of the storm's lightning here, then it goes
weather.lightning { seconds = 5 }   -- or for five seconds
weather.lightning { x = 110, z = -230 } -- somewhere else
```

The flashes are fog balls that light up when the camera is inside them, so the storm is placed round the player,
as it stands round you at Malus's restart point, and a look's lightning follows the player.

`ambient.set { lightning = false }` switches Malus's own storm off at his square: no flash and no bolt while the look
holds, though his square's script keeps trying to start the storm again. `ambient.reset()` gives it back.

The flashes are fog flashes: a look that sets the **fog** too holds the fog where the look puts it, so leave the fog
out of a stormy look if you want the flashes seen.

## Rain

```lua
ambient.set { rain = true }    -- the opening's rain, round the camera, until reset
```

It is the opening's own rain: its falling drops and splashes, placed round the camera wherever you go. The opening's
data is loaded while it falls.

## In a zone, an arena or a cutscene

Everything that takes a look takes `sky`, `lightning` and `rain`:

```lua
ambient.zone("storm", { x = 110, z = -230, r = 60, sky = "malus", lightning = true })
arena.enter { ..., ambient = { use = "malus", sky = "malus", lightning = true } }
cutscene.play {
    { ambient = { sky = "malus", lightning = true, blend = 0 } },
    { camera = { keys = keys } },
    { lightning = true },               -- one more pass on this shot (or { seconds = 2 })
    { ambient = false },
}
```

The colossus workbench's **Ambient zone** item has a **Sky** and a **Lightning** choice beside its look; they are
saved in `data/placement.json` with the zone.

## What is in force

```lua
local w = weather.get()
log.info(string.format("sky %s, lightning %s, rain %s, thunder %d", w.sky, tostring(w.lightning), tostring(w.rain),
    w.thunder))
for _, o in ipairs(w.objects) do
    log.info(string.format("%s (%s, %s) at %.0f, %.0f", o.name, o.by, o.state, o.x, o.z))
end
```

## How the game does it

The world's dome is a placed object of the world's common layout, laid out at the centre of the area the world is
loaded around. Malus's square's layout places three animations: the dark sky's, which fades a dark dome in, a
misty one, and the lightning's, which loops its bolt and the fog balls that flash. His square's event script starts
them when you arrive, and starts them again whenever the lightning is switched off. Its thunder comes with the
storm's animations. A mod's sky and lightning are the same animations, made from his square's data (loaded while
they stand), or his own switched off and on again; a hidden dome is a placed row taken out, as `placed.hide` does.

The opening's rain is nine particle emitters and four rain sheets its rainy shot places near its camera. A look's
rain places the same thirteen at the shot's places and moves them with the camera every frame.

There is nothing to tie to a clock: no moving sun, no clouds of their own.
