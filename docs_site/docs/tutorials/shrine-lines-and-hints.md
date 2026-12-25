# Dormin's lines and hints

After a colossus falls, the game wakes Wander in the shrine and plays a short scene in which Dormin speaks of the next
foe. A mod colossus can have that scene with words of its own, and can give the player hints during its fight. Both
use the game's own captions, so they look, fade and sit on the screen as the game's do. The words are drawn in the game's font text: a line or hint the font cannot
draw in the language shown (a language with no text, a letter the font lacks) is left out rather than shown as the
game's own picture of another line.

## The lines in the shrine scene

The [death step](cutscenes.md) already takes the player back to the shrine with `shrine = true`. Give it `lines` and
the scene shows them in place of Dormin's own:

```lua
cutscene.play {
    name = "fox_death", skippable = false,
    { colossus = h, collapse = true },
    { wait = 2 },
    { death = h, shrine = true, lines = {
        { text = "Beyond the falls, a sleeper waits.", start = 0, time = 5 },
        { text = "Its tail is a road to its crown.", time = 4 },
        { text = "Strike where the stone breathes.", start = 11, time = 6, fade = 0.5 },
    } },
}
```

The scene, its camera and its sound stay the game's unless you change them (below). Times count from the moment the
scene shows its first line, so lines sit where the game's own did unless you move them:

| Field | What it does | Default |
|---|---|---|
| `text` | The words: one string for every language, or a table such as `{ en = "...", fr = "..." }` (the rest use `en`) | |
| `start` | Seconds after the scene's first line | half a second after the line before ends; the first, 0 |
| `time` | Seconds on the screen, the fades included | 5 |
| `fade`, `fade_in`, `fade_out` | Seconds of fade | 1, the shrine's own |
| `voice` | A WAV or OGG file in your mod's `sounds/`, started when the line starts | none |

A line that is only a string takes every default. Long lines wrap onto more rows above, as the game's subtitles do
when the **Subtitle Size** is large.

### The voice

The scene plays one stream under its cuts: Dormin's voice and the music with it. The step's `voice` changes it for
the whole scene: another stream by its name (`AdpcmSeq_<name>`, such as `voice = "HOME_BOSS_12_1"`), or `false` for
silence. Leave it out to keep the scene's own, so a scene with your words keeps Dormin's voice speaking his own.

The game has no voice for each line. A line's own `voice` is your mod's sound, started at the moment the line starts
(at the game's volume settings, up to 30 seconds, stopped if the scene ends first). When a line has one, the scene's
stream is muted unless the step's `voice` names another stream to play under them.

### The scene and its camera

Which scene plays is the one of the colossus the story is up to, or the row you give `shrine` (`shrine = 4`: the
scene after the fifth colossus). `scene = 4` plays that row's scene (its cuts, their cameras and its stream) while
Wander still wakes where `shrine` puts him. The scene lasts as long as its own cuts.

`scene_camera` lays your own camera over the scene's: a camera table with `keys`, as a [camera step](cutscenes.md)
takes it, or a cut saved by the workbench's cutscene director:

```lua
{ death = h, shrine = true, scene = 0, scene_camera = cutscene.load("shrine_orbit"), lines = { ... } }
```

The path starts when the shrine's stage has loaded and fades in, and ends with the scene (its last key holds until
then). Its points are world points or the player: every colossus is gone by then.

## Hints during the fight

The game shows a hint when the player has been fighting a colossus for a while. `shrine.hints` gives a mod colossus
hints of its own:

```lua
shrine.hints(h, {
    { text = "Climb the tail while it rests.", after = 30 },
    { text = "The crown glows when it roars.", after = 20, tries = 2 },
    { text = "Hold on when it shakes.", after = 45, every = 60 },
}, { name = "fox" })
colossus.fight_begin(h)
```

| Field | What it does | Default |
|---|---|---|
| `text` | The words, as for lines | |
| `after` | Seconds of fight before it first shows | 60 |
| `every` | Seconds between showings after that | 0: once |
| `times` | Showings in one try | 1, or no limit with `every` |
| `tries` | The try it starts on: 2 shows it from the player's second attempt | 1 |
| `time` | Seconds on the screen | 6 |

A hint's clock runs only while the colossus is in a fight (`colossus.fight_begin`), and stops while the game is paused
or a cutscene plays. Each `fight_begin` is a new try and starts the clock again; defeating the colossus starts the
count of tries again. When your mod spawns the colossus again for the next try, give the hints again with the same
`name`, and the count goes on. `shrine.tries(name)` reads it, and `shrine.tries(name, n)` sets it, for a mod that keeps
it in its [saved progress](world-map-progress.md).

## Keeping them in a file

`data/shrine/<name>.json` holds the lines, the voice and the hints together:

