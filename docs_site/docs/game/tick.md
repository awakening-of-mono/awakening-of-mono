# One frame

The game's main loop is in `main` <a class="aom-src" href="aom-src:src/main.cpp#main" title="The source on GitHub" aria-label="Source"></a>.
Each time round it reads the window's events, then runs one or more **passes**. A pass is one tick of the game:
everything the console did in one video field.

## A pass

```mermaid
flowchart TD
    E([Window events]) --> D{"Passes due?<br/>displayPacedFieldsDue"}
    D -- "0" --> R(["presentAgain:<br/>draw the last tick again"])
    D -- "1 to 4" --> P[padRead]
    P --> FB[frameBegin]
    FB --> GT[gamecoreTick]
    GT --> MT["modsTick<br/>(Lua on_tick)"]
    MT --> FE[frameEnd]
    FE --> SW[dlSwap]
    SW --> M{More passes due?}
    M -- yes --> P
    M -- no --> E
    R --> E
```

| Step | What it does |
|---|---|
| `padRead` | Reads the controllers for this tick. |
| `frameBegin` <a class="aom-src" href="aom-src:src/runtime.h#frameBegin" title="The source on GitHub" aria-label="Source"></a> | Starts the host frame: the renderer's views and the debug and mod windows. On the console this work has no equivalent. |
| `gamecoreTick` <a class="aom-src" href="aom-src:src/runtime.h#gamecoreTick" title="The source on GitHub" aria-label="Source"></a> | The console's main loop body: runs the game for one tick (below). |
| `modsTick` <a class="aom-src" href="aom-src:src/kernel/platform/mod_lua_backend.cpp#modsTick" title="The source on GitHub" aria-label="Source"></a> | Runs each enabled mod's `on_tick`, after the game's own tick. |
| `frameEnd` <a class="aom-src" href="aom-src:src/runtime.h#frameEnd" title="The source on GitHub" aria-label="Source"></a> | Closes the host frame. |
| `dlSwap` | Sends the frame to the GPU (see [Drawing a frame](rendering.md)). |

## Inside gamecoreTick

`gamecoreTick` follows the console's main loop in order:

```mermaid
flowchart LR
    A["iStart<br/>frame clock, pad history"] --> B["sndSepTickProc<br/>sound"]
    B --> C["runSubThreadTask<br/>execScript"]
    C --> S["adpcmSchedulerTask<br/>music, ambience, streams"]
    S --> D["iScheduler tasks<br/>sheet servicer"]
    D --> E[doit_letter_manager]
    E --> F["garbage collector<br/>if time is left"]
    F --> G["iFinish<br/>frame counters"]
```

- `iStart` <a class="aom-src" href="aom-src:src/kernel/thread/gp_frame.h#iStart" title="The source on GitHub" aria-label="Source"></a>
  calls the frame-start hook the game installed.
- `execScript` <a class="aom-src" href="aom-src:src/manager/nico/exec_script.h#execScript" title="The source on GitHub" aria-label="Source"></a>
  walks the 16 groups of script objects (`execScriptGroupThreads`) and runs each object's thread. A thread is a
  fiber here: it runs until it yields, then the walk moves on to the next object.
- `adpcmSchedulerTask` <a class="aom-src" href="aom-src:src/manager/audio/adpcm_channel_control.h#adpcmSchedulerTask" title="The source on GitHub" aria-label="Source"></a>
  runs the music and ambience and moves the sound streams along (see [Sound and music](sound.md)). `adpcmMgrInit`
  stores it in a KERNEL cell, `schedAdpcmFunc`, and the loop calls it from there right after `execScript`.
- The iScheduler task table holds up to three tasks; in this game only the sheet servicer (file loading) is
  registered there.
- The heap's garbage collector runs last, only when the frame still has time left, and `iFinish` closes the frame.

## Fixed-step simulation, smooth display

