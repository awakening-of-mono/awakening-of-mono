# Changelog

Each release has one section here. Its text becomes the release notes. Versions follow
[Semantic Versioning](https://semver.org). Changes to the mod API are listed in
[API changes](docs_site/docs/reference/api_changes.md).

## [Unreleased]

### Enhancements

- Updates from inside the game: the title menu says when there is a new version, shows what's new, and downloads and installs it when you choose to. The game asks GitHub once at each start; **Check for Updates** in Options turns that off. The [privacy page](PRIVACY.md) says what it sends.
- Back on the title screen's main list asks whether to exit the game
- Texture packs: large packs run much faster and look calmer in the distance. A pack without its own mipmaps is prepared once, with a progress window, before its first use
- Less processor work near large colossi, for effects and for texture uploads, which helps handhelds and slower computers most
- Android: faster collision maths, most noticeable near large colossi
- Map: the map, its paper and its clouds show in new, detailed pictures by Sad Origami. Options, General, **Map** switches back to the original
- In Japanese, the title screen shows the game's name in Japanese
- Subtitle Font: add your own font with **Add from File**, and take it out again with **Remove**
- Android: your saves, settings, records, photos, fonts, texture packs and mods can be copied in and out with the system's Files app
- New Game+: New Game can carry over the health, grip, items, Time Attack and skins of a finished save, on either difficulty. **New Game+** in Options turns it off
- A new secret achievement
- Stats: a new window under Bonus Material and in the pause menu counts what you do across every save: distances, climbs, arrows, deaths and how often each colossus fell. Counting starts with this version; **Stats** in Options turns it off
- For mod makers: each release now has the [Blender add-on](docs_site/docs/authoring-blender.md) and a [VS Code extension](docs_site/docs/getting-started/vscode.md) to download next to the game
- Button Icons: choose in Options, Controls, which controller's buttons the menus and hints show. Auto, the default, follows the controller you use
- The sword now rests in its sheath while you hold the bow, another item or nothing at all. Options, General, **Sword in Sheath** switches back to the original
- Less work for the main processor core near large colossi: characters are animated on spare cores, and collision checks cost less
- Windows: the game needs less of the processor, about 8% less on its main core
- Co-op: when your partner has your horse, your whistle calls the free horse

### Fixes

- Android: fixed the black screen after choosing the game file or returning to the game, and a valid copy refused on newer Android versions
- Android: the game stays in landscape when the phone is held upright
- Android: the system bars no longer stay on screen after coming back from another app
- Match Screen and Unlimited no longer drop to 60 pictures a second when the graphics card can make more, but not one for every refresh of the screen
- Android: the game now starts on phones where it always said that system memory was in the way
- Android: the game now starts on more devices where the message about system memory came back after every restart, and says whether a restart can help
- Android: fixed a crash soon after the start on some phones with a Mali graphics chip
- Controllers in XInput mode (ROG Ally, GameSir, 8BitDo and others) work on Windows, and a button that Steam also sends as a key counts once in menus
- HUD: the health bar, weapon icon and colossus's bar stay in their corners on wide screens, however long the health bar is
- Texture packs and mods: **Add from File** now opens a `.zip` packed with Deflate64, BZip2, LZMA, XZ, PPMd or Zstandard, and says so when a file is packed in a way the game cannot read instead of calling it damaged
- Trees no longer flicker between the original and the replaced leaves with a texture pack
- Windows: on a display with scaling above 100%, the game now draws at the display's real resolution instead of a smaller picture stretched to fit
- Title: the old 2005 copyright line no longer flashes up when entering or leaving Options
- Co-op: Quadratus and Hydrus no longer stay on a black screen in Boss Rush, Time Attack or after a retry
- Co-op split screen: fog, shadows, mist, arrow trails and water seen from below no longer flicker or change with where the other player looks
- **Still When Down** also covers the collapse after a colossus falls: Wander no longer slides down a slope while he lies there, most visible in Boss Rush
- Vulkan: fixed undrawn or missing pictures that could show as flicker, mainly on screens above 60 Hz
- Map: icons no longer disappear near the sides on wide screens
- Fixed a crash in the final cutscenes with the big head on
- Touch and mouse: on screens faster than 60 Hz, a tap or click in a menu is no longer lost
- Frame rate Unlimited or Match Screen no longer makes the game far slower than 60 on a computer that cannot keep up, most of all in co-op
- Playing as Mono: in the cutscenes the sword goes into its sheath, her hands meet the arrow and the captain's sword, and her dress no longer stands up when she lies down
- Co-op: Pelagia's lily pads no longer flicker when only one player looks at them
- Time Attack: the HUD no longer jumps toward the middle of a wide screen when a colossus is hit
- The ending: Dormin's eyes show while you control it
- Subtitles no longer freeze the game for a moment when a new line appears, most noticeable at high resolutions
- Striking a fallen colossus with the sword no longer keeps Wander from collapsing and the game from going on
- Mods: a mod that still has to be built from your copy of the game says so on the Mods page, instead of showing errors
- Aiming the bow up or down: Wander's body and bow no longer jump while he draws
- Fixed the ground missing near the fruit trees at the Western Cape, where Wander and Agro fell through the world
- Ambient sound changes with the ground you stand on, as on the PlayStation 2; the storm at the Broken Seal is heard again
- Co-op: the game no longer freezes when both players pray at a shrine, and a save that fails no longer destroys the old one (#111).
- Texture packs: grass, leaves and the map no longer turn black on phones that cannot read the pack's compressed textures, nor with BC1 textures on Vulkan
- Camera: while climbing some colossi, the camera's resting direction follows the body part it is meant to follow
- Android: large texture packs fit in memory on phones whose graphics chip cannot read DDS pictures, instead of showing only part of the pack. The game converts the pack once, with a progress window
- Photo mode and the photo album: the menus are no longer stretched or cut off with a 4:3 picture on a wide screen, or missing at a low Render Scale (#122)
- Menus: the mouse and touch now hit what they are on when the picture has black bars (4:3 on a wide screen, or a tall window), and a click on a bar does nothing
- Riding into a new area no longer makes the game hang for a few frames when its files are on a slow disk (#130)
- Co-op: either player can ride any horse, and a horse carries only one player at a time
- Android: the touch controls show on phones whose fingerprint sensor counts as a controller (#135)
- Android: Match Screen no longer holds back in-between pictures after a load because of false GPU times, and the performance overlay no longer shows them
- The grouped Item menu no longer flashes the original list while it closes (#134)
- With Grouped Item Menu off, the Item list also shows the restored items and those carried over from the other difficulty (#132)
- Wander's cloak no longer flaps while he sits in the shrine (#133)
- The grouped Item menu with every item no longer lies under the button line
- Android: riding into a forest with Terrain Detail on slows the game down less
- Fixed a crash or white screen after skipping the opening in New Game+, or on returning from a colossus, when you owned an item Dormin had not spoken about yet (#131)
- The Whistling Arrow's text in the Item menu says that it has to be selected as the weapon, and no longer that it draws animals
- Android: co-op no longer crashes when the second player appears, on devices that place the game's memory at another address

## [1.0.0] - 2026-12-25

A native, open-source port of the PlayStation 2 *Shadow of the Colossus* for Windows, Linux and Android. It runs the original game's own logic, with enhancements and extras on top.

### Enhancements

- Unlocked frame rate
- Widescreen
- Render scale, SMAA/FXAA, anisotropic filtering and texture upscaling
- Longer draw distance and more terrain detail
- Texture packs (PCSX2 packs work out of the box)
- Modern controls, custom bindings, mouse and keyboard, and touch
- Six languages, with subtitle size and font options
- Debug tools, original and new

### Extras

- Play as Mono
- Split-screen co-op
- Achievements: the 31 from the PS3 release, plus 16 new secret ones
- Restored items: the Mask of the Titans and the Eye of the Colossus
- Boss Rush: all 16 colossi back to back, solo or co-op
- Records: Time Attack bests, fight times and Boss Rush runs
- Photo mode and gallery
- Skins for Wander and Mono
- Mods, with a Lua API that hooks into the game's own functions

### Expect some bugs

There are still things to polish. If you find a bug, please [report it](https://github.com/awakening-of-mono/awakening-of-mono/issues/new/choose).

- Tested on Windows and on one Android device (Retroid Pocket 6). Linux has only been run under WSL
- Android is experimental. Save before you switch apps: the game can come back to a black screen and stop
- On Android 16 you may have to restart the device to start the game

### Links

- Website: <https://awakeningofmono.org>
- Docs and mod API: <https://docs.awakeningofmono.org>
- Mods: <https://gamebanana.com/games/26776>
- Questions: <https://github.com/awakening-of-mono/awakening-of-mono/discussions>
- Discord: <https://discord.gg/cxHx6m6aqU>
- Subreddit: <https://reddit.com/r/awakeningofmono>
- Source code: <https://github.com/awakening-of-mono/awakening-of-mono>