```json
{
  "lines": [
    { "text": { "en": "Beyond the falls, a sleeper waits." }, "start": 0, "time": 5 },
    { "text": "Its tail is a road to its crown.", "time": 4 }
  ],
  "hints": [
    { "text": "Climb the tail while it rests.", "after": 30 }
  ]
}
```

```lua
local words = shrine.load("fox")
shrine.hints(h, words.hints, { name = "fox" })
-- later, in the death step:
{ death = h, shrine = true, lines = words.lines, voice = words.voice }
```

### Conditions, as the game's own hints have them

Each of the game's hint rows has three conditions, which the game checks every frame on the colossus: while the
**enable** conditions do not hold, the hint's clock stops and clear is not looked at; once its time has come it shows on the first frame the
**show** conditions hold; once the **clear** conditions hold it is done. A hint takes them in the same three fields,
written as a [table brain's](table-brain.md) conditions: a list that must all hold, or `{ any = {...} }`. The
distance and time conditions read what the colossus's [table brain](table-brain.md) works out each frame, so give it
one (a single standing mode is enough); without a brain they read 0.

<figure id="hint-conditions" class="aom-shot aom-diagram" markdown style="--room: 0.5rem; --ratio: 1288 / 596; --phone: 948 / 596; --pin1: 16.44% 73.3% auto 1.9%; --key1: #3a9a50; --pin2: 34.61% 73.3% auto 1.9%; --key2: #3e8ec7; --pin3: 52.68% 73.3% auto 1.9%; --key3: #9a72c9; --pin4: 70.76% 73.3% auto 1.9%; --key4: #c9772b; --pin5: 88.93% 73.3% auto 1.9%; --key5: #d9534f">

<svg viewBox="0 -32 1288 596" preserveAspectRatio="xMaxYMin slice" role="img" aria-label="Five rows over time. While the enable bar is broken off, the clock line runs level instead of rising. It then rises past a dashed line, the time to wait. The next show bar starts the hint. A clear bar inside the break changes nothing; the clear bar at the end stops the clock.">
<path d="M390 66H1255" style="stroke-width: 2px"/><path d="M390 212H1255" style="stroke-width: 2px"/><path d="M390 282H1255" style="stroke-width: 2px"/><path d="M390 390H1255" style="stroke-width: 2px"/><path d="M390 498H1255" style="stroke-width: 2px"/><path d="M390 178H1255" style="stroke-width: 3px; stroke-dasharray: 10 8; stroke: var(--ink)"/><path d="M1116 30V524" style="stroke-width: 3px; stroke-dasharray: 4 8; stroke: var(--ink)"/>
<g><rect x="390" y="46" width="198" height="40" style="fill: var(--key); fill-opacity: 0.6; stroke-width: 2px"/><rect x="720" y="46" width="535" height="40" style="fill: var(--key); fill-opacity: 0.6; stroke-width: 2px"/></g>
<g><path d="M390 212L588 187L720 187L1116 136" style="stroke-width: 7px"/></g>
<g><rect x="456" y="262" width="66" height="40" style="fill: var(--key); fill-opacity: 0.6; stroke-width: 2px"/><rect x="878" y="262" width="106" height="40" style="fill: var(--key); fill-opacity: 0.6; stroke-width: 2px"/></g>
<g><rect x="878" y="370" width="198" height="40" style="fill: var(--key); fill-opacity: 0.6; stroke-width: 2px"/></g>
<g><rect x="621" y="478" width="66" height="40" style="fill: var(--key); fill-opacity: 0.6; stroke-width: 2px"/><rect x="1116" y="478" width="139" height="40" style="fill: var(--key); fill-opacity: 0.6; stroke-width: 2px"/></g>
</svg>
<svg viewBox="0 -32 1288 596" aria-hidden="true">
<g></g>
<g></g>
<g></g>
<g></g>
<g></g>
</svg>

- Enable holds
- The clock
- Show holds
- Hint on screen
- Clear holds

<figcaption markdown>

Time runs to the right. The clock stands still while **enable** fails. Once it passes `after`, the dashed line, the hint comes up on the first frame **show** holds. **Clear** ends the hint for good, but it is not looked at while enable fails.

</figcaption>
</figure>

```lua
shrine.hints(h, {
    { text = "Find a way up.", after = 20, every = 40,
        clear = { { "LessDistanceToPlayerWorldXZ", 20 } } },
    { text = "Its back is the way to the crown.", after = 15,
        enable = { { "LessDistanceToPlayerWorldXZ", 40 } },
        show = { any = { { "LessPlayerGrip", 50 }, { "Attacked" } } } },
}, { name = "fox", sequence = true })
```

With `sequence = true` they work as the game's do: one hint at a time, in order, the next starting its clock once the
one before is cleared. The hint reached is kept from one try to the next, and the first comes back when the colossus
is defeated.

`shrine.load` checks the file and raises with the line that is wrong.
