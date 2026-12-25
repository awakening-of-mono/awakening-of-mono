# The colossus workbench

The workbench is a window for building a colossus inside the running game. It is a developer mode tool:
turn on developer mode, press **F12** for the Mods window and tick **Colossus workbench** at its top.
The workbench changes the running game (it pauses it, moves the player, turns damage off); it is not for play. What
it saves goes into your mod's own files: the placement and the cutscene cuts. The window has three tabs: **Colossus**
(below), **Placement** and **Cutscene camera**.

Everything the window does, a mod can also do from Lua with the `workbench` table, so a test mod can check a colossus
without anyone at the keyboard.

## Reload a colossus without restarting

Change the model, the collision or the motions in Blender, export and import again (the add-on's **Export and
import**, or `tools/import_gltf.py`), then press **Reload model, collision and motions**. The workbench:

1. despawns the colossus and lets the game unload its asset group, as it does when a fight ends;
2. packs the group again from `groups/<name>/` in your mod (the files the import wrote), without stopping the game;
3. puts the new group in place of the old one;
4. spawns the colossus again where it stood, with the same handle.

The window shows each step and how long it took. When something is wrong (a file missing, a `group.json` that does
not parse) it names the problem and spawns the colossus again as it was, so you can fix the file and press Reload
again.

Only what the group holds is reloaded. What your mod's Lua gave the colossus after it spawned (its brain, its weak
points, foot IK, `on_pose`) is set up again by your mod: `workbench.on_reloaded(fn)` calls `fn(h)` once the colossus is
back. Lua itself reloads with the Mods window's **Reload** button, as before.

A reload needs the group to unload, so it is refused while another colossus from the same group is up, and during a
fight. `mod.json` itself (a new group, a group renamed) still applies at the next start.

## Spawn and despawn

