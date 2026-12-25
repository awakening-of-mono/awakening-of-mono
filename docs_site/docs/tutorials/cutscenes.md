# Cutscenes

A colossus fight in the game starts with the colossus shown to you, and ends with its fall, the black tendrils and
Wander's collapse. `cutscene.play` gives a mod fight the same moments. A cutscene runs in the game's own demo state:
the black bars come in, Wander is held still, the HUD fades, the pause menu is off, and Start skips it, as in the
game's cutscenes. Its steps run one after the other: camera moves, colossus motions, captions, sounds, music, fades
and the game's death scene.

`dormin_fight` plays three: an intro once Dormin stands, a roar when the first weak point is used up, and the death.

```lua
--8<-- "mods_examples/dormin_fight/main.lua:cutscenes"
```

!!! note "Early API"
    The `cutscene` calls are experimental: they may change in any release, and
    [API changes](../reference/api_changes.md) lists each break. `cutscene.play` works only from `on_tick`, an observer or a hook. One cutscene plays at a time, across all mods.

## Steps

A cutscene is a table: its list part is the steps, in order. Each step starts when the one before it ends. A step
with `parallel = true` lets the next one start at once, so a camera move can run under a motion and a caption.

| Step | Does | Lasts |
|---|---|---|
| `{ wait = 2 }` | nothing | 2 seconds |
| `{ camera = { at = P, look = P } }` | cuts the camera there | at once |
| `{ camera = { keys = { {t = 0, at = P, look = P}, ... }, ease = "inout" } }` | moves the camera along the keys, smoothly through each | its last key's `t` |
| `{ camera = "game", blend = 1.5 }` | back to the game camera, blending from where the scripted one is | `blend` |
| `{ camera = { lws = "NAME", colossus = h } }` | plays the game's camera animation `SCameraLwsAnimationParam_NAME`, placed on the colossus | until it ends, or `time` |
| `{ colossus = h, motion = "whistle", loop = false, blend = 8 }` | a motion, as `colossus.motion` takes it; also `move`, `place`, `collapse`, `look_at` | `time`, else at once |
| `{ player = { x, y, z, yaw } }` | places Wander there | at once |
| `{ player_ctrl = "NAME" }` | runs the game's player script `ScriptCtrlDef_NAME` | at once |
| `{ text = "Dormin, giant form", time = 4 }` | a caption centred near the bottom of the screen | `time` (3) |
| `{ sound = "roar.ogg" }`, `{ sound_se = "SeList_decide" }` | a sound of the mod's, or one of the game's | at once |
| `{ music = "M14B_01" }`, `{ music = false, time = 2 }` | a track starts, or the music fades out over `time` | `time`, else at once |
| `{ fade = "out", time = 1.5 }` | to black, or `"in"` back | `time` (1) |
| `{ ambient = { sky = "malus" } }` | changes the fog, light and sky, as `ambient.set` takes them; also a game area's set by name, or `false` for the game's own. The look stays after the cutscene | at once |
| `{ lightning = true }` | the storm's lightning once, as `weather.lightning` takes it | at once |
| `{ death = h }` | the game's death scene for that colossus (below) | until it ends |
| `{ call = function() ... end }` | your own code, once | at once |

<figure id="cutscene-steps" class="aom-shot aom-diagram" markdown style="--room: 0.7rem; --ratio: 1288 / 662; --phone: 948 / 662; --pin1: 24.75% 73.3% auto 1.9%; --key1: #3e8ec7; --pin2: 41.1% 73.3% auto 1.9%; --key2: #2a9d8f; --pin3: 57.36% 73.3% auto 1.9%; --key3: #c9772b; --pin4: 73.71% 73.3% auto 1.9%; --key4: #9a72c9; --pin5: 90.06% 73.3% auto 1.9%; --key5: #3a9a50">

