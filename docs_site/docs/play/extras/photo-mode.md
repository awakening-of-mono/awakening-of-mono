# Photo mode

Stop the game during play, move the camera where you like, and save a photo. The photos are kept in an album.

## Opening it

Press **Select** (**Tab** on the keyboard) during play. The game stops on its frame and the camera comes free. Press
it again to close photo mode; the game goes on from the same frame.

Photo mode opens in play and during the game's own cutscenes. It does not open on the title screen, in a menu or the
pause menu, during a fade or a loading screen, in Time Attack, during a [Boss Rush](boss-rush.md), or in
[co-op](coop.md).

## The camera

| Button | Does |
|---|---|
| Left stick | Move |
| Right stick | Look |
| L2, R2 | Down, up |
| L3 | Camera speed: Slow, Normal, Fast |
| Triangle | Preview: hides and shows the panel |
| Square | Save Photo |
| Select | Close |

The camera stays within a distance of Wander, and stops at the ground and at walls; in a cutscene it stays near the
cutscene's own camera. On a keyboard, the legend along the bottom of the screen shows the keys.

## The panel

The panel at the lower right holds the photo's settings on four tabs. L1 and R1 change tab, and the D-pad chooses a
setting. Confirm enters it, Left and Right change it, and Confirm or Back leaves it.

| Tab | Settings |
|---|---|
| Camera | Zoom (0.5× to 4×), Roll, Camera Speed, Aspect Ratio (the screen's, 16:9, 4:3, 3:2, 1:1, 4:5, 9:16, 1.85:1 or 2.39:1) |
| Colour | Exposure, Contrast, Saturation, Temperature, Tint, Filter (None, Black and White, Sepia, High Contrast, Warm or Cold) |
| Lens | Bloom, Fog, Depth of Field, Focus, Vignette, Film Grain |
| Scene | HUD, Wander, Agro and Colossus, each shown or hidden; Photo Size; Preset |

The HUD starts hidden, and Wander, Agro and the colossus shown. **Photo Size** 2× and 4× draw the photo at two or four
times the size and shrink it to the screen's, for finer edges.

**Depth of Field** blurs what is nearer or further away than **Focus**: 1, 2, 3, 5, 8, 12, 20, 30, 50, 80 or 120 m, or
Infinity.

<figure id="photo-focus" class="aom-panels" data-zoom="1500" markdown style="--ratio: 960 / 648; --columns: 3">

-   **Depth of Field off**

    ![Wander close to the camera on a green field, with a tall rock and the shrine's tower behind him. Everything is sharp.](../../assets/media/docs/learn/focus-off.webp)

-   **On, Focus 1 m**

    ![The same view: Wander is sharp, the land behind him is blurred.](../../assets/media/docs/learn/focus-near.webp)

-   **On, Focus Infinity**

    ![The same view: the land is sharp, Wander is blurred.](../../assets/media/docs/learn/focus-far.webp)

<figcaption markdown>

One held moment in photo mode.

</figcaption>
</figure>

## Presets

**Preset** keeps the panel's settings to use again: up to twenty, named Preset 1, Preset 2 and on. Enter it, choose a
preset with Left and Right, and Confirm offers **Load**, **Save as New**, **Overwrite** or **Delete**. A preset keeps
every setting but the four on HUD, Wander, Agro and Colossus. Presets are kept in the settings file.

## Saving

**Save Photo** flashes the screen and saves the picture, without the panel and cut to the Aspect Ratio, as a PNG in
the `Screenshots` folder beside the saves (see [Saves and settings](../saves.md)). Each photo is named by the date and
time it was taken.

## The album

The album has three tabs: **My Photos**, **Favourites**, and **Extras**, the game's own Gallery pictures. **Photos**
in the pause menu opens it on My Photos, and **Gallery** under Bonus Material on the title screen opens it on Extras.

| Button | Does |
|---|---|
| D-pad | Choose a photo; past the edge, turn the page. In full view, the previous or next photo |
| Confirm | View the photo full screen |
| L1, R1 | Change tab |
| Select | Slideshow, a picture every four seconds |
| R3 | In full view, hide the legend and arrows |
| Square | Delete the photo, after a question |
| The legend's Favourite button | Mark or unmark the photo as a favourite |
| Back | Back, then close |

Deleting and favourites work on My Photos and Favourites. The album lists only the photos photo mode saved, not other
pictures put in the folder.

## Turning it off

Both are turned off only in the settings file (see [Saves and settings](../saves.md)): `photo_mode = 0` makes Select
do nothing in play, as in the original, and `photo_album = 0` gives back the original Gallery, with no Photos in the
pause menu.

## For modders

Mods can add filters to the Filter list and presets to the Preset list, and ask whether photo mode is open:
[photo.add_filter](../../reference/api/photo.md#photo-add_filter),
[photo.add_preset](../../reference/api/photo.md#photo-add_preset) and
[photo.is_open](../../reference/api/photo.md#photo-is_open). A mod's preset can be loaded and saved as new, never
overwritten or deleted, and both leave the lists when the mod is turned off. While photo mode is open the game is
frozen, and so is `on_tick`.
