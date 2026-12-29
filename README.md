<h1 align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs_site/docs/assets/images/v5_stacked_on-dark.svg">
    <img src="docs_site/docs/assets/images/v5_stacked_on-light.svg" alt="Awakening of Mono" width="480">
  </picture>
</h1>

<p align="center">
  <a href="https://github.com/awakening-of-mono/awakening-of-mono/actions/workflows/ci.yml"><img src="https://github.com/awakening-of-mono/awakening-of-mono/actions/workflows/ci.yml/badge.svg?branch=main" alt="Build"></a>
  <a href="https://github.com/awakening-of-mono/awakening-of-mono/releases"><img src="https://img.shields.io/github/v/release/awakening-of-mono/awakening-of-mono?label=Release" alt="Release"></a>
  <a href="LICENSE"><img src="https://img.shields.io/badge/License-GPL--3.0-blue" alt="License: GPL-3.0"></a>
  <a href="#download"><img src="https://img.shields.io/badge/Platforms-Windows%20%7C%20Linux%20%7C%20Android-informational" alt="Platforms: Windows, Linux, Android"></a>
  <a href="#what-you-need"><img src="https://img.shields.io/badge/Disc%20required-PAL%20PS2-orange" alt="Disc required: PAL PS2"></a>
</p>

<p align="center">
  <a href="https://awakeningofmono.org"><img src="docs_site/docs/assets/images/links/website.svg" alt="" width="18" align="absmiddle">&nbsp;Website</a> &nbsp;·&nbsp;
  <a href="https://docs.awakeningofmono.org/"><img src="docs_site/docs/assets/images/links/docs.svg" alt="" width="18" align="absmiddle">&nbsp;Documentation</a> &nbsp;·&nbsp;
  <a href="https://discord.gg/cxHx6m6aqU"><img src="docs_site/docs/assets/images/links/discord.svg" alt="" width="18" align="absmiddle">&nbsp;Discord</a> &nbsp;·&nbsp;
  <a href="https://www.reddit.com/r/awakeningofmono"><img src="docs_site/docs/assets/images/links/reddit.svg" alt="" width="18" align="absmiddle">&nbsp;Reddit</a> &nbsp;·&nbsp;
  <a href="https://gamebanana.com/games/26776"><img src="docs_site/docs/assets/images/links/gamebanana.svg" alt="" width="18" align="absmiddle">&nbsp;GameBanana</a>
</p>

**Shadow of the Colossus** (PlayStation 2) on Windows, Linux and Android, rebuilt from the original game's own code. Each
function is read from the binary and ported to C++17. SDL2 and bgfx stand in for the console's hardware. The game plays
as the original does, with enhancements and extras on top.

All 10,686 functions on the project's list are ported or accounted for.
[The progress page](https://docs.awakeningofmono.org/latest/progress.html) shows how it went, in a graph.

## Features

**[Enhancements](docs_site/docs/play/enhancements.md)**, most of them optional:

- **Unlocked frame rate**: smooth motion on screens faster than 60 Hz, with the game's own speed unchanged
- **Controls**: Original, Modern or your own layout, with mouse look
- **Controllers**: PlayStation, Xbox, Nintendo Switch and GameCube, each with its own button pictures
- **Touch controls** for phones and tablets
- **Widescreen**, ultrawide included
- **A sharper picture**: higher render scale, anti-aliasing, texture filtering and upscaling
- **Longer draw distance**, with more detailed terrain and blended scenery
- **Soft shadows**
- **Texture packs**, including those made for PCSX2
- **Six languages**: English, French, German, Italian, Spanish and Japanese

**[Extras](docs_site/docs/play/extras.md)**, new to the game:

- **Playing as Mono**, in Wander's place
- **Split-screen co-op** for two players
- **Achievements**: the PlayStation 3 release's, and new secret ones
- **Restored items** that the original never gives
- **Boss Rush**: the sixteen colossi in one run
- **Records** of your best times
- **Stats** of everything you do, counted across every save
- **Photo mode**, with an album
- **Skins** for Agro and the rider
- **[Mod support](#mods)** (written in Lua)

## What you need

**Your own copy of the game: the European PlayStation 2 disc, SCES-53326.** No other release works.

This project does not provide the game. There is no disc image here, and no link to one. Please do not ask for one.

On its first start the game asks for an image of your disc (`.iso`). It copies what it needs once.
[Your copy of the game](docs_site/docs/play/first-start.md) explains each step.

## Download

Finished builds are on the [Releases page](https://github.com/awakening-of-mono/awakening-of-mono/releases), or you
can [build the game yourself](#building).

**Windows shows a warning.** The builds are not signed with a paid certificate, so Windows SmartScreen may say "Windows
protected your PC". To start the game, choose **More info**, then **Run anyway**. Do this only for a file from the
Releases page above.

You can check a file first. Every release has a `SHA256SUMS.txt`, and GitHub can prove that a file was built from this
repository:

```
gh attestation verify <the file> --repo awakening-of-mono/awakening-of-mono
```

Later versions come through the game itself: the title menu says when there is one, and asks before it downloads anything.
See [Updating](docs_site/docs/play/updating.md).

If the game does not open on Windows, see
[If the game does not open on Windows](docs_site/docs/play/first-start.md#if-the-game-does-not-open-on-windows).

## Building

Windows, with Visual Studio 2022, Python 3 and Git:

```
git clone https://github.com/awakening-of-mono/awakening-of-mono.git
cd awakening-of-mono
cmake -B build
cmake --build build --config RelWithDebInfo --target awakening_of_mono
```

[Building](docs_site/docs/contributing/building.md) has the options, the Linux and Android builds, and how to run what
you built.

## Mods

A mod is Lua plus its own files. It can read and change the game's memory, hook and call almost any of its functions, and
set up a colossus fight of its own. A mod can do anything the game can, including harm. **Install only mods from people
you trust.**

- [Playing with mods](docs_site/docs/play/mods.md)
- [Making mods](docs_site/docs/mods/index.md)
- [Blender add-on](docs_site/docs/authoring-blender.md#the-add-on) and
  [VS Code extension](docs_site/docs/getting-started/vscode.md) for making mods: both are files of each release on the
  [Releases page](https://github.com/awakening-of-mono/awakening-of-mono/releases)
- [Mod policy](MOD_POLICY.md): mods must not contain the game's files

## Help and contributing

- Questions and ideas: [Discussions](https://github.com/awakening-of-mono/awakening-of-mono/discussions)
- Bugs and crashes: [open an issue](https://github.com/awakening-of-mono/awakening-of-mono/issues/new/choose).
  [PRIVACY.md](PRIVACY.md) says what a crash report holds, and what the check for updates contacts.
- Security problems: [SECURITY.md](SECURITY.md)
- Code: [CONTRIBUTING.md](CONTRIBUTING.md)

## Legal

Awakening of Mono is not affiliated with, or endorsed by, Sony Interactive Entertainment. **Shadow of the Colossus** and
**PlayStation** are trademarks of their owners and are named here only to say what this project is.

The code is under the [GNU General Public License, version 3](LICENSE). Libraries and fonts keep their own licences,
which come with every build in `assets/licenses/` and `assets/text/`.

This repository holds no disc image and none of the disc's program files, models, textures or sounds. Players use
their own legally obtained copy.
