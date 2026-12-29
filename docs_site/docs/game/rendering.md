# Drawing a frame

A tick of the game (see [One frame](tick.md)) also builds that tick's picture. The game does not draw in the order
its code runs. Every draw goes into one of 32 **layers** of a display list, and the console's graphics chip, the GS,
drew the layers in order, 0 first. A model can put its leaves in one layer and its rock in another, and the rock
still draws first. So a frame has two orders: the order in which the game's tasks fill the layers, and the order of
the layers themselves.

## The layers

`InitDL` sets up the display list with 32 layers. A draw goes into the layer on top of a small stack:
`iosDlPushLayer` <a class="aom-src" href="aom-src:src/kernel/render/ios_dl.h#iosDlPushLayer" title="The source on GitHub" aria-label="Source"></a>
picks one, `iosDlPopLayer` goes back to the one before. A layer number past 31 becomes 31. Within one layer, draws
keep the order they were made in.

Each tick, `graphFrameInit` <a class="aom-src" href="aom-src:src/manager/render/graph_frame_init.h#graphFrameInit" title="The source on GitHub" aria-label="Source"></a>
opens every layer with its start packet. Before the models draw, `modelSetEnviroment` gives each model layer its
VU1 program (`transmitAllDisplayLayers`) and its camera and fog packet (`sendCameraFogPacket`
<a class="aom-src" href="aom-src:src/manager/render/reflection_refraction.h#sendCameraFogPacket" title="The source on GitHub" aria-label="Source"></a>).

## Who fills them