<svg viewBox="0 -64 1288 662" preserveAspectRatio="xMaxYMin slice" role="img" aria-label="Five bars on a time line in seconds. The camera path runs from 0 to 7, with keys at 0, 3 and 7. Under it a wait runs from 0 to 3; at 3 the roar motion starts and the caption runs to 7; from 7 to 8.5 the camera goes back.">
<path d="M390 58V568" style="stroke-width: 2px; stroke-dasharray: 6 8"/><text x="390" y="42">0</text><path d="M684 58V568" style="stroke-width: 2px; stroke-dasharray: 6 8"/><text x="684" y="42">3</text><path d="M1076 58V568" style="stroke-width: 2px; stroke-dasharray: 6 8"/><text x="1076" y="42">7</text><path d="M1223 58V568" style="stroke-width: 2px; stroke-dasharray: 6 8"/><text x="1223" y="42">8.5</text>
<g><rect x="390" y="78" width="686" height="44" style="fill: var(--key); fill-opacity: 0.6; stroke-width: 2px"/><path d="M390 78V122" style="stroke-width: 7px; stroke: var(--ink)"/><path d="M684 78V122" style="stroke-width: 7px; stroke: var(--ink)"/><path d="M1076 78V122" style="stroke-width: 7px; stroke: var(--ink)"/></g>
<g><rect x="390" y="186" width="294" height="44" style="fill: var(--key); fill-opacity: 0.6; stroke-width: 2px"/></g>
<g><rect x="684" y="294" width="443" height="44" style="fill: var(--key); fill-opacity: 0.15; stroke-width: 2px; stroke-dasharray: 10 8"/><rect x="684" y="294" width="8" height="44" style="fill: var(--key); fill-opacity: 1; stroke-width: 2px"/></g>
<g><rect x="684" y="402" width="392" height="44" style="fill: var(--key); fill-opacity: 0.6; stroke-width: 2px"/></g>
<g><rect x="1076" y="510" width="147" height="44" style="fill: var(--key); fill-opacity: 0.6; stroke-width: 2px"/></g>
</svg>
<svg viewBox="0 -64 1288 662" aria-hidden="true">
<g></g>
<g></g>
<g></g>
<g></g>
<g></g>
</svg>

- Camera path
- Wait
- Roar motion
- Caption
- Back to game camera

<figcaption markdown>

`dormin_intro`, in seconds. The camera path and the roar are `parallel`, so the step after each starts with it; the others hold back the next until they end. Upright marks are the path's keys. The motion step is over at once, and the roar plays on to about 7.5.

</figcaption>
</figure>

## Where the camera stands and looks

`at` and `look` name places, and the camera follows them every frame, so a camera on a walking colossus moves
with it:

