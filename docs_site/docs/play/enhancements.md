# Enhancements

The game as it first was, or making the most of the screen in front of you. Every enhancement is a choice in
[Options](options.md): **(original)** under an option marks the choice that plays as the 2005 game, and the Graphics
tab's **Original** preset turns every graphics enhancement off at once, except [soft shadows](#soft-shadows), which
have a setting of their own.

## Unlocked frame rate

The original shows at most 60 pictures a second, one for each step of the game, and fewer in heavy scenes. Here, on a
screen faster than 60 Hz, the game can show one picture for each refresh of the screen, or as many as can be drawn:
the pictures between two of the game's steps are made by smoothing the motion from one to the next.

On the Display tab (see [Frame rate and VSync](options.md#frame-rate-and-vsync)):

| Option | Choices | Starts at |
|---|---|---|
| Frame Rate Limit | 30 FPS, 60 FPS (original), Match Screen, Unlimited | Match Screen |
| VSync | Off, On (original) | On |

What stays faithful: the game itself still runs 60 steps a second, whatever these say, so its speed and timing are the
original's. On a screen of 60 Hz, Match Screen and Unlimited show the same as 60 FPS.

## Modern controls

**Control Style**, on the Controls tab (see [Controls](options.md#controls)), starts at **Original**, the buttons and
camera as they were designed; the game asks at the first start. **Modern** puts the camera in your hands:

- Action on L1, Horse Control on R1, Attack on L2, Grab on R2, View Colossus on Circle, Camera Reset on Square and
  Camera Zoom on Cross.
- The camera stays where you leave it, instead of swinging back behind the hero (**Camera Recentering** Off).
- Drawing the bow or raising the sword aims where the camera looks (**Aim Follows Camera** On), with the right stick
  (**Aim Stick**).
- Circle goes back in menus (**Back Button**).

<figure id="control-styles" class="aom-panels" data-button="top" markdown>

- **Original**

    ![A plain controller with a number on each button. Jump on Triangle, Action on Circle, Horse Control on Cross, Attack on Square, Grab on R1, View Colossus on L1, Previous Weapon on Left, Next Weapon on Right, Camera Reset on L2, Camera Zoom on R2.](../assets/media/docs/learn/controls-original.webp)

- **Modern**

    ![The same controller. Jump on Triangle, Action on L1, Horse Control on R1, Attack on L2, Grab on R2, View Colossus on Circle, Previous Weapon on Left, Next Weapon on Right, Camera Reset on Square, Camera Zoom on Cross.](../assets/media/docs/learn/controls-modern.webp)

<figcaption markdown>

**1** Jump, **2** Action, **3** Horse Control, **4** Attack, **5** Grab, **6** View Colossus, **7** Previous Weapon, **8** Next Weapon, **9** Camera Reset, **10** Camera Zoom. Yellow: the seven that move.

</figcaption>
</figure>

**Custom** is a layout of your own: **Bindings** gives any action any button but Select and Start, and any key or
mouse button, and changing a binding switches to Custom. The Controls tab also holds Mouse Sensitivity, Camera Speed,
the camera's and the aim's directions, Vibration, and Controller Light, which shows the player's stamina on a
controller's light bar. In co-op, player 2 has a Controls P2 tab of their own.

What stays faithful: Original is the game's own layout, with the camera turning back behind the hero on its own.

### Mouse look

The mouse turns the camera by an angle, as in other PC games: a small movement turns it a little, a fast one turns it
fast, and it stops when your hand stops. **Mouse Sensitivity**, on the Controls tab, sets how far. While you hold View
Colossus, the camera stays on the colossus.

The original camera knows only a stick, with a border below which it does not turn and a top speed. `mouse_look` set to
`0` in the settings file (see [Controls](options.md#controls)) makes the mouse push that stick instead. The right stick
itself turns the camera as it always did.

## Controllers

Any controller the system presents as a game controller works. Playing alone, the last one used takes over; in
[co-op](extras/coop.md) each player picks one. Menus and hints show the pictures of its own buttons:

| Controller | Button pictures |
|---|---|
| PlayStation 3, 4 and 5 | PlayStation |
| Nintendo Switch Pro Controller, a pair of Joy-Con | Nintendo |
| Nintendo GameCube controller, through a USB adapter | GameCube, in its colours |
| Xbox, and every other make | Xbox |

A single Joy-Con is not supported: it has too few buttons.

A controller that shows the wrong pictures, such as a PlayStation-style one that presents itself as an Xbox one: choose
the right ones with **Button Icons** in Options, Controls.

Buttons are matched by where they are, not by their letter. The bottom button is always the original's Cross: on a
Switch controller that is the one marked B, and menus show B.

<figure id="bottom-button" class="aom-shot" data-button="phone bottom right" markdown style="--ratio: 1288 / 460; --pin1: 88% 74.8% auto 2.4%; --key1: #d9534f; --pin2: 88% 50.7% auto 26.5%; --key2: #3a9a50; --pin3: 88% 26.5% auto 50.7%; --key3: #3e8ec7; --pin4: 88% 2.4% auto 74.8%; --key4: #9a72c9">

![The four face buttons of four controllers, each in a diamond. The bottom one is ringed: the cross on PlayStation, A on Xbox, B on Switch and A on GameCube.](../assets/media/docs/learn/bottom-button.webp)
<svg viewBox="0 0 1288 460" aria-hidden="true">
<g><rect x="120" y="212" width="116" height="116" rx="58" style="stroke-width: 4px"/></g>
<g><rect x="430" y="212" width="116" height="116" rx="58" style="stroke-width: 4px"/></g>
<g><rect x="742" y="212" width="116" height="116" rx="58" style="stroke-width: 4px"/></g>
<g><rect x="1052" y="212" width="116" height="116" rx="58" style="stroke-width: 4px"/></g>
</svg>

- PlayStation
- Xbox
- Switch
- GameCube

<figcaption markdown>

The button pictures the menus and hints show, by where each button sits. The ringed one, always at the bottom, confirms
in menus.

</figcaption>
</figure>

| Original | Xbox | Switch Pro, Joy-Con pair | GameCube |
|---|---|---|---|
| Cross | A | B | A |
| Circle | B | A | X |
| Square | X | Y | B |
| Triangle | Y | X | Y |
| L1, R1 | LB, RB | L, R | none, Z |
| L2, R2 | LT, RT | ZL, ZR | L, R |
| L3, R3 | Press the sticks | Press the sticks | none |
| Select, Start | View, Menu | −, + | none, Start |

A GameCube controller has no L1, which is View Colossus in the Original style: give that action another button in
**Bindings**.

!!! note "Nintendo controllers are new"
    The Nintendo layouts have not yet been tried by hand with real controllers.

### Steam Deck and Steam Input

Steam can turn a controller into a keyboard and mouse. On a Steam Deck's desktop it does so for the built-in controls:
A types Enter, B types Escape and the D-pad types the arrows, so B also opens the pause menu, and the game can show
keyboard keys. Add the game to Steam as a non-Steam game, start it from there, and choose a **Gamepad** layout in its
controller settings.

!!! note "Not yet tried on a Steam Deck"
    If a controller does not work, please [report it](crash-reports.md#reporting-anything-else): the report names the
    controllers the game found.

## Touch controls

On a phone or tablet with no controller connected, the original controller's buttons are on the screen. A stick starts
where your left thumb lands, dragging on the right turns the camera, and the Grab button can be locked for a long
climb. The buttons hide when you do not touch them, and can be moved and resized. See
[Touch controls](touch-controls.md).

## Widescreen support

The original draws a 4:3 picture. **Screen Aspect Ratio** set to **Wide**, where it starts, fills any screen wider than
4:3, ultrawide included: the 4:3 picture stays at the centre and the 3D view goes on to the sides, so you see more of
the world.

<figure class="aom-shot" data-zoom="2520" markdown style="--ratio: 1288 / 551; --pin1: 10.9% 25.5% auto auto; --key1: #ffe128; --pin2: 87.1% auto auto 40.4%; --key2: #28c8ff">

![The plain north of the shrine on a 21:9 screen: a ruin on the left, cliffs on the right and a stone post in front. An outline marks the 4:3 picture in the middle; the left edge of the plain and most of the cliffs lie outside it.](../assets/media/docs/learn/widescreen.webp)
<svg viewBox="0 0 1288 551" aria-hidden="true">
<g><rect x="276" y="4" width="736" height="543"/><path d="M960 60L1012 60"/><circle cx="1012" cy="60"/></g>
<g><path d="M600 480L138 400 M600 480L1150 400"/><circle cx="138" cy="400"/><circle cx="1150" cy="400"/></g>
</svg>

- Original 4:3 picture
- Added at the sides

<figcaption markdown>

The same view drawn at 4:3 fits the outline exactly. Everything outside it is what a 21:9 screen adds.

</figcaption>
</figure>

On the Display tab (see [Display](options.md#display)):

| Option | What it does | Starts at |
|---|---|---|
| Screen Aspect Ratio | 4:3 (original), with bars at the sides, or Wide | Wide |
| Reminiscence in 4:3 | Reminiscence keeps the 4:3 picture, with bars, like an old film | On (original) |
| HUD Position | How far the gauges in the corners move out toward the sides of a wide screen; 0% leaves them where the 4:3 picture has them | 100% |
| HUD Size | The gauges and the Time Attack timer, 50% to 150% | 100% |

On the Graphics tab, **Game Over Images** set to Re-rendered shows a sharp picture of the colossus behind the
game-over screen, as wide as the screen; Original shows the low-resolution picture, stretched.

What stays faithful: 4:3 draws the original picture, unchanged.

## A sharper picture

On the Graphics tab (see [Graphics](options.md#graphics) and [Texture enhancements](options.md#texture-enhancements)):

| Option | What it does | Starts at |
|---|---|---|
| Render Scale | The 3D view's resolution against the window, 50% to 200%. Above 100% it is drawn larger and filtered down, which smooths jagged edges | 100% |
| Anti-aliasing | FXAA (fast, a little softer) or SMAA (keeps more texture detail), over the finished picture, menus and text included | Off (original) |
| Texture Filtering | Sharp keeps distant ground and walls sharp at a higher resolution; Original picks their detail for the PS2's own resolution, so they blur | Original |
| Anisotropy | 2× to 16×: ground and walls seen at a slant shimmer less. Needs Sharp | Off (original) |
| Texture Upscale | Enlarges the game's own textures as they load, where no texture pack replaces them: xBRZ 2× to 6× keeps edges crisp, Lanczos 2× or 4× is smooth and close to the original look. Menus and text keep theirs | Off (original) |

<figure id="texture-filtering" class="aom-panels" data-zoom="1932" markdown style="--ratio: 644 / 362; --columns: 1; --shown: 644px">

-   **Original**

    ![The patterned stone floor of the shrine running away from the camera. Its carved lines are blurred, more so further away.](../assets/media/docs/learn/filter-original.webp){ style="object-fit: none" }

-   **Sharp**

    ![The same floor with its carved lines clearly drawn, and a fine grain over them.](../assets/media/docs/learn/filter-sharp.webp){ style="object-fit: none" }

-   **Sharp, with 16× Anisotropy**

    ![The same floor, almost the same as with Sharp alone, with slightly calmer grain in the distance.](../assets/media/docs/learn/filter-sharp-16x.webp){ style="object-fit: none" }

<figcaption markdown>

The shrine's floor seen at a slant in a 4K window, cut out at full size; the large view shows more of it. Sharp brings the
carved lines out. 16× Anisotropy changes little in a still picture: it only calms the fine grain further away. In a
smaller window the difference is smaller.

</figcaption>
</figure>

The **Ultra** preset sets Render Scale 200%, SMAA, Sharp filtering and 16× Anisotropy. On the General tab (see
[General](options.md#general)), **Interface Style** set to HD, where it starts, draws buttons, windows and gauges sharp
at any resolution. Menus, subtitles and hints are always drawn from a font, sharp at any resolution. **Map** set to HD,
where it starts too, shows a map and clouds redrawn in detail by Sad Origami. A [texture pack](#texture-packs) that
replaces the same pictures wins over it.

What stays faithful: the Original preset draws the 3D view at the window's resolution with every enhancement off, and
Interface Style and Map set to Original use the game's own pictures.

## Increased draw distance

The original loads the land a set distance around the hero; past the haze it shows simple stand-ins for the distant
land. Here more of the land loads, and the haze moves out with it.

<figure id="terrain-distance" class="aom-panels" data-zoom="1440" markdown style="--ratio: 960 / 536">

-   **Near (original)**

    ![A green valley with a rock spire and a small shrine before a long cliff. The cliff is a pale, smooth shape washed out by haze.](../assets/media/docs/learn/terrain-near.webp)

-   **Farthest**

    ![The same view. The cliff has its ledges, clefts and rough rock, and more of it stands clear of the haze.](../assets/media/docs/learn/terrain-farthest.webp)

<figcaption markdown>

The same moment at two settings of Terrain Distance, with everything else at its default. On Near, the cliff is one of
the simple stand-ins, pale in the haze; on Farthest, the real cliff is loaded and the haze starts further out.

</figcaption>
</figure>

On the Graphics tab (see [Graphics](options.md#graphics)):

| Option | What it does | Starts at |
|---|---|---|
| Terrain Distance | How far the land loads around the hero in open country: Near (original), Medium, Far, Very Far, Farthest. The haze always follows it | Far |
| Terrain Detail | How far around the hero the ground keeps its detailed shape, so that distant hills change shape less visibly as you ride in: Low (original), Medium, High, Very High, Ultra | High |
| Far Glare | The sun's glare falls on the extra land as it fell on the original's distant scenery. Needs Terrain Distance above Near | On |

What stays faithful: at Near and Low, the land, the haze and the stand-ins are the original's.

## Blended scenery

The original swaps a piece of land or scenery for a more detailed or a simpler one in a single picture as you travel,
which shows as a jump. **Detail Cross-Fade**, on the Graphics tab (see [Graphics](options.md#graphics)), blends the two
over half a second, and does the same for what appears or vanishes. It starts On.

What stays faithful: Off changes them at once, as the original does. In split-screen co-op they always change at once.

## Thicker colossus fur

The original draws a colossus's fur as three thin layers of hair, one over the other. Up close, or seen along the
skin, they show as three sheets. **Colossus Fur**, on the Graphics tab (see [Graphics](options.md#graphics)), has two
choices:

- **Original**, where it starts: the three layers.
- **Enhanced**: eight layers of finer strands that run through from one to the next, on every colossus and on a mod's
  colossus whose fur is built the same way.

<figure id="colossus-fur" class="aom-panels" markdown style="--ratio: 760 / 700">

-   **Original**

    ![Grey fur on Malus, close up. The strands are broken into rows of short dashes, one row behind the other.](../assets/media/docs/learn/colossus-fur-original.webp)

-   **Enhanced**

    ![The same patch at the same moment. The rows are gone: the strands run through as longer hairs, in deeper locks.](../assets/media/docs/learn/colossus-fur-enhanced.webp)

<figcaption markdown>

The same patch of Malus's fur with the two choices of Colossus Fur.

</figcaption>
</figure>

Enhanced is heavy on the graphics card, most of all when fur fills the screen, as it does while you climb. Of the
presets only Ultra turns it on. It can be changed in the pause menu's Options too.

- The fur over a glowing weak point looks as in the original, so that the mark shows through.
- On Celosia, thin jagged scraps can show at two seams when the camera is very close.

What stays faithful: Original draws the fur as the PlayStation 2 did. What can be climbed is the same in both.

## Soft shadows

In the original, a shadow's edge is equally sharp wherever it falls. Here it is sharp where the shadow touches what
casts it, such as a foot on the ground, and grows softer the further the shadow falls, as under a real sun.

<figure id="soft-shadow-pair" class="aom-panels" markdown style="--ratio: 800 / 450">

-   **Off (original)**

    ![Wander stands on pale sand and his long shadow falls to the right, with a crisp outline from his feet to its end.](../assets/media/docs/learn/shadow-sharp.webp)

    The edge is sharp all the way.

-   **On**

    ![The same view. The shadow leaves his feet crisp and spreads into a soft blur at the far end.](../assets/media/docs/learn/shadow-soft.webp)

    Sharp at his feet, soft at the far end.

<figcaption markdown>

One held moment with soft shadows off and on.

</figcaption>
</figure>

It is on from the start and has no line in Options: `shadow_soft` and `shadow_softness` in the settings file turn it
off or change how soft it gets (see [Soft shadows](options.md#soft-shadows)).

What stays faithful: with `shadow_soft` at `0`, the edge is the same everywhere. The presets leave this setting alone,
Original included.

## Texture packs

New surfaces for the Forbidden Lands, made by players. **Texture Pack**, on the Graphics tab (see
[Texture enhancements](options.md#texture-enhancements)), lists the packs installed; Off, where it starts, keeps the
game's own textures.

- **Add from File**, in the button line once the option is open, takes a pack as a `.zip` of any size and puts it in
  use. The pack gets the archive's name. Adding one with a name the game already has asks before it replaces the old
  one, which stays until the new one is complete. **Cancel**, at any step, adds nothing: the pack in use before stays in
  use, and one that was to be replaced is still there. The same holds when there is not enough free space.
- Any usual `.zip` works, however it was packed: Deflate, Deflate64, BZip2, LZMA, XZ, PPMd or Zstandard. BZip2 and
  above all PPMd take many times as long as Deflate to unpack. A `.zip` with a password or in several parts, a
  `.7z` and a `.rar` are not read, nor is a file that takes more than 256 MB of memory to unpack; the game says which it
  is. Pack those again as one `.zip`, with Deflate.
- **Remove**, shown while a pack is chosen, takes that pack out of the game and frees its space.
- A pack made for PCSX2 for SCES-53326 works out of the box: PNG or DDS pictures, named as PCSX2 names them, in any
  folders inside the `.zip`. Only those pictures are added; a texture dump packed beside `replacements` is left out.
- A pack can also be put in place by hand: a folder in `texture_packs`, in the folder that holds `game_data`, normally
  the game's own (see [Where it is](saves.md#where-it-is)). Its name is what the option lists. Its pictures sit in it,
  in `SCES-53326/replacements` or `replacements` inside it, or one folder further down.
- A change applies at once, after a short pause. No preset changes it.
- A pack is prepared once, before you play with it: the game makes smaller copies of its compressed DDS pictures for
  surfaces seen from afar, which keep a large pack fast and distant surfaces calm. A popup shows the step, a bar and the
  count: over Options when you choose or add the pack, or over the title menu for a pack that is new or has changed
  since. It takes a minute or so on most computers, longer on a phone. DDS pictures that hold their own mipmaps, down
  to about 32 pixels or less, are used as they are: a pack of only those has nothing to prepare.
- Many phones have a graphics chip that cannot read DDS pictures. There the preparation converts every one of them, once,
  to a format of the same size that the chip does read, so a large pack fits in memory and all of it is drawn. This takes
  longer, a few minutes for the largest packs, and the converted pictures need more room than the pack's DDS pictures:
  up to a third more. The game says how much free space it needs if there is too little.
- **Cancel** leaves the pack out of use: from Options the game goes back to the pack in use before, and from the title
  menu Texture Pack is turned off. The pack itself stays, without the copies made so far; choose it again to prepare it
  from the beginning. Without the free space for the copies the pack is in use all the same, but the game may run slower.
- The copies stay in the pack's folder, in `.prepared`, take up to about a third of the size of those pictures, or more where they are converted, and go
  when the pack is removed; the pack's own files are never changed.
- Where the pack has no picture for a texture, Texture Upscale applies, or else the game's own texture.
- A pack can use up to 2048 MB of video memory, and textures past that draw as the originals. `texture_pack_vram` in
  the settings file changes the amount.

Mods can bring textures of their own, drawn over the pack's: see [Replacing the game's files](../tutorials/replacing-assets.md#textures).

## Multi-language support

**Language**, on the General tab (see [General](options.md#general)), offers English, French, German, Italian, Spanish
and Japanese, and starts at the system's language. The European release has the first five; Japanese is new. Menus,
subtitles and hints are drawn from a font, sharp at any resolution. In Japanese the title screen shows a redrawn
Japanese logo, in both Interface Styles; a [texture pack](#texture-packs) that replaces the title logo wins over it.

| Option | What it does | Starts at |
|---|---|---|
| Subtitle Size | Subtitles and Dormin's words, 40% to 150% of the original text | 90% |
| Hint Size | Hints, tutorials and item captions, 40% to 150% of the original text | 100% |
| Subtitle Font | The lettering of subtitles, Dormin's words, captions and the END at the very end: Macondo, Almendra, Lato, then each font you add, by name | Macondo |

Each language is a text pack with its own font, in `assets/text` beside the game. Mods can rewrite any line of the
game's text, in any of the six languages: see [text.set](../reference/api/interface.md#text-set).

### Subtitle font

The European release letters its subtitles in Papyrus, a commercial font the game cannot include. **Subtitle Font**
offers three free fonts in its place: Macondo, calligraphy close to the original's lettering; Almendra, another
calligraphy; and Lato, plain and easy to read.

It also lists every font you add yourself, Papyrus included, after Lato: by the font's own name, with the file's name
added when two share it.

- **Add from File**, in the button line once the option is open, takes a `.ttf`, `.otf` or `.ttc` file of up to 64 MB and
  puts it in use. A file that is not a font the game can read is refused. Adding one with a file name the game already
  has asks before it replaces the old one.
- **Remove**, shown while a font of yours is chosen, deletes that font from the game and goes back to Macondo.
- A font can also be put in place by hand: its file in `fonts`, which the game makes when it starts, in the folder that
  holds `game_data`, normally the game's own (see [Where it is](saves.md#where-it-is)). It is listed the next time you
  open Options. On Android, `fonts` in the app's shared folder, `Android/data/com.cylfox.awakeningofmono/files`,
  reachable from a computer over USB, is read as well, and Remove deletes the font from both.

A file put there by hand that cannot be read is not listed. If the font you chose is later missing, Options says so and
the text is drawn in Macondo, and so is a line holding a letter the font lacks. Japanese keeps its own font, whatever
the choice. Menus, plated hints and alerts keep the menu font.
