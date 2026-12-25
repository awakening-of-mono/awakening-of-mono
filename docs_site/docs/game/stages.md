# Stages

The world is a grid of **areas**. Each area names the **stages** it needs: segments of game data that load from
the disc. The game keeps the stages around the camera loaded and drops the ones
it has moved away from, so the land streams in without a loading screen.

The grid is 10 by 10 squares of 600 units, named by a letter for the column and a digit for the row; the shrine is F4.

<figure id="world-grid" class="aom-shot" markdown style="--map: 0.75; --ratio: 1288 / 806; --pin1: 59.6% auto auto 75.3%; --key1: #3cdc5a; --pin2: 79.4% auto auto 75.3%; --key2: #ffa028; --pin3: 18.6% auto auto 75.3%; --key3: #3a6ea8; --pin4: 39.7% auto auto 75.3%; --key4: #ff3232">

![The game's own map of the world, cut into ten columns, A to J from left to right, and ten rows, 0 to 9 from top to bottom. The squares with land lie together in the middle, from B to H and from 0 to 8. The placeholder squares stand around them, most in columns H and I. The outer edge, all of row 9 among it, has no ground. The shrine is in F4, near the middle.](../assets/media/docs/learn/world-grid.webp)
<svg viewBox="0 0 1288 806" aria-hidden="true">
<defs><pattern id="world-grid-stripes" width="20" height="20" patternUnits="userSpaceOnUse" patternTransform="rotate(45)"><rect width="9" height="20" style="fill: #ffa028; stroke: none"/></pattern></defs>
<g><rect x="494" y="64" width="82" height="69.7" style="fill: var(--key); fill-opacity: 0.12; stroke: none"/><rect x="236" y="137.7" width="426" height="69.7" style="fill: var(--key); fill-opacity: 0.12; stroke: none"/><rect x="236" y="211.4" width="426" height="69.7" style="fill: var(--key); fill-opacity: 0.12; stroke: none"/><rect x="150" y="285.1" width="512" height="69.7" style="fill: var(--key); fill-opacity: 0.12; stroke: none"/><rect x="150" y="358.8" width="598" height="69.7" style="fill: var(--key); fill-opacity: 0.12; stroke: none"/><rect x="150" y="432.5" width="512" height="69.7" style="fill: var(--key); fill-opacity: 0.12; stroke: none"/><rect x="236" y="506.2" width="512" height="69.7" style="fill: var(--key); fill-opacity: 0.12; stroke: none"/><rect x="322" y="579.9" width="426" height="69.7" style="fill: var(--key); fill-opacity: 0.12; stroke: none"/><rect x="322" y="653.6" width="426" height="69.7" style="fill: var(--key); fill-opacity: 0.12; stroke: none"/><path d="M970 480 L707 541.05"/><circle cx="707" cy="541.05"/></g>
<g><rect x="64" y="64" width="82" height="69.7" style="fill: url(#world-grid-stripes); stroke: none"/><rect x="666" y="137.7" width="168" height="69.7" style="fill: url(#world-grid-stripes); stroke: none"/><rect x="666" y="211.4" width="168" height="69.7" style="fill: url(#world-grid-stripes); stroke: none"/><rect x="666" y="285.1" width="168" height="69.7" style="fill: url(#world-grid-stripes); stroke: none"/><rect x="64" y="358.8" width="82" height="69.7" style="fill: url(#world-grid-stripes); stroke: none"/><rect x="752" y="358.8" width="168" height="69.7" style="fill: url(#world-grid-stripes); stroke: none"/><rect x="64" y="432.5" width="82" height="69.7" style="fill: url(#world-grid-stripes); stroke: none"/><rect x="666" y="432.5" width="168" height="69.7" style="fill: url(#world-grid-stripes); stroke: none"/><rect x="150" y="506.2" width="82" height="69.7" style="fill: url(#world-grid-stripes); stroke: none"/><rect x="752" y="506.2" width="82" height="69.7" style="fill: url(#world-grid-stripes); stroke: none"/><rect x="236" y="579.9" width="82" height="69.7" style="fill: url(#world-grid-stripes); stroke: none"/><rect x="752" y="579.9" width="168" height="69.7" style="fill: url(#world-grid-stripes); stroke: none"/><rect x="236" y="653.6" width="82" height="69.7" style="fill: url(#world-grid-stripes); stroke: none"/><rect x="752" y="653.6" width="82" height="69.7" style="fill: url(#world-grid-stripes); stroke: none"/><path d="M970 640 L793 614.75"/><circle cx="793" cy="614.75"/></g>
<g><rect x="150" y="64" width="340" height="69.7" style="fill: #10243c; fill-opacity: 0.66; stroke: none"/><rect x="580" y="64" width="340" height="69.7" style="fill: #10243c; fill-opacity: 0.66; stroke: none"/><rect x="64" y="137.7" width="168" height="69.7" style="fill: #10243c; fill-opacity: 0.66; stroke: none"/><rect x="838" y="137.7" width="82" height="69.7" style="fill: #10243c; fill-opacity: 0.66; stroke: none"/><rect x="64" y="211.4" width="168" height="69.7" style="fill: #10243c; fill-opacity: 0.66; stroke: none"/><rect x="838" y="211.4" width="82" height="69.7" style="fill: #10243c; fill-opacity: 0.66; stroke: none"/><rect x="64" y="285.1" width="82" height="69.7" style="fill: #10243c; fill-opacity: 0.66; stroke: none"/><rect x="838" y="285.1" width="82" height="69.7" style="fill: #10243c; fill-opacity: 0.66; stroke: none"/><rect x="838" y="432.5" width="82" height="69.7" style="fill: #10243c; fill-opacity: 0.66; stroke: none"/><rect x="64" y="506.2" width="82" height="69.7" style="fill: #10243c; fill-opacity: 0.66; stroke: none"/><rect x="838" y="506.2" width="82" height="69.7" style="fill: #10243c; fill-opacity: 0.66; stroke: none"/><rect x="64" y="579.9" width="168" height="69.7" style="fill: #10243c; fill-opacity: 0.66; stroke: none"/><rect x="64" y="653.6" width="168" height="69.7" style="fill: #10243c; fill-opacity: 0.66; stroke: none"/><rect x="838" y="653.6" width="82" height="69.7" style="fill: #10243c; fill-opacity: 0.66; stroke: none"/><rect x="64" y="727.3" width="856" height="69.7" style="fill: #10243c; fill-opacity: 0.66; stroke: none"/><path d="M970 150 L879 246.25"/><circle cx="879" cy="246.25"/></g>
<g><rect x="494" y="358.8" width="82" height="69.7"/><path d="M970 320 L576 393.65"/><circle cx="576" cy="393.65"/></g>
<text x="105" y="46" style="fill: #f2f2f2; stroke: none; text-anchor: middle; font-size: 50px; font-weight: 700">A</text>
<text x="191" y="46" style="fill: #f2f2f2; stroke: none; text-anchor: middle; font-size: 50px; font-weight: 700">B</text>
<text x="277" y="46" style="fill: #f2f2f2; stroke: none; text-anchor: middle; font-size: 50px; font-weight: 700">C</text>
<text x="363" y="46" style="fill: #f2f2f2; stroke: none; text-anchor: middle; font-size: 50px; font-weight: 700">D</text>
<text x="449" y="46" style="fill: #f2f2f2; stroke: none; text-anchor: middle; font-size: 50px; font-weight: 700">E</text>
<text x="535" y="46" style="fill: #f2f2f2; stroke: none; text-anchor: middle; font-size: 50px; font-weight: 700">F</text>
<text x="621" y="46" style="fill: #f2f2f2; stroke: none; text-anchor: middle; font-size: 50px; font-weight: 700">G</text>
<text x="707" y="46" style="fill: #f2f2f2; stroke: none; text-anchor: middle; font-size: 50px; font-weight: 700">H</text>
<text x="793" y="46" style="fill: #f2f2f2; stroke: none; text-anchor: middle; font-size: 50px; font-weight: 700">I</text>
<text x="879" y="46" style="fill: #f2f2f2; stroke: none; text-anchor: middle; font-size: 50px; font-weight: 700">J</text>
<text x="32" y="113.8" style="fill: #f2f2f2; stroke: none; text-anchor: middle; font-size: 50px; font-weight: 700">0</text>
<text x="32" y="187.6" style="fill: #f2f2f2; stroke: none; text-anchor: middle; font-size: 50px; font-weight: 700">1</text>
<text x="32" y="261.2" style="fill: #f2f2f2; stroke: none; text-anchor: middle; font-size: 50px; font-weight: 700">2</text>
<text x="32" y="334.9" style="fill: #f2f2f2; stroke: none; text-anchor: middle; font-size: 50px; font-weight: 700">3</text>
<text x="32" y="408.7" style="fill: #f2f2f2; stroke: none; text-anchor: middle; font-size: 50px; font-weight: 700">4</text>
<text x="32" y="482.4" style="fill: #f2f2f2; stroke: none; text-anchor: middle; font-size: 50px; font-weight: 700">5</text>
<text x="32" y="556" style="fill: #f2f2f2; stroke: none; text-anchor: middle; font-size: 50px; font-weight: 700">6</text>
<text x="32" y="629.8" style="fill: #f2f2f2; stroke: none; text-anchor: middle; font-size: 50px; font-weight: 700">7</text>
<text x="32" y="703.5" style="fill: #f2f2f2; stroke: none; text-anchor: middle; font-size: 50px; font-weight: 700">8</text>
<text x="32" y="777.1" style="fill: #f2f2f2; stroke: none; text-anchor: middle; font-size: 50px; font-weight: 700">9</text>
</svg>

- Land: 46
- Placeholder: 20
- No ground: 34
- The shrine, F4

<figcaption markdown>

The world's 100 squares on the game's own map, which prints the same letters and numbers and is shown brighter here.
Plain squares hold land. Striped ones are placeholders: they are on the disc, but hold no ground. Dark ones have none.

</figcaption>
</figure>

## The stage manager

`CreateStageManager` <a class="aom-src" href="aom-src:src/gamecore/stage/stage_manager_lifecycle.h#CreateStageManager" title="The source on GitHub" aria-label="Source"></a>
sets up empty lists and starts the streaming thread, `stageSegmentStreamTask`. The game flow then picks a world with
`SetupStageManager`, which calls `stageLoadCoroutine`: it unloads whatever was loaded, finds the new world's grid and
area table, and tells the streaming thread it can start.

## Streaming around the camera

Each tick `stageSegmentStreamTask` <a class="aom-src" href="aom-src:src/gamecore/stage/segment_stream_task.h#stageSegmentStreamTask" title="The source on GitHub" aria-label="Source"></a>
builds two lists from the camera's position. They hold **squares**, not whole areas: the world's data cuts each
600-unit area into 4 by 4 squares of 150 units, each with stages of its own (`getSegmentIndexFromCoords`
<a class="aom-src" href="aom-src:src/gamecore/stage/segment_variation_swap.h#getSegmentIndexFromCoords" title="The source on GitHub" aria-label="Source"></a>).

- The **near** list holds up to four squares: the one the camera is in, and the three beside the corner of it the
  camera is nearest to (`computeStageGridNeighbors`).
- The **far** list holds one square at most, the one the camera is in (`stageGridCoordClamp`). It keeps the old square
  until the camera is 20 units into the next one.

<figure class="aom-shot aom-diagram" markdown style="--ratio: 1288 / 764; --pin1: 21.3% 75.9% auto auto; --key1: #c9772b; --pin2: 21.3% auto auto 73.4%; --key2: #9a72c9; --pin3: 59.6% 75.9% auto auto; --key3: #3a9a50; --pin4: 40.4% 75.9% auto auto; --key4: #3e8ec7; --pin5: 45.2% auto auto 73.4%; --key5: #d9534f">

<svg viewBox="0 0 1288 764" role="img" aria-label="One area seen from above, 600 units wide, cut into 4 by 4 squares of 150 units. The camera is in one square, near its right and lower edges. The near list holds that square and the three it touches at that corner; the far list holds only the square the camera is in.">
<path d="M482 90V674M336 236H920M628 90V674M336 382H920M774 90V674M336 528H920"/>
<g><rect x="336" y="90" width="584" height="584"/></g>
<g><rect x="780" y="96" width="134" height="134"/></g>
<g><rect x="485" y="239" width="286" height="286" style="fill: var(--key); fill-opacity: 0.25"/></g>
<g><rect x="496" y="250" width="118" height="118"/></g>
</svg>
<svg viewBox="0 0 1288 764" aria-hidden="true">
<g><path d="M310 163L336 163"/><circle cx="336" cy="163"/></g>
<g><path d="M946 163L914 163"/><circle cx="914" cy="163"/></g>
<g><path d="M310 455L485 455"/><circle cx="485" cy="455"/></g>
<g><path d="M310 309L496 309"/><circle cx="496" cy="309"/></g>
<g><path d="M946 345L587 345"/><circle cx="587" cy="345"/></g>
</svg>

- Area: 600 units
- Square: 150 units
- Near list
- Far list
- Camera

<figcaption markdown>

One area from above. The near list takes the camera's square and the three beside its nearest corner; the far list only the square it is in.

</figcaption>
</figure>

It compares each list with the one from the last tick (`computeListDiffCallbacks`): a square that joined a list has
its stages loaded, a square that left it has them unloaded. Then it yields until the next tick.

```mermaid
flowchart TD
    T["stageSegmentStreamTask<br/>each tick"] --> N["near list<br/>computeStageGridNeighbors"]
    T --> F["far list<br/>stageGridCoordClamp"]
    N --> D1{computeListDiffCallbacks}
    F --> D2{computeListDiffCallbacks}
    D1 -- added --> LN["threadedDispatchCall<br/>initiateStageLoad, addStageSlotRefPacked"]
    D1 -- removed --> UN["setupEntityStageStreaming<br/>handleStageUnload, releaseStageSlotRefPacked"]
    D2 -- added --> LF["loadStageSegments1Slot<br/>addStageSlotRefByIndex"]
    D2 -- removed --> UF[unloadStageSegments1Slot]
```

The ground you see is streamed apart from the stages, by `cameraGridTrackingLoop` <a class="aom-src" href="aom-src:src/gamecore/camera/cameraman_doit.h#cameraGridTrackingLoop" title="The source on GitHub" aria-label="Source"></a>:
it loads and drops the [chips](glossary.md#chip) around the camera, squares of 100 units on a grid of their own, in two
levels of detail.

<figure id="chip-models" class="aom-panels" markdown style="--ratio: 960 / 960">

-   **Near the camera**

    ![A square of ground with a tall cliff at the back, seen from above. Its surface is made of many small triangles, with folds and ledges in the rock.](../assets/media/docs/learn/cliff-near.webp)

    1,375 triangles.

-   **Further away**

    ![The same cliff from the same place in fewer, larger triangles. The outline and the outer border are the same; the small folds are gone.](../assets/media/docs/learn/cliff-far.webp)

    649 triangles.

<figcaption markdown>

One chip as its two models: a cliff in square D6, 100 units across and 86 high. The outer edges keep almost all their
corners, so the two kinds fit side by side. Drawn in Blender from the game's own files, with the triangle edges added
and one plain colour in place of the textures.

</figcaption>
</figure>

With Terrain Distance and Terrain Detail at their lowest, as in the original, the four chips round the grid corner
nearest the camera stand in their detailed models, and the ring round them, out to 6 by 6 chips, in the others
(`gridCellMatchesTilePattern`
<a class="aom-src" href="aom-src:src/gamecore/stage/grid_tile_types.h#gridCellMatchesTilePattern" title="The source on GitHub" aria-label="Source"></a>). Beyond that the land is one coarse
model per area, 600 units across. Those come with the stage the far list loads: each quarter of an area has its own set
of them. The two settings widen the rings. Canyons and other closed regions have rules of their own.

<figure id="ground-rings" class="aom-shot" data-button="bottom left" markdown style="--ratio: 1288 / 888; --pin1: 8% 1.6% auto 78.5%; --key1: #ffffff; --pin2: 25% 1.6% auto 78.5%; --key2: #7dff95; --pin3: 57% 1.6% auto 78.5%; --key3: #7cc8ff; --pin4: 80% 1.6% auto 78.5%; --key4: #ffb469">

![A piece of the world from straight above, every triangle drawn. In the middle, a green square of small triangles; around it a blue square three times as wide, of larger ones, with cliffs and a stream; outside it, orange land of very large triangles as far as the picture goes.](../assets/media/docs/learn/ground-rings.webp)
<svg viewBox="0 0 1288 888" aria-hidden="true">
<path d="M422 111V777M310 222H978M533 111V777M310 333H978M644 111V777M310 444H978M755 111V777M310 555H978M866 111V777M310 666H978" style="stroke: #fff; stroke-opacity: 0.55; stroke-width: 2px"/>
<g><circle cx="656" cy="432" r="17"/><path d="M1011 98L656 432"/><circle cx="656" cy="432"/></g>
<g><rect x="533" y="333" width="222" height="222" style="stroke-width: 4px"/><path d="M1011 249L721 381"/><circle cx="721" cy="381"/></g>
<g><rect x="310" y="111" width="667" height="666" style="stroke-width: 4px"/><path d="M1011 533L918 530"/><circle cx="918" cy="530"/></g>
<g><path d="M1011 737L902 838"/><circle cx="902" cy="838"/></g>
</svg>

- Wander
- Detailed: 2 by 2 chips
- Middle: out to 6 by 6
- Coarse: one per area

<figcaption markdown>

The ground asked for at one moment, with Terrain Distance and Terrain Detail at their lowest, as in the original. The camera
was close to Wander, by the same corner of the grid. A chip is 100 units across. Drawn in Blender from the game's own files; the colours are added.

</figcaption>
</figure>

## Loading one stage

A stage can be wanted by several areas at once, so each stage keeps a count of who uses it. Only the first user
loads it, and only the last one to let go unloads it.

```mermaid
%%{init: {"themeVariables": {"actorLineColor": "#3e8ec7"}}}%%
sequenceDiagram
    participant A as Area code
    participant Q as sheetMgrLoadSegmentIndex
    participant S as sheetRequestServicerThread
    participant D as Disc stream
    A->>Q: first user of the stage
    Q->>S: queue a load request
    S->>D: sheetFileLoadSegmentIndex (iosCdStStart)
    D-->>S: data chunks
    S->>S: streamOneLayoutBindAsset links each chunk
    S-->>A: status: loaded
    A->>A: initstage, then initlayout places the objects
```

1. The first user calls `sheetMgrLoadSegmentIndex` <a class="aom-src" href="aom-src:src/manager/asset/sheet_mgr_requests.h#sheetMgrLoadSegmentIndex" title="The source on GitHub" aria-label="Source"></a>,
   which queues a request for the sheet servicer and marks it pending. The caller's thread waits, yielding each
   tick.
2. `sheetRequestServicerThread` <a class="aom-src" href="aom-src:src/manager/asset/sheet_request_servicer_thread.h#sheetRequestServicerThread" title="The source on GitHub" aria-label="Source"></a>
   takes the request. A load and an unload of the same stage that are both still queued cancel out. A real load
   finds the stage's place on the disc and streams it in; `streamOneLayoutBindAsset` turns each chunk into a loaded
   sheet object.
3. Once loaded, the caller runs `initstage`, and `initlayout` <a class="aom-src" href="aom-src:src/gamecore/stage/stage_layout_load.h#initlayout" title="The source on GitHub" aria-label="Source"></a>
   reads the stage's layout table and places each of its objects (`loadStageObjectVisible`).

Unloading is the same in reverse: `sheetMgrUnloadSegmentIndex` when the count reaches 0, and the servicer releases
what that stage loaded.

The game's sheet servicer is woken by the iScheduler task each tick (see [One frame](tick.md)), so loading runs
beside the game rather than stopping it.

## Other paths

- `stagemanager_loadstage` and `stagemanager_unloadstage` load or drop one stage directly, outside the grid.
- `FlushStageManager` starts `segmentVariationSwapTask`, which reloads the squares on both lists when the world's
  **variation** changes: each area record holds one entry per variation.
- `st_reloadtask` reloads the whole world: it clears the manager, waits for all requests, and sets up the new
  stage.
- In split-screen co-op both players stream: while player 2 streams, the near and far lists are the union of both
  players' lists. The path points that horses and colossi walk by are kept in one table per player, each from that
  player's own near list, because a row of the table holds the paths of four squares.

What the developers said about the world and its streaming, set against this code: [The interviews](interviews.md#the-world).
