# Changelog

Each release has one section here. Its text becomes the release notes. Versions follow
[Semantic Versioning](https://semver.org). Changes to the mod API are listed in
[API changes](docs_site/docs/reference/api_changes.md).

## [Unreleased]

A trial of the first release, to test its packages. [The changelog](CHANGELOG.md) lists what 1.0.0 brings.

## [1.0.0] - not released

The first public release.

### The game

- *Shadow of the Colossus* from the European PlayStation 2 disc (SCES-53326), rebuilt from the original game's code
- Imports the game from an image of your own disc at the first start
- Windows, Linux and Android (experimental)

### Added to the original

- A new options menu, with Original, Enhanced and Ultra graphics presets
- Smooth motion on screens faster than 60 Hz
- Original, Modern and custom controls, for controller, keyboard and mouse, and touch
- Split-screen co-op
- Playing as Mono
- Boss Rush, Records, achievements, skins, restored items and photo mode
- Mod support (written in Lua)
- Crash reports that you read before you send them

### Known limits

- Linux has only been run under WSL
- Android is experimental: it has been played on one device, a Retroid Pocket 6. If you try it on a phone, please tell us how it runs
- Android 16: tried on the emulator only. About one device start in four leaves no room for the game; it then says so, and restarting the device helps
- Android: after switching to another app, the game can come back to a black screen and stop. Save before you leave it
- Android: HD texture packs with the highest settings may not fit on a device with 6 GB of memory
- Touch controls have not been tried on a phone yet
- The Enhanced colossus fur is slow on handheld devices; it is off by default
- Windows shows a SmartScreen warning, because the builds are not signed