The game always advances in whole fields: 1/50 s or 1/59.94 s, as on the console. With the frame rate set to
*Match Screen* or *Unlimited*, `displayPacedFieldsDue` <a class="aom-src" href="aom-src:src/runtime.h#displayPacedFieldsDue" title="The source on GitHub" aria-label="Source"></a>
counts how many fields have passed since the last pass, from a clock that runs at the console's field rate:

- **none**: the display is faster than the game. `presentAgain` draws the last tick again, with the camera, the objects
  and characters, cloth, shadows and particles blended between the last two ticks, so motion looks smooth at high
  refresh rates. A tick's own first picture is blended the same way, so the screen runs up to one tick behind the game.
- **one or more**: each field gets its own pass, back to back; only the last one is shown. At most 4 run in one
  display frame. Past that the extra fields are dropped and the game slows down instead of falling further behind.

<figure id="fixed-step" class="aom-shot aom-diagram" markdown style="--room: 0.8rem; --ratio: 1288 / 540; --phone: 1288 / 400; --pin1: 80.74% 74.8% auto 2.4%; --key1: #3a9a50; --pin2: 80.74% 50.7% auto 26.5%; --key2: #3e8ec7; --pin3: 80.74% 26.5% auto 50.7%; --key3: #d9534f; --pin4: 80.74% 2.4% auto 74.8%; --key4: #c9772b">

