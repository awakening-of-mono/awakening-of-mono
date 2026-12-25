# Your copy of the game

The game needs one thing it cannot bring: the game data from your own copy of Shadow of the Colossus, the
**European PlayStation 2 version, SCES-53326**. Other releases (the American and Japanese ones, the PlayStation 3
collection, the demos) are refused. Make an image of your disc (`.iso`) with a disc-imaging tool of your choice.

## The first start

When the game finds no game data, it opens a screen of its own before anything else: white text on black, in the
language of your system.

1. **Choose file** opens the system's file chooser. Pick your `.iso`.
2. The game checks the image. It refuses, with **Go back**, an image that is not a game image, a different
   release, an incomplete copy, or a damaged or modified one. There is no way past a refusal from this screen.
3. **Preparing the game. This only happens once.** The game copies what it needs from the image, checking every
   part as it goes. It needs 4.6 GB of free space, and says so before it starts when there is less. **Cancel**
   stops the copy and leaves nothing half done; the next start begins again.
4. The game then builds [Mono](extras/mono.md) from the same data, in a moment, and starts.

The image is not needed again afterwards. The game keeps its copy with its other data (see
[Saves and settings](saves.md)).

A mouse, the keyboard, a controller or touch all work the screen.

## The first time the game starts

With no saves yet, the game asks two things before the title screen: the **language**, then the **Control Style**
(Original, as the game was designed, or Modern; see [Options](options.md#controls)). Both can be changed later in
Options.

## If the game does not open on Windows

The game needs the latest [Microsoft Visual C++ v14 Redistributable (x64)](https://aka.ms/vc14/vc_redist.x64.exe),
which older installers call "Visual C++ 2015-2022 Redistributable (x64)". Most gaming PCs already have it.

- Windows says that `VCRUNTIME140.dll`, `VCRUNTIME140_1.dll` or `MSVCP140.dll` was not found: it is missing. Install it.
- The game closes as soon as it starts: the installed one may be too old. Installing the latest updates it.

## Without the import

The import is the usual way, but not the only one. A copy of the disc's files that is already extracted works too:
set `disc_dir` in the settings file (`aom_settings.ini`, see [Saves and settings](saves.md)) to where its `NICO.DAT`
is. A copy found that way skips the import screen.