**Spawn beside the player** takes any loaded asset group, a scale and a distance (auto: a little more than the
colossus's size), and puts the colossus ahead and to the right of the player, facing them. **Despawn** unloads it; the
memory line under the buttons shows the game's free memory, which should come back to where it was.

## Time and camera

- **Pause**, **Step a frame** and **Speed** (0.05x to 2x, with presets) run the game slower or one frame at a time. While paused no game pass runs, mods' `on_tick` included.
- **Free camera** flies the camera: WASD, Q and E for down and up, Shift to go faster; Tab frees the cursor for the
  window. F8 switches it too.

## Motions

The colossus's motions are listed by name: the names of your glTF's animations and the old slot names (`stand`,
`walk`, `atk` ...). Pick one, choose **Loop** and a **Rate**, and press **Play**. Drag **Frame** to hold the motion at
any frame: the colossus stops there, so you can look at a pose from every side with the free camera.

## Brain

The table brain's mode, how long it has been in it, its ticks and mode changes, what the colossus is looking at and
its life. **Pause the brain** holds a table brain where it is; a brain written in Lua can read
`workbench.brain_pause(h)` and do the same.

## Player

- **No damage**: the player takes no damage and cannot die.
- **Infinite grip**: the grip stays full.
- **Hold the stuck pose**: a switch your brain reads (`workbench.toggles().hold_stuck`) to keep the colossus in the
  pose the player climbs it in, for as long as you need.

## Grab test

Choose a triangle of the body: aim the free camera's centre at it and press **Pick at the camera's centre**, or type
its collision group and number, or a weak point. It is drawn yellow on the body, with a line along its outside, and the
window says what its surface is to the player's hands: climbable, slippery, a weak point, or not climbable.

**Put the player there and grab** places the player against the triangle (on top of it when it faces up), holds R1
and watches for a hold. The result says whether the player holds the body, which group, triangle and weak point the
grip holds, what that surface is, the player's mode and how long it took. A hold on a different triangle than the
one chosen is normal near an edge; a miss on a climbable surface usually means it faces into the body or lies under
another surface.

## Climb check on the body

The climb checker (`tools/check_climb.py`) finds what a climber cannot do on your colossus. Write its report next to
your group:

```
python tools/check_climb.py my_mod/groups/my_colossus --scale 3 --json my_mod/groups/my_colossus/climb_check.json
```

then press **Load the climb check**. Its findings and warnings are listed, and the collision groups it names are
drawn on the body: orange for tops too steep to stand on, magenta for climbable surfaces the player hangs from, cyan
for ledges no hold finds, red for where a climb to an unreached weak point stops. Click a line to draw only its
groups. The report is read from the file as it is: run the checker again after a change.

## Placement: where the fight happens

The **Placement** tab sets the places a fight needs, in the real world, and saves them as `data/placement.json` in
your mod. A starter mod (`tools/new_colossus.py`) already reads every item: it spawns on the colossus spot, takes
the arena as its brain's home, waits for the trigger zone, and falls back to the camera spots when it has no intro or
death cut:

| Item | Is | Marker in the world |
|---|---|---|
| Colossus spawn | where the colossus stands and which way it faces | orange post and arrow |
| Player start | where the player arrives | green post and arrow |
| Arena bounds | a circle: the brain's home, where lunges stop (also saved as `home_radius`) | cyan ring on the ground |
| Trigger zone | a circle: walking into it starts the fight (below) | magenta ring |
| Ambient zone | a circle with a look of its own, blended in while the player stands in it ([Ambient zones](tutorials/fog-and-light.md#ambient-zones)) | amber ring |
| Water body | a circle of water: its **Surface** height and a **Current** (heading and speed); **Preview the water** makes it water until you stop ([Water](tutorials/water.md)) | blue ring |
| Intro camera, death camera | a camera spot: where it stands, what it looks at, its field of view | white and red cameras |

The selected item's marker is yellow.

<figure id="placement-markers" class="aom-shot" data-button="top left" markdown style="--ratio: 1288 / 721; --pin1: 11.9% 58.7% auto auto; --key1: #ffff00; --pin2: 87.7% 1.8% auto auto; --key2: #40ff40; --pin3: 84.5% auto auto 42.2%; --key3: #40ffff; --pin4: 39.7% auto auto 76.6%; --key4: #ff40ff; --pin5: 70.7% auto auto 44.5%; --key5: #2060ff; --pin6: 6.1% 17.6% auto auto; --key6: #ffffff; --pin7: 49.0% auto auto 1.5%; --key7: #ff4040">

![A grassy cliff top from above with thin coloured markers: a tall yellow post with an arrow in the middle, a large cyan ring round it, a small blue ring inside it on the left, a magenta ring across its right edge, a small green post and arrow outside, and a white and a red camera, each with a line to the middle.](assets/media/docs/learn/placement.webp)
<svg viewBox="0 0 1288 721" aria-hidden="true">
<g><path d="M498 86L611 112"/><circle cx="611" cy="112"/></g>
<g><path d="M1230 632L1247 500"/><circle cx="1247" cy="500"/></g>
<g><path d="M579 609L473 675"/><circle cx="473" cy="675"/></g>
<g><path d="M1021 286L992 388"/><circle cx="992" cy="388"/></g>
<g><path d="M608 510L528 487"/><circle cx="528" cy="487"/></g>
<g><path d="M1026 44L1116 51"/><circle cx="1116" cy="51"/></g>
<g><path d="M56 353L70 428"/><circle cx="70" cy="428"/></g>
</svg>

- Colossus spawn
- Player start
- Arena bounds
- Trigger zone
- Water body
- Intro camera
- Death camera

<figcaption markdown>

The markers from above, with every item but the ambient zone set. The spawn is yellow because it is the item selected in
the window; when another is selected, it is orange. The line from each camera ends at what it looks at.

</figcaption>
</figure>

1. Pick your mod at the top (the colossus's own mod is picked first). Its saved file is loaded.
2. Turn the **Free camera** on and fly to the place. Pick an item in the list.
3. For a spot or a circle press **Set where I aim**: it goes where the free camera's centre meets the ground. With the
   free camera off it goes at the player's feet. The colossus faces the player start, the player faces the colossus;
   **Facing** turns either. **Radius** (or **Radius to where I aim**) sizes a circle.
4. For a camera spot, frame the shot with the free camera and press **Set from the free camera**. **Look through it**
   puts the free camera back on that spot later.
5. **Preview the colossus here** stands your colossus on the spawn spot, or spawns one from your mod's asset group
   there.
6. **Save**. The window says where the file went; "Changed since the last save" shows until you do.

A spot is put on the ground there. "No ground answers" means that part of the world has not streamed in yet:
**Take the player there** walks the player over (it waits for the ground), then **Snap to the ground**.

In your mod:

```lua
local place = json.load("placement.json")
local h = colossus.spawn { group = "my_colossus", object = "MYCOLOSSUS_P",
    x = place.colossus.x, z = place.colossus.z, yaw = place.colossus.yaw, scale = 3 }
colossus.trigger("fight", place.trigger)                 -- watch the trigger zone
colossus.on_trigger(function(name) start_fight() end)    -- the player walked in
```

Below the items, **Paths** holds named paths a colossus walks while it is not after the player: type a name and
press **New path**, then **Add a point where I aim** for each point (a point goes after the selected one), **Move it
to where I aim** or **Delete the point**, and choose **Walk**: round, back and forth, or once. Each path is drawn with
a post at every point and an arrowhead on each leg, and is saved under `paths` in `data/placement.json`. A table
brain's mode walks one with `path = "name"`, a Lua brain with `colossus.follow_path(h, "name")`
([A path to walk](tutorials/colossus-paths.md)).

Below the paths, **World objects** holds changes to the objects the open world places (statues, arches, altars,
Cenobia's ruins) and objects your mod adds ([Objects placed in the world](tutorials/placed-objects.md)):

- **Pick the object where I aim** takes the game's object nearest the aim point; then **Hide it**, **Move it to
  where I aim** (with **Facing**), or, for a breakable, tick **Broken**.
- **Add an object where I aim** adds one by name: a layout object or a breakable of the game's (with the **Stage**
  that holds it, such as 364 for Cenobia's ruins) or of your mod's asset group (**Group**); **Broken** places a
  breakable broken.
- **Preview in the world** makes the changes now (under the workbench's own name) until you press it again;
  **Delete** takes one off the list.

They are saved under `objects` in `data/placement.json`, one entry a change, and your mod makes them with
`placed.apply(place.objects)`.

**World arena sets** puts an arena of your mod's into the open world over several map chips
([A piece of the world's ground](tutorials/terrain-chip.md)): type its **Name**, asset **Group** and layout
**Object**, **Set it where I aim**, then move it, turn it (**Facing**) and choose whether it adds to the game's
ground or replaces it. **Preview in the world** places the sets under the workbench's own name; they stand from the
next time their chips stream in. They are saved under `terrain` in `data/placement.json`, and your mod places them
with `for _, t in ipairs(place.terrain) do terrain.place(t) end`.

The trigger zone starts nothing by itself: `colossus.on_trigger` tells your mod, and your mod starts its fight, its
intro and anything else (a fight from the title's Custom Colossi list needs no trigger). `colossus.trigger(name)` with
no zone stops watching it.

## Cutscene camera: make a cut

The **Cutscene camera** tab makes the camera moves of your cutscenes by flying the camera, not by typing numbers. A
cut is a camera path: keys, each a place the camera stands, a thing it looks at, a field of view and a time.

<figure id="cut-keys" class="aom-shot" markdown style="--ratio: 1288 / 778; --pin1: 43.3% 0.9% auto auto; --key1: #3cdc5a; --pin2: 6.4% auto auto 12.0%; --key2: #ff9628; --pin3: 92.8% auto auto 32.6%; --key3: #40ffff; --pin4: 29.8% auto auto 70.7%; --key4: #ff40ff">

![Dormin crouches on a grassy cliff top. Four small white cameras stand in a half circle in front of him, the last one high on the left. A cyan curve joins them, and a thin line runs from each camera to his chest.](assets/media/docs/learn/cutscene-keys.webp)
<svg viewBox="0 0 1288 778" aria-hidden="true">
<g><path d="M1239 337L1229 454"/><circle cx="1229" cy="454"/></g>
<g><path d="M182 50L73 118"/><circle cx="73" cy="118"/></g>
<g><path d="M462 722L504 633"/><circle cx="504" cy="633"/></g>
<g><path d="M952 232L910 403"/><circle cx="910" cy="403"/></g>
</svg>

- First key
- Last key
- Path
- Look line

<figcaption markdown>

A cut with four keys round Dormin, each drawn as a small white camera; a selected key is yellow. The cyan curve is the
path the camera takes, and the thin line from each key ends at what that key looks at.

</figcaption>
</figure>

1. Pick the mod and give the cut a **Name** (letters, digits, `_` and `-`).
2. Set **Length**. Drag **Time** to where the key goes.
3. Fly the free camera and frame the shot. Choose what the key **Looks at**: a point ahead of the camera, a node of
   the colossus (its head is 12 on Dormin's rig), the spot on the body under the camera's centre, or the ground there.
   **Stands on the colossus** makes the camera move with the body.
4. Press **Drop a key**. The key shows as a mark under the time slider and as a small camera in the world, with the path
   between keys.
5. Drag **Time** (or press **Play**) to watch the free camera move along the cut. Click a key in the list to go to it;
   **Retake** takes it again from the free camera; **Delete** removes it; edit its time, field of view and its **Ease
   to the next** key below the list.
6. **Hold the colossus** pauses its brain and holds its pose, so keys on its body stay still while you work.
   **Show the bars while editing** puts the game's black bars up to frame the shot.
7. **Save and preview through cutscene.play** saves `data/cutscenes/<name>.json` and plays it as your mod will: the
   bars come in, the player is held, Start skips. The tab shows the time and which keys the camera has reached.

A starter mod comes with an `intro` cut and plays `data/cutscenes/intro.json` when the player walks into the trigger
zone, and `death.json`, if you make one, while the colossus collapses. Play a cut from your own mod:

```lua
local intro = cutscene.load("intro", { colossus = h })   -- keys on the body need the colossus
intro[#intro + 1] = { text = "The Stone Fox", time = 3 } -- add your own steps after the camera
cutscene.play(intro)
```

The field of view shows in the preview, not while scrubbing with the free camera.

## From Lua

```lua
local h = workbench.spawn { group = "my_colossus", scale = 3 }   -- colossus.spawn's spec, beside the player
workbench.on_reloaded(function(h) setUp(h) end)                    -- brain, weak points, foot IK again
workbench.reload(h)                                                -- workbench.reload_state() follows it
workbench.time { scale = 0.5 }
workbench.toggles { no_damage = true, infinite_grip = true }
workbench.grab(h, { group = 12, tri = 0 })                         -- workbench.grab_result() when it ends
workbench.climb_check(h)                                           -- groups/<group>/climb_check.json
workbench.place("colossus", { x = 110, z = -230, yaw = 180 })      -- or no table: from the view
workbench.placement { paths = { patrol = { points = { { 90, -250 }, { 130, -250 }, { 130, -210 } } } } }
workbench.placement { objects = { { id = "F4_SUB_COMMON_LAYOUT_INNER_COMMON#25", hide = true } } }
workbench.placement_save()                                         -- data/placement.json
workbench.director { name = "intro", length = 6, colossus = h }
workbench.camera { x = 60, y = 40, z = -280, yaw = 45, pitch = -10 }
workbench.director_key { t = 0 }                                   -- from the free camera
workbench.director_key { t = 3, at = { 140, 30, -250 }, look = { node = 12 } }
workbench.director_save()                                          -- data/cutscenes/intro.json
```

Every call but `toggles` and `brain_pause` raises outside developer mode; those two read false there, so a brain can
ask them in play. The full list is in the reference: [workbench](reference/api/colossus.md).
