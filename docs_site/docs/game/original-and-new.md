# What is the original game and what is new

Awakening of Mono runs the original game's own code, rebuilt function by function from the European PlayStation 2
release. A PC has none of the console's chips, so the parts of the game that spoke to them directly are replaced by
PC code that does the same job. On top of that come the PC's own additions, and nearly all of them can be turned off.

This page says which is which.

## In numbers

<!-- Measured 2026-12-02: the tracking database's counts; grep -rhoE "// Host equivalent of \w+" src | sort -u;
     find src -name "*_backend.h"; ls src/link/bridges; grep -rh "// UPGRADED:" src (mods lines apart, banner block
     per line); grep -rh "// RETAIL-UPGRADE:" src. -->

| | |
|---|---|
| Functions rebuilt from the game's own code | **7,909** |
| ... in GAMECORE, the game itself | 3,860 |
| ... in MANAGER, the engine | 3,002 |
| ... in KERNEL, the system | 973 |
| ... in the sound driver, which ran on the console's second processor | 60 |
| ... in a lighting tool from a demo build, in the debug tools only | 14 |
| Functions at the console's edge written as PC equivalents | 156 |
| Files of PC code standing in for the console, or adding to the game (`*_backend.h`) | 248 |
| Files joining the game's modules together (`src/link/bridges/`) | 64 |
| `UPGRADED` lines for PC additions, each behind a setting (hook lines apart) | 198, on 39 setting names |
| Functions of the game those lines change | 141 |
| Functions rebuilt from the retail release where it differs from an earlier build | 2,730 |
| Functions a mod can hook | 7,561 |

## The rule

The project's rules, in short (the full text is in [The rules](../contributing/rules.md)):

- **The game's logic comes from the game's code.** Every function, constant and offset is read from the original
  program. What cannot be read from it is not made up; a function that cannot be finished is left out, with the
  reason recorded.
- **Only the console is replaced.** Its hardware (graphics, sound, the video decoder, the disc drive, the memory card,
  the controllers) and the way it ran the game's threads and joined its modules get PC equivalents. Those live in
  files named `*_backend.h`, in the bridges under `src/link/bridges/`, and in the thread code that runs the game's
  threads as fibers. Everything above them is the game's own logic.
- **A PC addition never replaces the original.** Where one changes a function of the game, it does so only while its
  setting is on, so the original path still runs with it off. The comment above the function then carries
  `// UPGRADED: <setting> -- <what changes>`, naming the setting.
- **The European retail release is the target.** Much of the code was first rebuilt from an earlier, preview build of
  the game. Each function that differs in the retail release was rebuilt again from the retail one and carries
  `// RETAIL-UPGRADE:`.

## What the PC does in place of the console

### Graphics

**On the PS2.** The game builds display lists: packets of drawing commands and vertices. The console's DMA sends
them to the Graphics Synthesizer, and small programs on a vector unit (VU1) turn and light the models on the way.
The picture is drawn into a frame 512 × 448 pixels in size.

**Here.** The game's own display-list code still builds the same packets, and still hands them over in `iosDlSwap`
<a class="aom-src" href="aom-src:src/kernel/render/ios_dl.h#iosDlSwap" title="The source on GitHub" aria-label="Source"></a>.
PC code reads them and draws them on the graphics card through bgfx, with Direct3D 11, Vulkan or OpenGL. The work
of the vector unit's programs is done by PC code that reads the same packets.