The drawing is done by a few script objects of the game's own. The scheduler runs the groups of script objects in
order (see [One frame](tick.md#inside-gamecoretick)), so in one tick they run in this order:

| Script object (group) | Function | Draws |
|---|---|---|
| `st_gpframeinit` (1) | `gameLoopRenderAndPath` <a class="aom-src" href="aom-src:src/gamecore/boot/game_loop.h#gameLoopRenderAndPath" title="The source on GitHub" aria-label="Source"></a> | `graphFrameInit`: the layers' start packets, texture animation. Then `InitLayoutObjMatrix` picks which of each model's two matrix copies this tick's draws read. |
| `particle_task` (8) | `gameLoopPlayerAndEffects` <a class="aom-src" href="aom-src:src/gamecore/boot/game_loop.h#gameLoopPlayerAndEffects" title="The source on GitHub" aria-label="Source"></a> | `disp_particle_manager`: the particle effects. |
| `st_disp` (9) | `gameLoopCameraAndFade` <a class="aom-src" href="aom-src:src/gamecore/boot/game_loop.h#gameLoopCameraAndFade" title="The source on GitHub" aria-label="Source"></a> | `DispDispObjGroupModel` from the main camera: every model in the world. Skipped while the screen is faded fully to black. |
| `st_windowdraw` (10) | `gameLoopFrameTiming` <a class="aom-src" href="aom-src:src/gamecore/boot/game_loop.h#gameLoopFrameTiming" title="The source on GitHub" aria-label="Source"></a> | `windowDraw`: menus and message windows. |
| `st_gpframefinish` (11) | `gameLoopFadeControl` <a class="aom-src" href="aom-src:src/gamecore/boot/game_loop.h#gameLoopFadeControl" title="The source on GitHub" aria-label="Source"></a> | `fadeScreen`, `drawDemoBar` (the cutscene bars), then `graphFrameFinish`: the screen effects. |

Other script objects draw from their own threads as they run, such as the gauges and the captions. The light and fog
managers run before `st_disp` and only set values that the draws read (see [Fog and light](fog-and-light.md)).

`DispDispObjGroupModel` <a class="aom-src" href="aom-src:src/manager/render/layout_sort_packet.h#DispDispObjGroupModel" title="The source on GitHub" aria-label="Source"></a>
first runs `graphFsEffectReset`, which opens the screen effects: the background, shadows, water refraction,
refraction, reflection, depth of field and the boss death effect. It then culls each object, sorts the visible ones
by view depth, farthest first, and calls each one's draw. A model's draw files each of its surfaces under the layer
that `modelGetDlLayer` <a class="aom-src" href="aom-src:src/manager/model/model_displaylist_init.h#modelGetDlLayer" title="The source on GitHub" aria-label="Source"></a>
picks from the surface's flags.

## The order on screen

```mermaid
flowchart LR
    subgraph TICK["1. One tick fills the layers"]
        direction TB
        A["st_gpframeinit<br/>graphFrameInit"] --> B["particle_task<br/>disp_particle_manager"]
        B --> C["st_disp<br/>DispDispObjGroupModel"]
        C --> D["st_windowdraw<br/>windowDraw"]
        D --> E["st_gpframefinish<br/>graphFrameFinish"]
    end
    subgraph GS["2. The layers draw, 0 to 31"]
        direction TB
        L0["0: the clear"] --> L1["1: the background"]
        L1 --> L2["2, 3: the world"]
        L2 --> L4["4: depth haze, camera blur"]
        L4 --> L5["5, 6: characters"]
        L5 --> L7["7, 8: shadows, glowing surfaces"]
        L7 --> L9["9 to 17: water, reflections,<br/>particles"]
        L9 --> L18["18, 19: particles, refraction"]
        L18 --> L20["20: glare, depth of field"]
        L20 --> L21["21 to 23: particles, trails"]
        L21 --> L25["25 to 28: HUD, movies"]
        L25 --> L29["29, 30: motion blur, windows"]
        L29 --> L31["31: now loading, mods' screen"]
    end
    subgraph HOST["3. The host, at dlSwap"]
        direction TB
        H1["submitLayered<br/>replay into bgfx views"] --> H2["eye glow,<br/>anti-aliasing"]
        H2 --> H3["present<br/>to the window"]
    end
    TICK --> GS --> HOST
```

<figure id="frame-stages" class="aom-panels" data-zoom="1080" markdown style="--ratio: 640 / 640; --columns: 3">

1.  **[Background](#the-background-layer-1)**

    ![Only a cloudy sky, blurred far cliffs and empty water.](../assets/media/docs/learn/frame-background.webp)

    Layers 0 and 1.

2.  **[World](#the-world-layers-2-and-3)**

    ![Rock cliffs, a ruin and the ground in front of the sky.](../assets/media/docs/learn/frame-world.webp)

    Layers 2 to 4.

3.  **[Characters, shadows](#models-with-the-class-flag-layers-5-and-6)**

    ![The colossus with a glowing tusk, and Wander with his sword, but no water.](../assets/media/docs/learn/frame-characters.webp)

    Layers 5 to 8.

4.  **[Water](#water-and-reflections-layers-9-to-17)**

    ![The same view with the lake and foam around the colossus.](../assets/media/docs/learn/frame-water.webp)

    Layers 9 to 18.

5.  **[Glare, trail, gauges](#the-screen-effects-layer-20-and-others)**

    ![The finished picture: paler, with the sword's trail and Wander's gauges.](../assets/media/docs/learn/frame-finished.webp)

    Layers 19 to 31.

<figcaption markdown>

One frame at five moments of its drawing, after layers 1, 4, 8, 18 and 31. Each stage draws over the one before.
[One frame, step by step](#one-frame-step-by-step) shows all 14 steps.

</figcaption>
</figure>

| Layer | What draws there | Placed by |
|---|---|---|
| 0 | The root drawing context and its clear | `iosResetDC` |
| 1 | The background: the sky, far stand-in terrain | surface flag bit 14; `bgBegin`, `bgEnd` |
| 2, 3 | The world: opaque surfaces, then transparent ones | `modelGetDlLayer` |
| 4 | Depth haze; the camera blur | `zFog`, `bgDraw`; `cameraBlur` |
| 5, 6 | As 2 and 3, for models whose data carry a class flag: the characters | `modelGetDlLayer` |
| 7 | Character shadows | `shadowReset`, `shadowDisp`, `shadowDraw` |
| 8 | Glowing surfaces, the shadow creatures, the boss death effect | flag bits 17 and 24; `bossDeathEffectBegin`, `bossDeathEffectEnd` |
| 9 | Water refraction | `waterRefractionBegin` |
| 10 | Surfaces with flag bit 23 | `modelGetDlLayer` |
| 11 | Particles | `particleEffectDispatch` |
| 12, 13 | The reflection picture: mirrored scenery | `reflectionBegin`, flag bit 10 |
| 14, 15 | The reflection back on the screen, its blur, reflecting water | `reflectionBegin`, `reflectionEnd` |
| 16 | Surfaces with flag bit 25 | `modelGetDlLayer` |
| 17 | Water surfaces | flag bit 9 |
| 18 | Particles, projectile trails, surfaces with flag bit 15 | `particleEffectDispatch`, `renderProjectileTrail` |
| 19 | Refraction; one kind of particle | `refractionBegin`, `refractionEnd` |
| 20 | Glare and sun flare, depth of field, front fog | `solarFlare`, `depthOfField`, `drawFrontFog` |
| 21 | Particles | `particleEffectDispatch` |
| 22 | Surfaces with flag bit 6 | `modelGetDlLayer` |
| 23 | Sword and torch trails, Wander's skin reflection; the camera blur when it blurs characters too | `DispWithSwordBlur`, `DispWithTorchBlur`, `dispSkinReflection`, `cameraBlur` |
| 25 to 28 | Sprites and the HUD, the map, movies, the cutscene bars, the staff roll | `spriteDrawSprite`, `spriteMovieImage`, `drawDemoBar` |
| 29 | The motion blur's afterimage | `feedbackBlur2` |
| 30 | Menus and message windows, screen brightness | `windowDraw`, `screenBrightness` |
| 31 | The now-loading dots; anything pushed past 31 | `drawNowLoadingIndicator` |

Layer 24 and parts of 23 hold debug drawings. The fade and the captions take the layer their own records name. What
the surfaces of layers 10, 16 and 22 are is not settled here.

## One frame, step by step

The same frame grows here layer after layer, with the PC's default settings. Each title links to what the layer does.

<figure id="frame-steps" class="aom-panels" data-zoom="1920" markdown style="--ratio: 800 / 450">

1.  **<span id="step-1"></span>[Layer 0](#the-clear-layer-0): The clear**

    ![A flat grey-green area.](../assets/media/docs/learn/frame-step-01.webp)

    One flat colour, the colour of the fog, fills the whole picture.

2.  **<span id="step-2"></span>[Layer 1](#the-background-layer-1): Background**

    ![A cloudy violet sky over simple, blurred cliffs and empty water.](../assets/media/docs/learn/frame-step-02.webp)

    The sky and the simple far stand-in cliffs.

3.  **<span id="step-3"></span>[Layer 2](#the-world-layers-2-and-3): World, solid**

    ![Rock cliffs and two stone ruins now stand in front of the sky, with bare ground in front.](../assets/media/docs/learn/frame-step-03.webp)

    The cliffs, the ruins in the lake and the ground in front. The lake itself is still missing.

4.  **<span id="step-4"></span>[Layer 3](#the-world-layers-2-and-3): World, see-through**

    ![The same cliffs with trees on top, grass in front and a pale band along the shore.](../assets/media/docs/learn/frame-step-04.webp)

    Trees and plants on the cliffs, grass in front, and a pale band along the far shore.

5.  **<span id="step-5"></span>[Layer 4](#depth-haze-and-camera-blur-layer-4): Depth haze**

    ![The same view, almost unchanged.](../assets/media/docs/learn/frame-step-05.webp)
    ![A map of the changed pixels: patches of the sky are marked.](../assets/media/docs/learn/frame-step-05-map.webp)

    The farthest parts are mixed with a blurred copy of the background. In this frame that touches little more than the sky.

6.  **<span id="step-6"></span>[Layer 5](#models-with-the-class-flag-layers-5-and-6): Characters, solid**

    ![The huge colossus Pelagia, and Wander with a bald head and no cloak.](../assets/media/docs/learn/frame-step-06.webp)

    The solid parts of the colossus and of Wander, who has no hair or cloak yet.

7.  **<span id="step-7"></span>[Layer 6](#models-with-the-class-flag-layers-5-and-6): Characters, see-through**

    ![Wander with hair and cloak, and grass on the head of the colossus.](../assets/media/docs/learn/frame-step-07.webp)

    Their see-through and cut-out parts: hair, the cloak, the grass and stones on the colossus.

8.  **<span id="step-8"></span>[Layer 7](#shadows-layer-7): Shadows**

    ![The same view, the body of the colossus a little darker.](../assets/media/docs/learn/frame-step-08.webp)
    ![A map of the changed pixels: most of the body of the colossus and a small shape beside Wander are marked.](../assets/media/docs/learn/frame-step-08-map.webp)

    The colossus darkens itself, and Wander's shadow falls on the stone: a small change on a dark subject.

9.  **<span id="step-9"></span>[Layer 8](#glowing-surfaces-layer-8): Glow**

    ![The tips of the two tusks glow pale blue and the sword is brighter.](../assets/media/docs/learn/frame-step-09.webp)

    The glow of the two tusks and of the stones on the head, and the shine of the sword.

10. **<span id="step-10"></span>[Layers 9 to 17](#water-and-reflections-layers-9-to-17): The lake**

    ![Water covers the ground behind Wander, up to the body of the colossus.](../assets/media/docs/learn/frame-step-10.webp)

    The bent view of what is under water (9), [the reflection](#lake-reflection) (15) and the water surface (17).

11. **<span id="step-11"></span>[Layer 18](#particles-layers-11-18-19-and-21): Particles**

    ![White foam along the waterline of the colossus.](../assets/media/docs/learn/frame-step-11.webp)

    Splashes and foam where the colossus stands in the lake.

12. **<span id="step-12"></span>[Layer 20](#the-screen-effects-layer-20-and-others): Glare and front fog**

    ![The whole picture paler, its blacks turned grey.](../assets/media/docs/learn/frame-step-12.webp)

    Light from the sky spills over the edges in front of it, and a thin flat colour covers the whole picture. The blacks turn grey.

13. **<span id="step-13"></span>[Layer 23](#trails-layer-23): Sword trail**

    ![The same view with a faint streak beside the sword.](../assets/media/docs/learn/frame-step-13.webp)
    ![A map of the changed pixels: only a narrow streak along the sword is marked.](../assets/media/docs/learn/frame-step-13-map.webp)

    The pale streak behind the moving blade.

14. **<span id="step-14"></span>[Layers 25 and 26](#the-2d-layer-layers-25-to-31): Gauges**

    ![The finished picture with the health bar of the colossus at the top left and Wander's gauges at the bottom right.](../assets/media/docs/learn/frame-step-14.webp)

    The grip gauge (25), then the health bars and the weapon (26). Nothing changes after this: the picture is finished.

<figcaption markdown>

One single frame of the fight with Pelagia, copied after each layer that changes it. The second pictures of steps 5, 8
and 13 are computed, not drawn by the game: the pixels that step changed, in orange over a grey copy.

</figcaption>
</figure>

The other layers change nothing on the screen in this frame. Layers 12 to 14 work on the reflection picture, which
layer 15 then lays on the lake. Layers 10, 11, 16, 19, 21, 22, 24 and 27 to 31 are empty here, or their effect is off.

## Console and PC

On the console, `iosGPFrameInit`, the last call of the frame loop, chained the frame's root drawing context into
layer 0, swapped the two packet buffers (`iosDlSwap`) and sent the finished one to the GS by DMA, layer 0 first
(`iosDlTrans`). Model packets went through VIF1 to a VU1 program that transformed, lit and fogged each vertex; the
rest were GS register writes and sprites.

The PC keeps the game's packets and layers and replaces only the hardware:

- `GsMeshBackend` draws the model packets with shaders that do the VU1 programs' work.
- `GsPath1Backend` reads the GS register and sprite packets, the screen effects among them, as the GS would.
- `ShadowVolumeBackend` draws the shadow models and `ParticleVu1Backend` the particles.

Each of them queues its draws under the layer they were chained to. At `dlSwap`, `GsMeshBackend::submitLayered`
sorts the queue by layer, stable within a layer, and replays it. `GsVramBackend` turns each run of draws on one
target into a bgfx view. The target is the display, drawn at the window's size times Render Scale, or one of the
GS's other buffers (the shadow buffer, the reflection picture, the blur buffers). Then it adds the eye glow and the
anti-aliasing, if they are on, and `present` scales the display into the window. The console's video output read the
picture twice, one line apart, and mixed the two half and half, which softens the flicker of an interlaced screen;
`present` does the same, by default with a shift of one pixel of the window. The debug and mod windows draw last, and
`bgfx::frame` sends the frame.

When the display is faster than the game, `presentAgain` replays the same queue with the camera and everything that
moves blended between the last two ticks (see [One frame](tick.md#fixed-step-simulation-smooth-display)).

## Phase by phase

### The clear (layer 0)

`iosGsInitDC` <a class="aom-src" href="aom-src:src/kernel/render/ios_gs.h#iosGsInitDC" title="The source on GitHub" aria-label="Source"></a>
picks the frame's root drawing context and `iosResetDC` <a class="aom-src" href="aom-src:src/kernel/thread/gp_frame.h#iosResetDC" title="The source on GitHub" aria-label="Source"></a>
chains it into layer 0: the frame and depth buffers, and a clear to the clear colour. `foginterp` sets the clear
colour to the fog colour each tick, so that is what shows where neither the land nor the sky dome is
drawn (see [Fog and light](fog-and-light.md#the-ease)).

- **Seen in:** [step 1](#step-1) of the frame above.
- **Changes it:** a look's fog, through [`ambient.set`](../reference/api/ambient.md#ambient-set).

### The background (layer 1)

Surfaces flagged as background (flag bit 14) draw here: the sky dome's, and the far stand-ins for terrain that is not
loaded in full. Layer 1 has a camera of its own, whose near clip is pushed out to just before the haze
starts, 30 units nearer than its first plane (`sendCameraFogPacket`), so the background draws only past it. `bgBegin` opens the layer. `bgEnd`
<a class="aom-src" href="aom-src:src/manager/render/bg_draw.h#bgEnd" title="The source on GitHub" aria-label="Source"></a>,
called from `graphFrameFinish` but chained into layer 1, copies the screen as it stands after the background, at
256 by 256. The depth haze in layer 4 uses that copy.

- **Seen in:** [step 2](#step-2) of the frame above.
- **PC:** Terrain Distance above 0 ([Graphics options](../play/options.md#graphics)) draws real terrain farther out,
  and brings the background's near clip back in front of any area that has no terrain drawn.

### The world (layers 2 and 3)

The models the sort list holds draw here: the terrain around the camera, the ruins, the trees. `modelGetDlLayer`
puts a surface in layer 2, or in layer 3 when the surface is transparent or the whole model is fading. All of layer
2 draws before any of layer 3, so leaves and other cut-out or see-through surfaces come after the solid ground
behind them. The sky dome is a model too and goes through the same draw, but its flags put it in layer 1. A colossus's
fur has no draw of its own either: its shells, three copies of the skin, each a little further out, are surfaces of
the colossus model.

Each surface is fogged as it draws, by the fog factors in its layer's camera packet.

- **Seen in:** [step 3](#step-3) and [step 4](#step-4) of the frame above.
- **Console:** VU1 program 0.
- **PC:** `GsMeshBackend`. Texture Filtering, Anisotropy, Texture Pack, Texture Upscale and Terrain Detail
  ([Graphics options](../play/options.md#graphics)) change how these draw. With Colossus Fur on Enhanced, each group of
  three fur shells is drawn as eight sheets, and the shader follows the strands from one sheet to the next
  (`GsMeshBackend::furPasses`, `fur_layers_backend.h`).
- **Changes it:** [`terrain.replace` and `terrain.place`](../reference/api/terrain.md),
  [placed objects](../reference/api/placed.md), a look's `sky` dome
  ([`aom.SkyModel`](../reference/api/weather.md#aom-SkyModel)). `modelGetDlLayer` is called too often for
  `hook.add`; [`hook.rule`](../reference/api/hook.md#hook-rule) can change the layer it returns.

### Depth haze and camera blur (layer 4)

`zFog` <a class="aom-src" href="aom-src:src/manager/render/zfog.h#zFog" title="The source on GitHub" aria-label="Source"></a>
runs from `graphFrameFinish` when the stage's fog mode is on. It writes only the screen's alpha: a few flat planes
at set distances, each with a higher alpha than the one before, so the alpha of each pixel steps up with its depth.
`bgDraw` <a class="aom-src" href="aom-src:src/manager/render/bg_draw.h#bgDraw" title="The source on GitHub" aria-label="Source"></a>
then stretches `bgEnd`'s small copy over the whole screen, weighted by that alpha: distant scenery fades into a
blurred picture of the background.

<figure id="depth-haze" class="aom-shot aom-diagram" data-button="top left" markdown style="--ratio: 1288 / 770; --phone: 1288 / 640; --pin1: 91% 79.6% auto 2.2%; --key1: #3a9a50; --pin2: 91% 60.3% auto 21.6%; --key2: #c9772b; --pin3: 91% 40.9% auto 40.9%; --key3: #d9534f; --pin4: 91% 21.6% auto 60.3%; --key4: #9a72c9; --pin5: 91% 2.2% auto 79.6%; --key5: #3e8ec7">

<svg viewBox="0 0 1288 770" preserveAspectRatio="xMidYMin slice" role="img" aria-label="A side cut of the ground in front of the camera. Detailed ground runs from the camera outward; from 170 units a second, coarse ground is drawn as well. Five upright planes stand at 200, 210, 220, 230 and 240 units. Below, the share of the blurred picture over the same distances: 0 up to 210, then steps of a quarter up to 1 at 240, and a straight line from 200 to 240 for the smooth haze.">
<path d="M70 318L82 315L94 312L106 309L118 306L130 304L142 301L154 299L166 297L178 295L190 294L202 293L214 292L226 292L238 292L250 292V360H70Z" style="fill: rgba(var(--aom-ink), 0.14); stroke: none"/><path d="M70 318L82 315L94 312L106 309L118 306L130 304L142 301L154 299L166 297L178 295L190 294L202 293L214 292L226 292L238 292L250 292" style="fill: none; stroke: rgba(var(--aom-ink), 0.75); stroke-width: 3px"/><path d="M330 343L363 341L396 338L428 335L461 332L494 328L527 324L560 320L592 315L625 310L658 305L691 299L724 294L756 288L789 282L822 276L855 270L888 264L920 258L953 252L986 246L1019 240L1052 235L1068 232V360H330Z" style="fill: rgba(var(--aom-ink), 0.14); stroke: none"/><path d="M330 343L363 341L396 338L428 335L461 332L494 328L527 324L560 320L592 315L625 310L658 305L691 299L724 294L756 288L789 282L822 276L855 270L888 264L920 258L953 252L986 246L1019 240L1052 235L1068 232" style="fill: none; stroke: rgba(var(--aom-ink), 0.75); stroke-width: 3px"/><path d="M276 330l-12 28M296 330l-12 28M276 442l-12 28M296 442l-12 28M276 582l-12 28M296 582l-12 28" style="stroke: rgba(var(--aom-ink), 0.8); stroke-width: 3px"/><text x="70" y="412">0</text><text x="220" y="412">50</text><text x="494" y="412">170</text><text x="740" y="412">200</text><text x="822" y="412">210</text><text x="904" y="412">220</text><text x="986" y="412">230</text><text x="1068" y="412">240</text><path d="M70 372v10M220 372v10M494 372v10" style="stroke: rgba(var(--aom-ink), 0.6); stroke-width: 2px"/><path d="M70 596H1248M70 456H1248" style="stroke: rgba(var(--aom-ink), 0.3); stroke-width: 2px"/><text x="40" y="607">0</text><text x="40" y="467">1</text>
<g><path d="M70 262h34v-14l22 12v24l-22 12v-14h-34Z" transform="translate(-14 -28)" style="fill: var(--key); stroke: none"/><path d="M112 232L1248 66M112 232L262 340" style="stroke-width: 2px; stroke-dasharray: 10 8; fill: none"/></g>
<g><path d="M494 328L683 301L871 267L1060 234L1248 208V360H494Z" style="fill: var(--key); fill-opacity: 0.35; stroke: none"/><path d="M494 328L683 301L871 267L1060 234L1248 208" style="fill: none; stroke-width: 7px"/></g>
<g><path d="M70 596H740V596H822V561H904V526H986V491H1068V456H1248" style="fill: none; stroke-width: 6px"/></g>
<g><path d="M740 596L1068 456H1248" style="fill: none; stroke-width: 6px; stroke-dasharray: 16 9"/></g>
<g><path d="M822 60H904V372H822Z" style="fill: var(--key); fill-opacity: 0.12; stroke: none"/><path d="M904 60H986V372H904Z" style="fill: var(--key); fill-opacity: 0.24; stroke: none"/><path d="M986 60H1068V372H986Z" style="fill: var(--key); fill-opacity: 0.36; stroke: none"/><path d="M1068 60H1248V372H1068Z" style="fill: var(--key); fill-opacity: 0.48; stroke: none"/><path d="M740 60V372" style="stroke-width: 5px"/><path d="M822 60V372" style="stroke-width: 5px"/><path d="M904 60V372" style="stroke-width: 5px"/><path d="M986 60V372" style="stroke-width: 5px"/><path d="M1068 60V372" style="stroke-width: 5px"/></g>
</svg>
<svg viewBox="0 0 1288 770" aria-hidden="true">
<g><path d="M146 701L88 236"/><circle cx="88" cy="236"/></g>
<g><path d="M395 701L584 338"/><circle cx="584" cy="338"/></g>
<g><path d="M644 701L863 561"/><circle cx="863" cy="561"/></g>
<g><path d="M893 701L1035 470"/><circle cx="1035" cy="470"/></g>
<g><path d="M1142 701L1068 110"/><circle cx="1068" cy="110"/></g>
</svg>

- Camera
- Coarse tiles
- Hard steps
- Smooth haze
- Haze planes

<figcaption markdown>

The depth haze from the side in the open world, distances in units from the camera, the middle stretch left out. Below: how much of the blurred copy covers the picture, from 0 to 1. The console adds a quarter at each plane; *smooth haze* draws the line between them.

</figcaption>
</figure>

In the open world, with Terrain Distance at its lowest, the first plane stands 200 units from the camera and the last
240, 10 apart. The first adds nothing; each of the next four adds a quarter, so past 240 only the blurred copy is left.
The coarse background starts nearer, at 170, so that it is already there when the haze begins. In an arena the same
planes can stand nearer: in Avion's they are at 100 to 140.

<figure id="haze-pair" class="aom-panels" markdown style="--ratio: 960 / 540">

-   **Smooth haze off**

    ![A piece of a hazy cliff wall. A pale strip of rock stands out with hard, straight edges against darker, hazier rock on both sides. An arrow points at its left edge.](../assets/media/docs/learn/haze-steps.webp)
    <svg viewBox="0 0 960 540" aria-hidden="true"><path d="M130 194H288M262 174L288 194L262 214"/></svg>

    As on the console: the rock changes at a hard edge where a plane cuts the wall.

-   **Smooth haze on**

    ![The same piece of wall. The same rock fades evenly into the haze on both sides.](../assets/media/docs/learn/haze-smooth.webp)

    The haze blends from plane to plane.

<figcaption markdown>

A far cliff in Avion's arena, where the planes stand nearer. This is a small crop, a sixteenth of the picture, enlarged:
in play the difference is subtle.

</figcaption>
</figure>

`cameraBlur` <a class="aom-src" href="aom-src:src/manager/render/graph_frame.h#cameraBlur" title="The source on GitHub" aria-label="Source"></a>
smears the screen when the camera moves fast. It draws in layer 4, or in layer 23 when the effect record asks it to
blur characters too (`getBlurAlsoChara`).

- **Seen in:** [step 5](#step-5) of the frame above.
- **PC:** on the console the haze's planes are hard steps; *smooth haze*
  ([Graphics options](../play/options.md#graphics)) blends between them. Motion Blur off skips the camera blur.

### Models with the class flag (layers 5 and 6)

These take the same surfaces as layers 2 and 3, for models whose data carry a class flag, and draw them with VU1
program 5. In every scene looked at, they were the characters, Wander and the colossi among them. That was seen,
not proven for every model. It fits the camera blur, which leaves characters out by drawing in layer 4, just before these
layers.

- **Seen in:** [step 6](#step-6) and [step 7](#step-7) of the frame above.

### Shadows (layer 7)

A shadow starts from a second model, a simple closed hull in the pose of the first. The game stretches its triangles away
from the light by a fixed length, so that together they fill the space the light does not reach. Where that space meets
the ground, or another body, there is shadow. A colossus is the exception: its hull is stretched straight down, wherever
the light is (`buildLayoutSortPacket`
<a class="aom-src" href="aom-src:src/manager/render/layout_sort_packet.h#buildLayoutSortPacket" title="The source on GitHub" aria-label="Source"></a>).

<figure id="shadow-volume" class="aom-panels" data-button="top left" markdown style="--ratio: 800 / 660; --columns: 3">

1. **The model**

    ![Agro standing on a pale square of ground.](../assets/media/docs/learn/shadow-model.webp)

    1,446 triangles.

2. **Its hull**

    ![The same horse as a simple grey body of large triangles, without saddle, mane or tail.](../assets/media/docs/learn/shadow-hull.webp)

    253 triangles, in the same pose. It is never drawn on the screen.

3. **Stretched from the light**

    ![From the side of the hull that faces the light, a see-through orange shape runs slanting down, through the ground and out below it. Its outline on the ground is red and dark inside, in the shape of a horse.](../assets/media/docs/learn/shadow-volume.webp)

    Orange: the space in shadow. Red: where it cuts the ground.

<figcaption markdown>

What `shadowDisp` draws from. Everything inside the orange shape is in shadow, the ground and any body alike.

</figcaption>
</figure>

Shadows take four steps in one layer:

1. `shadowReset` <a class="aom-src" href="aom-src:src/manager/render/shadow.h#shadowReset" title="The source on GitHub" aria-label="Source"></a>,
   from `graphFsEffectReset`, points layer 7 at a shadow buffer of its own and clears it.
2. `shadowDisp` <a class="aom-src" href="aom-src:src/manager/geometry/layout_obj_model_draw.h#shadowDisp" title="The source on GitHub" aria-label="Source"></a>
   draws each character's shadow model into that buffer, adding up where the shadow volume's faces overlap. A pixel
   whose count is not zero lies in shadow.
3. `shadowDraw` <a class="aom-src" href="aom-src:src/manager/render/shadow.h#shadowDraw" title="The source on GitHub" aria-label="Source"></a>,
   from `graphFrameFinish`, turns the count into a mask in the screen's alpha and copies that to a buffer of 256 by
   256, on to one of 128 by 128, and back. The small sizes soften its edges.
4. `shadowDraw` then darkens the screen through the softened mask.

<figure id="shadow-steps" class="aom-panels" markdown style="--ratio: 800 / 600">

1.  **Before**

    ![Agro and Wander on bare sand, without shadows.](../assets/media/docs/learn/shadow-before.webp)

2.  **The count**

    ![Grey shapes on black, lighter where shadow volumes overlap.](../assets/media/docs/learn/shadow-count.webp)

    Black is 0; each lighter grey is one more.

3.  **The softened mask**

    ![The same shapes, all white, with slightly soft edges.](../assets/media/docs/learn/shadow-mask.webp)

4.  **Laid over**

    ![Agro and Wander with Agro's shadow on the sand and shadows on their bodies.](../assets/media/docs/learn/shadow-after.webp)

<figcaption markdown>

How a shadow is made: the game counts how many shadow volumes hold each pixel, softens the result and darkens the
picture with it. The two middle pictures are data buffers, with the contrast raised; the PC's own shadow improvements
are off.

</figcaption>
</figure>

- **Seen in:** [step 8](#step-8) of the frame above.
- **PC:** `ShadowVolumeBackend` and `GsPath1Backend`. With the default settings the count stays empty: *soft shadows*
  and *shadows that fade with distance* work out for each pixel how dark each shadow volume makes it, and write that
  into the mask. *Smooth shadows* softens the mask at the window's size, without the steps of the small buffers.
  *Colossus shadows that fall away from the sun* turns off the colossi's straight-down exception. See
  [Graphics options](../play/options.md#graphics).

### Glowing surfaces (layer 8)

`bossDeathEffectBegin` and `bossDeathEffectEnd` <a class="aom-src" href="aom-src:src/manager/effects/boss_effect.h#bossDeathEffectEnd" title="The source on GitHub" aria-label="Source"></a>
are named after the boss death effect, but the layer also works in ordinary play. Its surfaces draw into a buffer of
their own, and `bossDeathEffectEnd` lays a tinted, blurred copy of it over the screen, so they seem to glow.

- Surfaces with flag bit 24 turn the layer on by themselves: the glow of Pelagia's tusks, the shine of the sword, the
  shadow creatures.
- Surfaces with flag bit 17 draw only while the boss death effect runs.
- **Seen in:** [step 9](#step-9) of the frame above.

### Water and reflections (layers 9 to 17)

- `waterRefractionBegin` <a class="aom-src" href="aom-src:src/manager/sprite/sprite_object.h#waterRefractionBegin" title="The source on GitHub" aria-label="Source"></a>
  sets up layer 9 for water that bends what is under it.
- `reflectionBegin` <a class="aom-src" href="aom-src:src/manager/render/reflection_refraction.h#reflectionBegin" title="The source on GitHub" aria-label="Source"></a>
  points layer 12 at a reflection picture, 256 by 256 on the PS2, and clears it to the clear colour. Surfaces flagged as
  reflections (flag bit 10: scenery already mirrored about a lake's height) draw there, in layer 12 or, when
  transparent, 13, through the frame's own camera, scaled to that picture. Layer 14 points the
  drawing back at the screen, with the reflection picture as its texture, and layer 15 builds a ladder of blurred copies
  from it. `reflectionEnd` closes layer 15.
- Water surfaces (flag bit 9) draw in layer 17. A water surface that also reflects draws again in layer 9 (VU1
  program 2) and in layer 15 (program 1), reading the screen there.

Layers 9, 14 and 15 come after the world, so the water reads a screen that already holds the land behind it.

<figure id="lake-reflection" class="aom-panels" data-zoom="1920" markdown style="--ratio: 960 / 540">

1.  **The mirrored picture**

    ![Cliffs upside down with a cloudy violet sky under them; the top is one flat colour.](../assets/media/docs/learn/lake-mirrored.webp)

    The cliffs and the sky upside down. The flat top is the clear colour.

2.  **Before the reflection**

    ![A lake below sunlit cliffs, its water black and empty.](../assets/media/docs/learn/lake-before.webp)

    Deep water with nothing on it.

3.  **The reflection laid on**

    ![The same lake with faint upside-down cliffs and clouds on the water.](../assets/media/docs/learn/lake-laid-on.webp)

    The mirrored picture, blurred, over the water.

4.  **With the water surface**

    ![The same lake dark green and rippled, the cliffs faintly mirrored near the far shore.](../assets/media/docs/learn/lake-finished.webp)

    The ripples drawn over the reflection.

<figcaption markdown>

One frame of Pelagia's lake: the mirrored picture, then the screen after layers 14, 15 and 17. The mirrored picture is
256 by 256 on the PS2. The PC draws it at the display's scale, 938 by 576 here, and it is shown stretched over the
screen, as the game lays it.

</figcaption>
</figure>

- **Seen in:** [step 10](#step-10) of the frame above.
- **Changes it:** [`water.add`](../reference/api/water.md#water-add) draws a body's surface in the water layer, with
  the game's lake reflection and refraction when its material asks for them.

### Particles (layers 11, 18, 19 and 21)

`disp_particle_manager` <a class="aom-src" href="aom-src:src/manager/particle/particle_system.h#disp_particle_manager" title="The source on GitHub" aria-label="Source"></a>
runs in `particle_task`, before `st_disp`. For each effect, `particleEffectDispatch` picks the layer: 11 by default,
18 or 21 by the effect's layer setting, 19 for one kind of particle orientation. `renderProjectileTrail` draws in 18.

- **Seen in:** [step 11](#step-11) of the frame above.
- **PC:** `ParticleVu1Backend`. *Soft particles* ([Graphics options](../play/options.md#graphics)) fades a particle
  where it nears what is behind it, instead of cutting it off there.
- **Changes it:** [`effect.define` and `effect.play`](../reference/api/effect.md).

### Refraction (layer 19)

`refractionBegin` <a class="aom-src" href="aom-src:src/manager/render/reflection_refraction.h#refractionBegin" title="The source on GitHub" aria-label="Source"></a>
copies the screen into a work buffer at the start of layer 19, so what draws in that layer can bend the picture
behind it. `refractionEnd` <a class="aom-src" href="aom-src:src/manager/render/refraction_state.h#refractionEnd" title="The source on GitHub" aria-label="Source"></a>
closes the layer and, under water, first draws the in-water effect: a grid over the screen (`fontRenderClipCheck`
in the port).

### The screen effects (layer 20 and others)

`graphFrameFinish` <a class="aom-src" href="aom-src:src/manager/render/graph_frame.h#graphFrameFinish" title="The source on GitHub" aria-label="Source"></a>
runs the screen effects, in this order, when the full-screen effects are on and not locked. Each goes into its own
layer, so the order on screen is the layers' order, not this one.

| Step | Layer | What it does |
|---|---|---|
| `bossDeathEffectEnd` | 8 | The glowing surfaces and the boss death effect |
| `solarFlare` | 20 | Glare: `solarFlareBloomLadder` paints a mask that is white where nothing nearer than a set depth was drawn, the sky above all. It shrinks the mask to 256, 128 and 64 pixels, mixes in the 64 kept from the last frame, blurs it and adds it over the screen in the glare's colour. `solarFlareSunFlare` draws the sun's flare |
| `reflectionEnd`, `refractionEnd`, `waterRefractionEnd` | 15, 19, 9 | Close those layers |
| `shadowDraw` | 7 | The shadows |
| `bgEnd` | 1 | The background copy |
| `zFog` | 4 | Depth haze, when the fog mode is on |
| `feedbackBlur2` | 29 | Motion blur: the picture on display drawn faintly over the new one |
| `cameraBlur` | 4 or 23 | Camera blur |
| `screenBrightness` | 30 | The brightness setting |
| `drawFrontFog` | 20 | A flat colour over the whole screen, from the graphics environment's image values |

<figure id="glare-steps" class="aom-panels" data-zoom="1920" markdown style="--ratio: 800 / 450">

1.  **The frame**

    ![A plain with stone pillars under a dull cloudy sky.](../assets/media/docs/learn/glare-frame.webp)

2.  **The mask, 256**

    ![White sky; the pillars, Wander and the ground black, a far hill dotted grey.](../assets/media/docs/learn/glare-mask.webp)

3.  **128**

    ![The same mask with slightly soft edges.](../assets/media/docs/learn/glare-small.webp)

4.  **64, blurred**

    ![A soft grey glow without clear edges.](../assets/media/docs/learn/glare-blurred.webp)

5.  **Added back**

    ![The plain with a bright sky, its light spilling over the pillars and hills.](../assets/media/docs/learn/glare-added.webp)

<figcaption markdown>

How the glare is made: a white mask of the sky goes down through smaller buffers, is blurred there and is added back
over the frame. The numbers are the buffers' sizes on the PS2; the PC's grow with the window. The flat front fog that
the game draws right after it is left out here.

</figcaption>
</figure>

`depthOfField`, opened by `graphFsEffectReset`, also draws in layer 20. The fog volumes round the camera give the
glare and depth of field their strength (see [Fog and light](fog-and-light.md#fog-volumes)).

- **Seen in:** [step 12](#step-12) of the frame above.
- **PC:** Motion Blur off ([Graphics options](../play/options.md#graphics)) skips the afterimage and the camera blur.
  Screen Brightness ([Display options](../play/options.md#display)) is the brightness step.

### Trails (layer 23)

`DispWithSwordBlur` <a class="aom-src" href="aom-src:src/gamecore/player/sword_blur_display.h#DispWithSwordBlur" title="The source on GitHub" aria-label="Source"></a>
and `DispWithTorchBlur` draw the sword's and the torch's trails, and `dispSkinReflection` Wander's skin reflection.
They come after the screen effects of layer 20.

- **Seen in:** [step 13](#step-13) of the frame above.

### The 2D layer (layers 25 to 31)

Everything flat draws last:

- Sprites, the HUD's among them, take layer 25 plus their own layer number (`spriteDrawSprite`): the grip gauge draws
  in 25, the health bars and the weapon in 26. The title menu draws in 25 and the map in 26.
- Movies (`spriteMovieImage`) and the cutscene bars (`drawDemoBar`) draw in 27, the staff roll in 28.
- `windowDraw` <a class="aom-src" href="aom-src:src/manager/window/window.h#windowDraw" title="The source on GitHub" aria-label="Source"></a>
  draws menus and message windows in 30.
- The now-loading dots draw in 31.
- `fadeScreen` <a class="aom-src" href="aom-src:src/manager/render/screen_overlay_draw.h#fadeScreen" title="The source on GitHub" aria-label="Source"></a>
  draws the fade in the layer `setFadeLayer` was given.

- **Seen in:** [step 14](#step-14) of the frame above.
- **PC:** text is always drawn with a font, sharp at the window's resolution, and Interface Style
  ([General options](../play/options.md#general)) draws buttons, windows and gauges sharp
  too, in the same layers. With Map on HD, the map, its paper and its clouds take redrawn pictures in the same places.
  The anti-aliasing runs over the finished display, so it covers these too.
- **Changes it:** [`screen.text`, `screen.rect` and `screen.line`](../reference/api/interface.md#screen) draw in
  layer 31, over the HUD and the menus.

!!! tip "For mods"
    Each function on this page with a <a class="aom-src" href="aom-src:src/manager/render/graph_frame.h#graphFrameFinish" title="The source on GitHub" aria-label="Source"></a>
    icon can be hooked ([hooks](../reference/api/hook.md)). A pre hook that returns `hook.skip` on `zFog`,
    `shadowDraw`, `solarFlare` or another step leaves that step out of the picture. The
    [hookable functions](../reference/functions/index.md) list marks the ones called too often for `hook.add`, such
    as `iosDlPushLayer` and `modelGetDlLayer`.
