# Changelog

Each release has one section here. Its text becomes the release notes. Versions follow
[Semantic Versioning](https://semver.org). Changes to the mod API are listed in
[API changes](docs_site/docs/reference/api_changes.md).

## [Unreleased]

## [1.0.0] - 2026-12-25

A native, open-source port of the PlayStation 2 *Shadow of the Colossus* for Windows, Linux and Android. It runs the
original game's own logic, with modern enhancements and extras on top.

### Enhancements

- Unlocked frame rate
- Widescreen
- Render scale, SMAA/FXAA, anisotropic filtering and texture upscaling
- Longer draw distance and more terrain detail
- Texture packs (PCSX2 packs work out of the box)
- Modern controls, custom bindings, mouse and keyboard, and touch
- Six languages, with subtitle size and font options
- Debug tools: some from the original game, others new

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

There are still bugs and things to polish. If you find one, please
[report it](https://github.com/awakening-of-mono/awakening-of-mono/issues/new/choose).

- Windows and Android have been tested, Android only on a Retroid Pocket 6. Linux has only been run under WSL
- Android is experimental. Save before you switch to another app: the game can come back to a black screen and stop
- On Android 16 the game may not start until you restart the device