<svg viewBox="0 -20 1288 540" preserveAspectRatio="xMidYMin slice" role="img" aria-label="A time line. Squares above it are game ticks, one at each even step of time. Bars on it are pictures, two or three for each tick, each filled a different way up. After a long gap with no picture, three ticks stand on top of each other over the next picture.">
<path d="M60 60V336" style="stroke-width: 2px; stroke: rgba(var(--aom-ink), 0.35)"/><path d="M188 60V336" style="stroke-width: 2px; stroke: rgba(var(--aom-ink), 0.35)"/><path d="M316 60V336" style="stroke-width: 2px; stroke: rgba(var(--aom-ink), 0.35)"/><path d="M444 60V336" style="stroke-width: 2px; stroke: rgba(var(--aom-ink), 0.35)"/><path d="M572 60V336" style="stroke-width: 2px; stroke: rgba(var(--aom-ink), 0.35)"/><path d="M700 60V336" style="stroke-width: 2px; stroke: rgba(var(--aom-ink), 0.35)"/><path d="M828 60V336" style="stroke-width: 2px; stroke: rgba(var(--aom-ink), 0.35)"/><path d="M956 60V336" style="stroke-width: 2px; stroke: rgba(var(--aom-ink), 0.35)"/><path d="M1084 60V336" style="stroke-width: 2px; stroke: rgba(var(--aom-ink), 0.35)"/><path d="M1212 60V336" style="stroke-width: 2px; stroke: rgba(var(--aom-ink), 0.35)"/><path d="M30 336H1263" style="stroke-width: 3px"/>
<g><rect x="45" y="110" width="30" height="30" style="fill: var(--key); stroke: none"/><rect x="205" y="110" width="30" height="30" style="fill: var(--key); stroke: none"/><rect x="312" y="110" width="30" height="30" style="fill: var(--key); stroke: none"/><rect x="472" y="110" width="30" height="30" style="fill: var(--key); stroke: none"/><rect x="578" y="110" width="30" height="30" style="fill: var(--key); stroke: none"/><rect x="1107" y="110" width="30" height="30" style="fill: var(--key); stroke: none"/><rect x="1214" y="110" width="30" height="30" style="fill: var(--key); stroke: none"/></g>
<g><rect x="50" y="230" width="20" height="100" style="stroke-width: 2px"/><rect x="50" y="330" width="20" height="0" style="fill: var(--key); stroke: none"/><rect x="103" y="230" width="20" height="100" style="stroke-width: 2px"/><rect x="103" y="288" width="20" height="42" style="fill: var(--key); stroke: none"/><rect x="157" y="230" width="20" height="100" style="stroke-width: 2px"/><rect x="157" y="247" width="20" height="83" style="fill: var(--key); stroke: none"/><rect x="210" y="230" width="20" height="100" style="stroke-width: 2px"/><rect x="210" y="305" width="20" height="25" style="fill: var(--key); stroke: none"/><rect x="263" y="230" width="20" height="100" style="stroke-width: 2px"/><rect x="263" y="263" width="20" height="67" style="fill: var(--key); stroke: none"/><rect x="317" y="230" width="20" height="100" style="stroke-width: 2px"/><rect x="317" y="322" width="20" height="8" style="fill: var(--key); stroke: none"/><rect x="370" y="230" width="20" height="100" style="stroke-width: 2px"/><rect x="370" y="280" width="20" height="50" style="fill: var(--key); stroke: none"/><rect x="423" y="230" width="20" height="100" style="stroke-width: 2px"/><rect x="423" y="238" width="20" height="92" style="fill: var(--key); stroke: none"/><rect x="477" y="230" width="20" height="100" style="stroke-width: 2px"/><rect x="477" y="297" width="20" height="33" style="fill: var(--key); stroke: none"/><rect x="530" y="230" width="20" height="100" style="stroke-width: 2px"/><rect x="530" y="255" width="20" height="75" style="fill: var(--key); stroke: none"/><rect x="583" y="230" width="20" height="100" style="stroke-width: 2px"/><rect x="583" y="313" width="20" height="17" style="fill: var(--key); stroke: none"/><rect x="1006" y="230" width="20" height="100" style="stroke-width: 2px"/><rect x="1006" y="283" width="20" height="47" style="fill: var(--key); stroke: none"/><rect x="1059" y="230" width="20" height="100" style="stroke-width: 2px"/><rect x="1059" y="242" width="20" height="88" style="fill: var(--key); stroke: none"/><rect x="1112" y="230" width="20" height="100" style="stroke-width: 2px"/><rect x="1112" y="300" width="20" height="30" style="fill: var(--key); stroke: none"/><rect x="1166" y="230" width="20" height="100" style="stroke-width: 2px"/><rect x="1166" y="258" width="20" height="72" style="fill: var(--key); stroke: none"/><rect x="1219" y="230" width="20" height="100" style="stroke-width: 2px"/><rect x="1219" y="317" width="20" height="13" style="fill: var(--key); stroke: none"/></g>
<g><path d="M611 280H998" style="stroke-width: 10px"/></g>
<g><rect x="1001" y="110" width="30" height="30" style="fill: var(--key); stroke: none"/><rect x="1001" y="74" width="30" height="30" style="fill: var(--key); stroke: none"/><rect x="1001" y="38" width="30" height="30" style="fill: var(--key); stroke: none"/></g>
</svg>
<svg viewBox="0 -20 1288 540" aria-hidden="true">
<g><path d="M178 410L220 140"/><circle cx="220" cy="140"/></g>
<g><path d="M488 410L487 324"/><circle cx="487" cy="324"/></g>
<g><path d="M800 410L805 280"/><circle cx="805" cy="280"/></g>
<g><path d="M1110 410L1016 140"/><circle cx="1016" cy="140"/></g>
</svg>

- Game tick, 60 a second
- Picture, 144 a second
- A slow picture
- Ticks caught up

<figcaption markdown>

Time runs to the right; each thin line is where a tick falls due. A picture's filled part is how far it stands from the tick before last to the last one. After a slow picture the game runs every tick that has come due, four at most, and shows only the last.

</figcaption>
</figure>

With a limit of 30 or 60, or when pacing is off, the loop runs exactly one pass per display frame.

!!! tip "For mods"
    `on_tick` runs once per pass, so once per game tick, whatever the display rate. A mod that counts ticks counts
    game time.
