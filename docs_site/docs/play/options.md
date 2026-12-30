# Options

Options opens from the title screen and from the pause menu. It has tabs for General, Controls, Graphics, Display
and Audio, and one more for player 2's controls in co-op. Each option says under it what it does and what it
starts at; **(original)** marks the choice that plays as the original game. The Restore Defaults button puts a whole
tab back, and **Report a Problem** opens a [report form](crash-reports.md#reporting-anything-else) on GitHub.

These are the options most worth knowing. Every option is also kept in the settings file, `aom_settings.ini`, with
a line describing it (see [Saves and settings](saves.md)).

## Frame rate and VSync

On the Display tab.

| Option | Choices | Starts at |
|---|---|---|
| Frame Rate Limit | 30 FPS, 60 FPS, Match Screen, Unlimited | Match Screen |
| VSync | Off, On | On |

The game itself always runs at the same speed; these only change how many pictures it shows.

- **60 FPS** is the original's rate. In heavy scenes it can vary; **30 FPS** holds a steady rate instead.
- **Match Screen** shows one picture per refresh of the screen. On a screen faster than 60 Hz the pictures in
  between are made by smoothing the motion between the game's own steps.
- **Unlimited** shows as many pictures as can be drawn, smoothed the same way. With VSync On it is the same as Match
  Screen.
- **VSync Off** shows each picture as soon as it is ready, which can tear; a timer then keeps the limit.

## Graphics

**Preset** sets the Graphics tab at once: **Original** (every enhancement off, as the game first looked),
**Enhanced** (the recommended enhancements, where the game starts) and **Ultra** (Render Scale 200%, terrain and fog
at their maximum, SMAA, Colossus Fur Enhanced, the other enhancements on; it needs a powerful device). Ultra leaves Colossus Shadows and
Colossus Shadow Fade as they are. Changing any option afterwards selects
**Custom**. A preset also sets two options of other tabs, Turn with Colossus and Still When Down: Original turns them
off, the others on. No preset changes Texture Pack, Texture Upscale, Game Over Images or the
[soft shadows](#soft-shadows).

| Option | What it does | Starts at |
|---|---|---|
| Render Scale | The 3D view's resolution against the window, 50% to 200%. Above 100% smooths jagged edges | 100% |
| Anti-aliasing | Off, FXAA or SMAA, over the finished picture | Off |
| Terrain Detail | How far around the hero the ground keeps its detailed shape, Low to Ultra. Higher values make distant hills change shape less visibly as you approach. Low is the original | High |
| Terrain Distance | How far the land loads around the hero in open country, Near to Farthest; the haze moves out with it. Near is the original | Far |
| Texture Filtering | Original, or Sharp, which keeps distant ground and walls sharp at a higher resolution | Original |
| Anisotropy | Off to 16x; needs Texture Filtering set to Sharp | Off |
| Motion Blur | The smear when the camera moves fast | On (original) |
| Detail Cross-Fade | Land and scenery that switch between detailed and simple versions, or appear and vanish as you travel, blend over half a second. Off (original) changes them at once | On |
| Colossus Fur | Enhanced draws a colossus's fur in more layers of finer strands, so it looks thicker up close; it needs a powerful device. Original keeps the three layers of the PlayStation 2. Of the presets only Ultra turns it on (see [Thicker colossus fur](enhancements.md#thicker-colossus-fur)) | Original |
| Wind Shelter | The wind around the last colossus fades out under a roof or in a tunnel. Off (original) lets it blow there too | On |
| Possessed Eye Glow | In the ending, the possessed hero's eyes glow as a colossus's do. Off (original) lights them like the rest of the face | On |

The Graphics tab also turns on or off the smaller enhancements: smooth shadows and haze, soft particles, fog
blending, cape collision, colossus eye glow, colossus shadows that fall away from the sun and fade with distance,
and sharp game-over pictures. Each line says what it changes.

<figure id="colossus-shadows" class="aom-panels" markdown style="--ratio: 950 / 844; --columns: 2">

-   **Original**

    ![Celosia, a dark armoured colossus on four legs, on pale sand. Her shadow is a few patches right under her head, body and feet.](../assets/media/docs/learn/colossus-shadow-original.webp)

-   **Follow Sun**

    ![Celosia from the same place. One whole shadow of her lies along the sand to the left, out to the picture's edge.](../assets/media/docs/learn/colossus-shadow-sun.webp)

<figcaption markdown>

The two choices of **Colossus Shadows**: straight down as in the original, or away from the sun as every other shadow
falls. A mod put Celosia on open sand for this picture, because the shade or haze of most arenas hides much of the
difference.

</figcaption>
</figure>

### Soft shadows

A shadow's edge is sharp where it touches what casts it and softens the further it falls; in the original it is equally
sharp everywhere. This is not in Options: it is set in the settings file (see [Saves and settings](saves.md)).

| Setting | What it does | Empty means |
|---|---|---|
| `shadow_soft` | `1`: edges soften with distance. `0`: equally sharp everywhere (original) | `1` |
| `shadow_softness` | How fast the edge softens, 0.1 to 10: the apparent size of the light in degrees. The real sun's is about 0.5 | `4.5` |

### Texture enhancements

| Option | What it does | Starts at |
|---|---|---|
| Texture Pack | Replacement textures made by players, added from a `.zip` or removed here; a pack made for PCSX2 for SCES-53326 works out of the box | Off |
| Texture Upscale | Enlarges the game's own textures as they load, where no pack replaces them: xBRZ 2x to 6x keeps edges crisp, Lanczos 2x or 4x is smooth and close to the original look | Off |

With **Texture Pack** open, **Add from File** picks a `.zip` with a pack in it, adds the pack and puts it in use.
**Remove** takes the chosen pack out of the game and frees its space. One pack is in use at a time (see
[Texture packs](enhancements.md#texture-packs)). A change to either option applies at once, after a short pause; a pack
new to the game is prepared first, once, which can take a few minutes.

## Display

| Option | Choices | Starts at |
|---|---|---|
| Display Mode | Window, Fullscreen. <kbd>F11</kbd> or a double-click also switches | Window |
| Screen Aspect Ratio | 4:3, Wide | Wide |
| Reminiscence in 4:3 | Reminiscence keeps the original 4:3 picture, like an old film | On (original) |
| HUD Position | How far the gauges in the corners move toward the sides of a wide screen; 0% is where the 4:3 picture has them | 100% |
| HUD Size | The gauges and the Time Attack timer, 50% to 150% | 100% |
| Player Markers | In co-op, an arrow in each partner's colour shows where they are | On |
| Renderer | Auto, or a fixed one (Direct3D 11, Vulkan, OpenGL, as the system has them). Applies after a restart | Auto |
| Screen Brightness | The original game's brightness setting | |

## Controls

| Option | What it does | Starts at |
|---|---|---|
| Control Style | **Original**: buttons and camera as designed, the camera turning back behind the hero on its own. **Modern**: triggers and shoulder buttons for actions, full control of the camera, and you aim where it looks. **Custom** is your own layout from Bindings | Original (asked at the first start) |
| Bindings | Which button or key does each action, on a controller and on keyboard and mouse | |
| Back Button | Triangle (original) or Circle goes back in menus. Confirm is always Cross; play is not affected | Triangle |
| Button Icons | Which controller's buttons the menus and hints show: Auto (the controller used last), PlayStation, Xbox, Nintendo or GameCube. What each button does stays the same | Auto |
| Vibration | On, Off | On |
| Turn with Colossus | While the hero is on a colossus, the camera turns as the colossus turns. Off (original) leaves that to Camera Recentering | On |
| Controller Light | A controller with a light bar shows its player's stamina in the colour of the stamina circle, pulsing faster as stamina runs low. 0% leaves the controller's own light | 100% |
| On-Screen Controls | Phones and tablets: the controller's buttons on the screen while no controller is connected | On |
| Edit Layout | Phones and tablets: moves and resizes the on-screen buttons and sets their opacity (see [Touch controls](touch-controls.md)) | |
| Touch Vibration | Phones and tablets: a light tick when an on-screen button is pressed | On |

Camera Recentering, Aim Follows Camera and the Back Button are set by Control Style, and each can be changed
afterwards. The tab also holds Mouse Sensitivity, Camera Speed, and the camera's and the aim's directions. Which
controllers work, and the buttons they show: [Controllers](enhancements.md#controllers).

One setting is not in Options, only in the settings file (see [Saves and settings](saves.md)):

| Setting | What it does | Empty means |
|---|---|---|
| `mouse_look` | `1`: the mouse turns the camera directly (see [Mouse look](enhancements.md#mouse-look)). `0`: the mouse pushes the right stick, and the camera turns as the stick turns it. In co-op, `p2_mouse_look` is player 2's | `1` |

## General

| Option | What it does | Starts at |
|---|---|---|
| Language | English, French, German, Italian, Spanish, Japanese | The system's language |
| Subtitle Size, Hint Size | 40% to 150% of the original text | 90%, 100% |
| Subtitle Font | Macondo, Almendra, Lato, then each font you add with **Add from File**, by name (see [Subtitle font](enhancements.md#subtitle-font)) | Macondo |
| Interface Style | HD draws buttons, windows and gauges sharp; Original uses the game's own pictures | HD |
| Map | HD draws the map, its paper and its clouds from pictures Sad Origami made for it, and the icons on it as crisp pixels; Original uses the game's own pictures | HD |
| Skip Intro Logo | Leaves out the publisher screen at start | Off |
| Records, Stats, Achievements, Boss Rush | Turn each [extra](extras.md) on or off: [Records](extras/records.md), [Stats](extras/stats.md), [Achievements](extras/achievements.md), [Boss Rush](extras/boss-rush.md) | On |
| Menu Fades | Lists on the title menu and in Options fade out and in | On |
| Grouped Item Menu | The pause Item menu sorts items into groups, one mask and one cloak worn at a time, each with a description | On |
| Button Legends | The line of buttons, and what they do, at the bottom of menus and popups. Off hides it everywhere; the buttons work the same | On |
| Time Attack Anytime | Praying at an idol in the shrine offers its Time Attack in any game, on the difficulty you are playing. Off (original) offers it only in a game that has been cleared | Off (original) |
| Hanging Sway | While he hangs, Wander swings and settles in the wind as in the original. Off, he hangs lower in the wind than in the original | On |
| Still When Down | Knocked down, dead or collapsed after a fight, Wander lies still where he fell. Off (original) lets him creep across the ground or slide down a slope | On |
| Sword in Sheath | While Wander has another item or nothing in his hands, his sword is seen in its sheath. Off (original), it vanishes and the sheath is empty | On |
| Restored Items | Finishing [Boss Rush](extras/boss-rush.md) unlocks [two items](extras/restored-items.md) the original game never gives | On |
| New Game+ | New Game can [carry over](extras/new-game-plus.md) what you earned in a finished game, to either difficulty. Off (original), a new game always starts with nothing | On |
| Crash Reports | After a crash, the next start offers to report it. No report is ever sent by itself (see [Crash reports](crash-reports.md)) | On |
| Check for Updates | At each start the game looks on GitHub for a new version, and the title menu says when there is one (see [Updating](updating.md)) | On |
| Pre-release Versions | Offers versions that are still being tested too | Off |
| Check Now | Looks for a new version now. Only in Options opened from the title menu | |
| Mods | Opens the [Mods page](mods.md) | |

## Audio

Master, Music, Ambience, Effects and Reverb volume, each 0% to 100%, starting at 100%; and Sound, Stereo or Mono.