- **For players:** the game draws at the window's size instead of 512 × 448. Render Scale, Anti-aliasing, Texture
  Filtering, Anisotropy, the texture packs and the Renderer ([Options](../play/options.md#graphics)) change only this
  layer, not the game.
- **For modders:** the game's code still works in its 512 × 448 frame; each draw is scaled as it is drawn. The
  drawing functions of the game can be hooked. The PC code below them cannot: to change what is drawn, hook the game
  function that asks for it.

<figure id="resolution" class="aom-panels" markdown style="--ratio: 520 / 320; --shown: 520px">

-   **448 lines**

    ![Mono's head and shoulders on the altar, blurred, with stepped edges.](../assets/media/docs/learn/lines-448.webp)

-   **The window's size**

    ![The same view, sharp, with single strands of hair.](../assets/media/docs/learn/lines-window.webp)

<figcaption markdown>

A part of one held moment, drawn by the port with as many lines as the PS2's frame, 448, and at the size of a
1920 × 1440 window. Both are the port; neither is a picture from a PS2.

</figcaption>
</figure>

### Timing

**On the PS2.** The game advances once per video field, 1/50 s or 1/59.94 s, paced by the television.

**Here.** A clock running at the console's field rate decides when the game advances, always in whole ticks (see
[One frame](tick.md)). A screen faster than the game is shown pictures in between, drawn through a camera and models
blended between the last two ticks. The European release asks at the start whether to play at 50 Hz or 60 Hz; here
that screen is not shown and the game runs its 60 Hz mode.

- **For players:** Frame Rate Limit and VSync in [Options](../play/options.md#frame-rate-and-vsync) change how many
  pictures are shown, never how fast the game runs.
- **For modders:** the pictures in between are made by PC code alone and write nothing into the game's memory.
  `on_tick`, hooks and the game's own code run once per game tick, whatever the display rate.

### Sound and movies

**On the PS2.** A sound driver runs on the console's second processor, the IOP, and plays the game's samples on the
SPU2 sound chip, which decodes them and adds their envelopes and reverb.

**Here.** The sound driver is rebuilt from its own code like the rest of the game, and runs on the game's clock. The
SPU2 is PC code that follows the chip's rules (its sample decoding and interpolation, its envelopes, its reverb),
mixes at 48 kHz and plays through the system's sound device. The movies are played the same way: the game's own
movie code runs, and PC code takes the place of the console's video decoder chip.

- **For players:** the same music, sounds and movies, from your copy of the game. The volume sliders in
  [Options](../play/options.md#audio) are PC additions.
- **For modders:** a mod's sounds are mixed into the chip's output, and a mod's music plays through the game's own
  music stream, as a disc track does (see [Music and ambient sound](../tutorials/music-and-sound.md)).

### The disc and the memory card

**On the PS2.** Files are read from the DVD through the IOP, and saves are written to a memory card.

**Here.** The game asks for the same files. They come from the copy of the game data made at the
[first start](../play/first-start.md), and no disc drive is waited on. A folder stands in for the memory card: the
game writes the same save files into it.

- **For players:** the game's pictures, sounds and models come from your copy. The text, menus and subtitles in six
  languages, comes with the port, and so do the redrawn buttons and game over images. Saves are in `saves`, ten to a page on ten pages (see [Saves and settings](../play/saves.md)).
- **For modders:** a mod can replace the game's files as they are loaded (see
  [Replacing the game's files](../tutorials/replacing-assets.md)).

### Controllers

**On the PS2.** The game reads a DualShock 2 through the IOP into its pad record.

**Here.** The PC reads any controller, the keyboard and the mouse, and writes the pad record in the DualShock 2's
form. A key is bound to an action, not to a button, and presses the button that the game's own button layout gives
that action.

- **For players:** any controller, or the keyboard and mouse; Bindings, Vibration and Controller Light in
  [Options](../play/options.md#controls).
- **For modders:** the game's code always sees a DualShock 2, whatever is plugged in.

### Threads, scripts and the modules

**On the PS2.** The console's kernel switches between the game's threads by priority, and an interrupt can stop a
thread anywhere. The game is three programs (KERNEL, MANAGER, GAMECORE) that the console links together in memory as
it loads them, and their data holds the addresses of code: tables of callbacks, and script entry points found by
name.

**Here.** Each of the game's threads, and each script object's thread, is a fiber: it runs until it waits or yields,
and nothing interrupts it in between. The three programs are built into one, and a registry of the game's functions
and the bridges turn each code address in the game's data into the rebuilt function at that address. The game's
memory keeps the console's addresses.

- **For players:** nothing to see.
- **For modders:** a game value is at the address the game's code uses for it, which is what [cells](../reference/data/cells.md)
  and struct views read. A function marked *may yield* in the [hookable functions](../reference/functions/index.md)
  can pause and let another thread run, which is why `game.call` refuses it.

## What the PC adds

### Changes inside the game's code

These change a function of the game, each only while its setting is on. The setting is the name in the settings file,
`aom_settings.ini` (see [Saves and settings](../play/saves.md#editing-the-settings-file)); most also have a row in
Options.

| Setting | In Options | What it changes |
|---|---|---|
| `coop`, `coop_split_render`, `coop_friendly_fire` | Co-op on the title screen | A second player with a horse and a camera, on a split screen ([Co-op](../play/extras.md#co-op)) |
| `player_character` | The character asked at New Game | [Playing as Mono](../play/extras.md#playing-as-mono) |
| `boss_rush` | General: Boss Rush | [Boss Rush](../play/extras.md#boss-rush) |
| `colossus_records` | General: Records | The [Records](../play/extras.md#records) page |
| `stats` | General: Stats | The [Stats](../play/extras.md#stats) window |
| `restored_items` | General: Restored Items | The [restored items](../play/extras.md#restored-items) and stronger masks |
| `new_game_plus` | General: New Game+ | Keep Progress From at New Game ([New Game+](../play/extras.md#new-game)), and carried items of the other difficulty in the grouped Item menu |
| `skins` | Settings file only | The [Skins](../play/extras.md#skins) row in the pause menu |
| `photo_album` | Settings file only | The photo album in the Gallery, and Photos in the pause menu |
| `item_menu` | General: Grouped Item Menu | The pause Item menu, grouped |
| `menu_fade` | General: Menu Fades | Lists fade out and in |
| `title_exit` | Settings file only | Back on the title screen's main list asks whether to exit the game |
| `pause_load` | General: Load from Pause Menu | Load in the pause menu |
| `options_ui` | Settings file only | The tabbed Options menu in place of the original one |
| `pc_save_ui` | Settings file only | The save screens speak of saves, not a memory card, with pages |
| `gallery_classic` | Settings file only | Off: the Gallery keeps the menu's music and has no slideshow. On is the original |
| `display_options` | Settings file only | Off: the original Options menu has no screen-ratio and progressive rows. On is the original |
| `text_language` | General: Language | Movies' sound follows the language chosen in Options |
| `control_style` | Controls: Control Style | Original, Modern or Custom buttons |
| `cam_no_recenter` | Controls: Camera Recentering | The camera stays where the right stick left it |
| `cam_turn_with_colossus` | Controls: Turn with Colossus | On by default: the camera turns with the colossus the hero is on |
| `cam_aim_turns_player` | Controls: Aim Follows Camera | The bow and the raised sword aim where the camera looks |
| `aim_right_stick` | Controls: Aim Stick | The right stick aims |
| `cam_swap_invert` | Settings file only | The camera options' Normal moves the view as modern games do, and Reverse as the PS2's Normal did |
| `autofit` | Display: Screen Aspect Ratio | A wide window shows more to the sides |
| `terrain_far` | Graphics: Terrain Distance | More land streams in around the hero |
| `terrain_detail` | Graphics: Terrain Detail | More of the ground keeps its detailed shape |
| `terrain_fade` | Settings file only | The extra land fades in |
| `far_tint` | Graphics: Far Glare | The sun's glare on the extra land |
| `scenery_fade` | Graphics: Scenery Fade-In | Scenery streamed in during play fades in |
| `lod_crossfade` | Graphics: Detail Cross-Fade | Land and scenery blend between their detailed and simple versions, and as they stream in and out |
| `particle_lag_smooth` | Graphics: Steady Fog | Fog and dust that follow the camera keep up with it |
| `motion_blur` | Graphics: Motion Blur | Off: no blur. On is the original |
| `shadow_follow_sun` | Graphics: Colossus Shadows | A colossus's shadow falls away from the sun |
| `shadow_distance_fade` | Graphics: Colossus Shadow Fade | Shadows lighten the further they fall |

Of the other seven names, two mark PC code rather than the game's: `sprite_remaster` (General: Interface Style) and
`gameover_images` (Graphics: Game Over Images) draw the game's own pictures sharper. The last five are not settings of
their own: the 50 Hz screens that are never shown (`no_50hz`), text the port draws itself, such as its credits at the
end of the staff roll (`font text`), the haze that follows Terrain Distance (`fog_far`), online play, which is not
finished (`online`), and [a secret](../play/extras.md#a-secret).

### Additions beside the game's code

Other additions change no function of the game, so they carry no marker, though each has a setting. These are
Render Scale, Anti-aliasing, Texture Filtering, Anisotropy, the texture packs, smooth shadows and haze, soft
particles, fog blending, the HD map, Colossus Fur, colossus eye glow, Frame Rate Limit and VSync, the Renderer, the volume sliders, Bindings and
the Controller Light, photo mode, the [achievements](../play/extras.md#achievements), and the cape kept out of the
hero's body.

### Mods

Every hookable function of the game has one more line, a hook marked `// UPGRADED: mods`. It does
something only when a [mod](../play/mods.md) hooks that function.

## What stays the original's

Everything else: the rules the game plays by. Climbing and the grip gauge, the colossi and the scripts that run them,
damage and weak points, Agro, the world and how it streams, the story and its scenes. The scripts and all of the
game's data are read from your copy of the game.

To play as the PS2 game played, choose **Original** for the Graphics Preset and the Control Style, and the choice
marked **(original)** for the other options (see [Options](../play/options.md)). With every setting in the table above
at its original choice, each changed function runs its original path. The few changes with no switch remain, such as
the missing 50 Hz screens and the port's credits.

## What hooks see

- Hooks attach to the game's own functions: the [7,561 hookable functions](../reference/functions/index.md). The
  PC code that stands in for the console has none.
- A hook sees a function as its settings leave it. In co-op, player 2's hero, horse and camera run the same functions
  as player 1's, so a hook on one of them runs for both players.
- A function whose source shows `UPGRADED` lines changes only while their settings are on; with them off it is the
  original function.
