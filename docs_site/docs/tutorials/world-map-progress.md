# The sword's light, the map and saved progress

A colossus of your own should be found the way the game's are: the player raises the sword, the light gathers when it
points the right way, and the map shows where to go. Once it falls, the player's save should remember it. Three small
APIs do this: `world.sword_target`, `map.marker` and `mod.save_state`.

!!! note "Core and experimental calls"
    The `world` and `map` calls are experimental and may change in any release
    ([API changes](../reference/api_changes.md) lists each break); they work only from
    `on_tick`, an observer or a hook. `mod.save_state` is core, stays as it is, and works anywhere.

## Pointing the sword's light

```lua
local fox = colossus.spawn { group = "fox", x = 150, z = -234 }

mod.on_tick(function()
    if colossus.state(fox) == "ready" and not fightStarted then
        world.sword_target { colossus = fox, up = 8 }   -- aim 8 units above its root
    end
end)
```

`world.sword_target` takes a place (`{x, y, z}` or `{x =, y =, z =}`), a colossus handle (or `{colossus = h, up = n}`),
or `nil` to give the light back to the story. While a target is set, the game's own light works it out exactly as it
does for its colossi: the beam narrows as the sword turns toward the place and closes, with a shake of the pad, when it
points there. The story's next colossus is untouched; only the light's aim changes, and only while your mod holds the
target. Unloading the mod clears it.

<figure id="sword-light" class="aom-panels" data-button="bottom left" data-zoom="1400" markdown style="--ratio: 960 / 738">

-   **Far off**

    ![Wander from behind on a plain, sword raised toward rock walls. Four thin, separate beams spread from the blade to the upper left, well away from the ringed target.](../assets/media/docs/learn/sword-far.webp)
    <svg viewBox="0 0 960 738" aria-hidden="true"><circle cx="837" cy="152" r="52"/></svg>

    50 degrees off: `angle` is 1.

-   **Nearer**

    ![Wander from behind on a plain, sword raised toward rock walls. The beams are brighter and drawn together into a narrow fan, still left of the ringed target.](../assets/media/docs/learn/sword-nearer.webp)
    <svg viewBox="0 0 960 738" aria-hidden="true"><circle cx="837" cy="152" r="52"/></svg>

    25 degrees off: `angle` is still 1.

-   **On target**

    ![Wander from behind on a plain, sword raised toward rock walls. One thick, bright beam runs from the blade straight to the ringed target.](../assets/media/docs/learn/sword-on-target.webp)
    <svg viewBox="0 0 960 738" aria-hidden="true"><circle cx="837" cy="152" r="52"/></svg>

    `angle` is 0 and `pointing` is true.

<figcaption markdown>

One place, one target, three headings. The ring marks the direction of the target, which lies far beyond the rocks. The
small ornament in the second and third picture is the game's own sight.

</figcaption>
</figure>

`world.sword_state()` tells you what the light did: `pointing` is true while the sword points at the target, and
`calls` / `pointing_calls` count the frames. `angle` is what the light keeps of its own measure: below 0.01 on target,
and 1 whenever the sword points elsewhere. It does not count down, so it cannot tell you that the sword is getting nearer.

```lua
local s = world.sword_state()
if s.pointing then screen.text(40, 40, "There.") end
```

Once the fight begins, the light changes to the game's weak-point light by itself, as it does for the game's colossi.

## Markers on the map

```lua
map.marker { id = "fox", kind = "colossus", icon = 5, colossus = fox, label = "The fox" }
map.marker { id = "altar", kind = "shrine", x = -320, y = 12, z = 410, label = "Old altar", color = 0xFFD080 }
map.marker { id = "goal", kind = "cursor", pos = { 900, 0, -40 }, pulse = true }
```

The map screen (Start in play) draws your markers over its own, with its own pictures: one of the 16 colossus icons, the
shrine icon, the lizard icon or the player's cursor, tinted with `color`. A marker with `colossus = h` follows that
colossus. `label` is a short line under the icon. Setting a marker with an id you used before moves or changes it;
`map.remove(id)` removes one and `map.remove()` all of yours. `map.markers()` lists yours with the number of map frames
each was drawn on.

<figure id="map-markers" class="aom-panels" markdown style="--ratio: 1260 / 780; --columns: 1">