| Place | Is |
|---|---|
| `{ 110, 20, -230 }` | a point in the world |
| `{ colossus = h, node = 12, offset = { 0, 2, 0 } }` | a skeleton node (12 is Dormin's head) plus an offset |
| `{ colossus = h, at = { 3, 3, 14 } }` | a point in the body's own frame, turned with it and scaled with it |
| `"player"`, `{ player = true, offset = { 0, 3, -6 } }` | Wander, plus an offset |
| `"camera"` | the game camera as the step starts: as `at` its eye, as `look` a point ahead of it |

A path that starts at `"camera"` for both leaves the game camera with no cut. `ease` shapes the whole path:
`"inout"` (the default) starts and ends slowly, `"linear"` keeps one pace, `"in"` and `"out"` ease one end. A key's
own `ease` shapes the move from it to the next key instead; a path whose keys have one keeps one pace as a whole
unless its `ease` says otherwise.

## Making the camera moves in the game

Typing camera places means running the fight to see each one. The workbench's **Cutscene camera** tab (developer
mode, F12; [the workbench](../workbench.md#cutscene-camera-make-a-cut)) lets you fly the camera to each shot, drop
[keys](../workbench.md#cut-keys), scrub them and play the result. It saves the cut as `data/cutscenes/<name>.json` in your mod, and
`cutscene.load` turns that file into the table `cutscene.play` takes:

```lua
local intro = cutscene.load("intro", { colossus = h })   -- a key on the body follows colossus h
intro[#intro + 1] = { text = "The Stone Fox", time = 3 }
intro.on_end = function(skipped) start_fight() end
cutscene.play(intro)
```

The loaded table holds one camera step over the cut's length, with the cut's bars and blend back; everything else in
this page can be added to it. The file is plain JSON, so it can also be written by hand:

```json
{
  "name": "intro", "length": 6, "ease": "inout", "letterbox": true, "end_blend": 1,
  "keys": [
    {"t": 0, "at": [60, 40, -280], "look": {"node": 12, "offset": [0, 0, 0]}, "fov": 45},
    {"t": 3, "at": {"local": [0, 20, -25]}, "look": {"node": 0}, "ease": "linear"},
    {"t": 6, "at": [140, 30, -250], "look": [110, 20, -230], "fov": 35}
  ]
}
```

`[x, y, z]` is a point in the world, `{"node": n, "offset": [...]}` a node of the colossus, `{"local": [...]}` a
point in the colossus's own frame and `"player"` Wander. Points on the colossus need `{ colossus = h }` when loading.

## The mode

| Field | Default | |
|---|---|---|
| `letterbox` | true | the game's demo bars, in and out over `bar_time` (2 seconds, the game's) |
| `hold_player` | true | Wander stands still and the pad does not reach him, as in the game's cutscenes |
| `hud` | false | true keeps the HUD up |
| `skippable` | true | Start skips it |
| `end_blend` | 0 | seconds of blend back to the game camera at the end |
| `on_skip`, `on_end` | | your functions; `on_end(skipped)` runs once it is over |

Turn `hold_player` off for a beat in the middle of a fight. The roar in `dormin_fight` does, because the player
is usually on the body when a weak point gives out.

## Skipping

Start skips as it does in the game: the game pauses and fades to black in 0.4 seconds. Every step not yet finished
then puts its end state in place: a placement, a motion, the music. `on_skip` runs, the camera goes back to the
game's, and the picture fades in. `cutscene.skip()` does the same from your code. A cutscene that has reached its
`death` step cannot be skipped, as the game's own death scene cannot.

## The death scene

`{ death = h }` runs the part of the game's colossus death that does not depend on one colossus's own data:

1. The hold and the bars go: as in the game, you can move while the tendrils come.
2. The tendrils rise from the body and reach for Wander.
3. The death music (`P_DOWN`) plays and the HUD shows.
4. Wander collapses, with his own motions.
5. The music stops and the HUD fades.

The fall before it is yours: `collapse = true` on a colossus step, or a motion of your own, with a camera on it.
Fade out after it and end the fight there: `colossus.fight_end`, `colossus.restore_player`, `colossus.despawn`.

Set `tendrils = false` or `collapse = false` to leave those parts of the scene out. The colossus's own death camera
belongs to each original colossus: put a camera step of yours before the death step.

Three more parts of the game's ending are yours to ask for:

```lua
{ death = h, blood = true, reward = true, shrine = true }
```

- `blood = true`: the black blood spreading from the wound, as the game starts it. It draws only on the parts of a
  model made for it (the original colossi's death masks); Dormin's model has none, so on Dormin nothing shows.
- `reward = true`: Wander's max health and max grip grow, by what the game gives for the colossus the story is up to
  (`reward = { hp = 4, grip = 8 }` names the amounts). It stays: a save made afterwards keeps it, and that save is
  marked as made with mods. No story progress is set. There is none in a Time Attack.
- `shrine = true`: after Wander's collapse every colossus is despawned and Wander wakes in the shrine, through the
  game's own return: the save prompt, the shrine scene of the colossus the story is up to (`shrine = n` picks row n
  of the game's colossus table instead), then control. The story is left where it was. The step ends with the player in control at the shrine, so end the cutscene there: no fade after
  it, no `fight_end` or `despawn`. There is none in a Time Attack.

Without `shrine`, return the player your own way as above.
