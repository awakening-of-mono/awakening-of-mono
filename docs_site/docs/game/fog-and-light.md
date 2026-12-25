# Fog and light

The look of a place, its fog and its light, is decided in three places. None of them is a script: two follow the
camera, one each object.

## Each area's record

The world is a grid of 100 areas (squares `A0` to `J9`). The world-layout sheet holds one record per area, 0x9C bytes
each: the fog (near and far distance, the clearness at each, an offset and an RGB colour) and the light (a
specularity, three distant lights each with an on switch, a colour and heading/pitch/bank angles, and an ambient
colour with its switch). In the PAL game all 100 records hold the same light, and 84 the same fog (the plain's
grey-green, 186,190,177 from 100 units); the others are the dark arenas of Gaius and Basaran, Pelagia's lake, Avion's
canyon, Kuromori's valley and the bright south. So the look that sets one place apart is mostly its fog volumes.

`st_stageboundary` watches which area the camera is in. When it changes it calls two things with the new area's
record:

- `processWorldLayoutSegment` gives the fog-colour manager the area's fog as its default
  (`SetInitFogColClassFromStageData`) and writes it as the fog's **target**
  (`SeemlessInitFogTargetParamWorldLayout`), with a 120-frame timer.
- `dispatchWorldLayoutEntry` hands the record to `setLightParam`, which copies the three lights, the ambient colour
  and the specularity into the light cells and builds the light directions and the light-colour manager's stage
  slots from them (`initSubsystemNames`, `InitStageLightColMan`). The light changes at once.

## Fog volumes

`st_fogcolman` runs `ExecFogColMan` each frame with the main camera. The stages place **fog volumes** (layout objects
of kind 0x18: a sphere or a box, with an inner and an outer range); every volume holding the camera is weighed by how
deep inside it the camera is, and `blendFogLayers` mixes them into the fog target: the smallest first, each taking its
share of what the ones before it left, and the area's record what is left at the end. The last one mixed in also gives
its screen-effect record (glare, depth of field). With no volume round the camera, the area default is written to the
target once on the way out. `SetFogColAvailableFlag` turns a volume on or off. At the centre of Avion's canyon three
volumes hold the camera and the fog drawn is a dark grey-green (77,90,82 from 10 units, far clearness 32), where the
canyon's record says 156,180,127 from 60, far clearness 64. With the camera down at the water a volume raises the
underwater flag, and the fog is darker and closer still (35,43,35 from 5, far clearness 16). The volumes'
screen-effect records also set the specularity each frame (0.3 on the plain, 0.2 in the canyon), so the record's
specularity is overwritten.

<figure id="fog-pair" class="aom-panels" data-zoom="1429" markdown style="--ratio: 960 / 720">

-   **The area's fog**

    ![The tall gate in Avion's canyon in a pale green haze: the pillars and cliffs behind it are clear.](../assets/media/docs/learn/fog-area.webp)

-   **With its fog volumes**

    ![The same view in a much thicker, darker grey-green haze that nearly swallows the pillars and the foot of the cliffs.](../assets/media/docs/learn/fog-volumes.webp)

<figcaption markdown>

Avion's canyon at one held moment: with the fog of its record alone, and with the fog volumes that hold the camera. Only
the fog changes; the volumes' glare and depth of field are on in both.

</figcaption>
</figure>

## The ease

`foginterp`, at the end of `ExecFogColMan`, moves the drawn fog toward the target: with T frames left on the timer
each field moves 1/T of the way, so a full timer is a straight-line blend over T frames; at 0 it copies the target. It
then programs the fog (`graphSetFogParam`) and sets the clear colour to the fog colour, so that is what shows where
nothing is drawn. The sky is a model drawn over it: [one dome](../tutorials/sky-and-weather.md) for the whole world,
with its clouds painted on.

## Objects

Each object is lit in the display pass from its own position (`ExecGlobalLightMan`): the area's stage lights from
the light-colour manager, plus the local light volumes it stands in.

The result is used for more than drawing. `GetAmbientBrightnessOfLayoutObject` <a class="aom-src" href="aom-src:src/manager/render/layout_sort.h#GetAmbientBrightnessOfLayoutObject" title="The source on GitHub" aria-label="Source"></a>
turns the ambient part of an object's light into one brightness, and the sword asks for it when Wander holds it up
(`computeDirectionDotProducts` <a class="aom-src" href="aom-src:src/gamecore/player/direction_dot_products.h#computeDirectionDotProducts" title="The source on GitHub" aria-label="Source"></a>).
The glow on the blade starts at a brightness of 0.735 and is full at 1.155; the rays start at 0.735 and are full at 1.26.
So the sword shows nothing in the shrine's hall, a part of its light in front of the altar, and all of it
outside. The Sword of the Sun skips the test and always shines fully.

<figure id="sword-light" class="aom-panels" markdown style="--ratio: 640 / 720; --columns: 3">

-   **In the main hall**

    ![Wander from behind in the shrine's dark hall, his sword held up. The blade has a faint green shine, and no rays leave it.](../assets/media/docs/learn/sword-light-hall.webp)

    Brightness 0.37: no glow, no rays.

-   **In front of the altar**

    ![The same pose between bright pillars. A small star shines on the blade, and thin, faint rays leave it.](../assets/media/docs/learn/sword-light-altar.webp)

    Brightness 1.05: glow 0.76, rays 0.61.

-   **Under the open sky**

    ![The same pose on a green field. The star on the blade is large and white, and brighter rays cross the sky.](../assets/media/docs/learn/sword-light-field.webp)

    Brightness 1.50: glow and rays full, 1.

<figcaption markdown>

The sword held up in three places. Compare the numbers, not how bright the pictures are: the surroundings and the
exposure change too. The green shine in the hall is the blade's own, not the glow.

</figcaption>
</figure>

## A mod's look

The `ambient` table (tutorial: [Fog and light](../tutorials/fog-and-light.md)) uses the same path: a host hook before
`foginterp` writes a mod's fog fields into the target each frame and sets the timer to the blend once, so the game's
own ease does the blend; the light is a record of the mod's own handed to `setLightParam`, stepped over the blend.
When the camera crosses into another area while a mod's light holds, the new area's record becomes the base under the
mod's fields. Going back to the game's look clears the fog manager's latch so it writes the area default again.
`ambient.capture` reads the fog target and the light cells, so it takes a volume's look as the game draws it.

What the developers said about fog and glow, set against this code: [The interviews](interviews.md#fog-light-and-glow).