- **`kind = "colossus"`, `icon` 1 to 16**

    ![The game's map with sixteen small dark stone faces with blue eyes in four rows of four, numbered 1 to 16 from the top left to the bottom right, around the player's arrow.](../assets/media/docs/learn/map-colossus-icons.webp){ data-button="top" }
    <svg viewBox="0 0 1260 780" aria-hidden="true"><text x="95" y="180" style="fill: #ffffff; stroke: #101010; stroke-width: 5px; paint-order: stroke; font-family: inherit; font-size: 44px; font-weight: 700; text-anchor: middle">1</text><text x="444" y="180" style="fill: #ffffff; stroke: #101010; stroke-width: 5px; paint-order: stroke; font-family: inherit; font-size: 44px; font-weight: 700; text-anchor: middle">2</text><text x="795" y="180" style="fill: #ffffff; stroke: #101010; stroke-width: 5px; paint-order: stroke; font-family: inherit; font-size: 44px; font-weight: 700; text-anchor: middle">3</text><text x="1144" y="180" style="fill: #ffffff; stroke: #101010; stroke-width: 5px; paint-order: stroke; font-family: inherit; font-size: 44px; font-weight: 700; text-anchor: middle">4</text><text x="95" y="376" style="fill: #ffffff; stroke: #101010; stroke-width: 5px; paint-order: stroke; font-family: inherit; font-size: 44px; font-weight: 700; text-anchor: middle">5</text><text x="444" y="376" style="fill: #ffffff; stroke: #101010; stroke-width: 5px; paint-order: stroke; font-family: inherit; font-size: 44px; font-weight: 700; text-anchor: middle">6</text><text x="795" y="376" style="fill: #ffffff; stroke: #101010; stroke-width: 5px; paint-order: stroke; font-family: inherit; font-size: 44px; font-weight: 700; text-anchor: middle">7</text><text x="1144" y="376" style="fill: #ffffff; stroke: #101010; stroke-width: 5px; paint-order: stroke; font-family: inherit; font-size: 44px; font-weight: 700; text-anchor: middle">8</text><text x="95" y="571" style="fill: #ffffff; stroke: #101010; stroke-width: 5px; paint-order: stroke; font-family: inherit; font-size: 44px; font-weight: 700; text-anchor: middle">9</text><text x="444" y="571" style="fill: #ffffff; stroke: #101010; stroke-width: 5px; paint-order: stroke; font-family: inherit; font-size: 44px; font-weight: 700; text-anchor: middle">10</text><text x="795" y="571" style="fill: #ffffff; stroke: #101010; stroke-width: 5px; paint-order: stroke; font-family: inherit; font-size: 44px; font-weight: 700; text-anchor: middle">11</text><text x="1144" y="571" style="fill: #ffffff; stroke: #101010; stroke-width: 5px; paint-order: stroke; font-family: inherit; font-size: 44px; font-weight: 700; text-anchor: middle">12</text><text x="95" y="767" style="fill: #ffffff; stroke: #101010; stroke-width: 5px; paint-order: stroke; font-family: inherit; font-size: 44px; font-weight: 700; text-anchor: middle">13</text><text x="444" y="767" style="fill: #ffffff; stroke: #101010; stroke-width: 5px; paint-order: stroke; font-family: inherit; font-size: 44px; font-weight: 700; text-anchor: middle">14</text><text x="795" y="767" style="fill: #ffffff; stroke: #101010; stroke-width: 5px; paint-order: stroke; font-family: inherit; font-size: 44px; font-weight: 700; text-anchor: middle">15</text><text x="1144" y="767" style="fill: #ffffff; stroke: #101010; stroke-width: 5px; paint-order: stroke; font-family: inherit; font-size: 44px; font-weight: 700; text-anchor: middle">16</text></svg>

    The number is the icon's place on the game's sheet, not the colossus's number in the story.

- **`kind = "shrine"`, `"lizard"` and `"cursor"`**

    ![The same map with a green shrine, a pale lizard and an orange arrow, each with its name in white letters under it.](../assets/media/docs/learn/map-other-kinds.webp){ style="aspect-ratio: 1260 / 520" }

    The words under them are the markers' own `label`.

<figcaption markdown>

Every kind of marker, at its usual size and colour, enlarged. The arrow with the blue fan is the player, not a marker.

</figcaption>
</figure>

## Saved progress

```lua
mod.on_state_loaded(function()
    progress = mod.load_state() or { defeated = {} }
end)

colossus.on_defeated(function(h)
    progress.defeated[#progress.defeated + 1] = "fox"
    mod.save_state(progress)
end)
```

`mod.save_state(value)` sets your mod's state in the game being played: any value `json.save` could write, up to
64 KB. It is written each time the player saves the game, next to that save, and it comes back when that save is
loaded. `mod.on_state_loaded` runs on the tick after a load or a New Game, when `mod.load_state()` gives the state that
game holds: `nil` after a New Game.

The state is kept apart from the game's own save data: the story, its flags and the save's contents are never changed,
so the save still loads in a game with your mod turned off. A save made while your mod is off keeps your state with
it, so turning the mod back on later finds it again. Deleting the save deletes the state.
