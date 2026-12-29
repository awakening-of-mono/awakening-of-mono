# Changelog

Each release has one section here. Its text becomes the release notes. Versions follow
[Semantic Versioning](https://semver.org). Changes to the mod API are listed in
[API changes](docs_site/docs/reference/api_changes.md).

## [Unreleased]

### Enhancements

- Updates from inside the game: the title menu says when there is a new version, shows what's new, and downloads and installs it when you choose to. The game asks GitHub once at each start; **Check for Updates** in Options turns that off. The [privacy page](PRIVACY.md) says what it sends.
- Back on the title screen's main list asks whether to exit the game
- Online co-op, in development and off by default (`online = 1` in the settings file): up to four players connect with invite codes and play in the host's game: they see each other, fight the same colossus, revive each other, share fruit and lizard tails, and see the scenes together. A Boss Rush the host starts is for all of them. The pause menu stops the game for everyone, and anyone can end the pause. Only the host saves; the others can keep a copy (`online_keep_save`). Each player is Wander or Mono, can change in play, and is heard by the others. Every mask and cloak can be worn, for looks or, if the host allows it, with their powers; horses have 13 more colours; guests get ready in a hub before they join; and when all have eaten the hidden garden's fruit after the tenth colossus, they get the Cloth of Desperation. To try it alone, up to four copies on one PC connect to each other, and those nobody plays follow the host (`online_test`)
- Co-op: a colossus no longer changes its mind all the time between players, does not forget who climbs it, and online treats every player alike: Avion dives at whoever shot it, Dirge chases whoever rides
- Texture packs: large packs run much faster and look calmer in the distance. A pack without its own mipmaps is prepared once, with a progress window, before its first use
- Subtitle Font: add your own font with **Add from File**, and take it out again with **Remove**
- Android: your saves, settings, records, photos, fonts, texture packs and mods can be copied in and out with the system's Files app
- A new secret achievement
- For mod makers: each release now has the [Blender add-on](docs_site/docs/authoring-blender.md) and a [VS Code extension](docs_site/docs/getting-started/vscode.md) to download next to the game

### Fixes

- Android: fixed the black screen after choosing the game file or returning to the game, and a valid copy refused on newer Android versions
- Android: the game stays in landscape when the phone is held upright
- Android: the system bars no longer stay on screen after coming back from another app
- Android: the game now starts on phones where it always said that system memory was in the way
- Android: the game now starts on more devices where the message about system memory came back after every restart, and says whether a restart can help
- Android: fixed a crash soon after the start on some phones with a Mali graphics chip
- Controllers in XInput mode (ROG Ally, GameSir, 8BitDo and others) work on Windows, and a button that Steam also sends as a key counts once in menus
- Trees no longer flicker between the original and the replaced leaves with a texture pack
- Windows: on a display with scaling above 100%, the game now draws at the display's real resolution instead of a smaller picture stretched to fit
- Co-op split screen: fog, shadows, mist, arrow trails and water seen from below no longer flicker or change with where the other player looks
- Vulkan: fixed undrawn or missing pictures that could show as flicker, mainly on screens above 60 Hz
- Fixed a crash in the final cutscenes with the big head on
- Touch and mouse: on screens faster than 60 Hz, a tap or click in a menu is no longer lost
- Time Attack: the HUD no longer jumps toward the middle of a wide screen when a colossus is hit
- The ending: Dormin's eyes show while you control it
- Striking a fallen colossus with the sword no longer keeps Wander from collapsing and the game from going on
- Mods: a mod that still has to be built from your copy of the game says so on the Mods page, instead of showing errors
- Aiming the bow up or down: Wander's body and bow no longer jump while he draws
- Fixed the ground missing near the fruit trees at the Western Cape, where Wander and Agro fell through the world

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
