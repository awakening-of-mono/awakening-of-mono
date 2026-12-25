# Updating

The game can find, download and install its own new versions. It never installs one without asking.

## When there is a new version

Each time the game starts, it asks GitHub if there is a newer version. If there is, the title menu shows a window with
the new version's number, the one you have and the size of the download. It appears once per start and never while you play.

| Choice | What it does |
|---|---|
| **Update Now** | Downloads the new version. You can cancel at any time |
| **Later** | Closes the window. It comes back the next time the game starts |
| **Skip This Version** | Closes the window. It stays away until there is a version newer than this one |
| **What's New** | Shows what changed. Back returns to the choices |

When the download is complete, the game checks that it really is the project's own file and that it arrived undamaged. Then
**Restart Now** closes the game and starts the new version. Your saves, settings, mods and texture packs are kept.

### On Android

Android asks for two things of its own:

- The first time, it wants your permission for this app to install updates. The game explains this before the download, and
  **Open Settings** opens the right screen. Turn the permission on and go back to the game.
- When the download is ready, **Install Now** opens Android's own question. Confirm it. The game closes, and you open it
  again when the update is done.

## Looking for one yourself

Open Options from the title menu. On the General tab:

| Option | What it does | Starts at |
|---|---|---|
| Check for Updates | Looks for a new version each time the game starts. When it is Off, the game looks only when you choose Check Now | On |
| Pre-release Versions | Also offers versions that are still being tested. They may have more bugs | Off |
| Check Now | Looks now, and also finds a version you skipped | |

Check Now is not available from the pause menu, because the update restarts the game.

A copy you [build yourself](../contributing/building.md) has none of these options and never looks for a new version.

## When it does not work

| The game says | What to do |
|---|---|
| **The update could not be downloaded**, or **Could not check for updates** | Check your internet connection and try again. A wrong date or time on the device can also cause it |
| **The download did not pass the safety check** | The file was damaged on the way, or is not the project's own. Nothing was installed. Try again |
| **Another copy of the game is open** | Close the other copy, then try again |
| **There is not enough free space** | Free the amount it names, then try again |
| **The game can't update itself here** | The game may not change its own files where it is, or the new version has no download for your system. **Open Download Page** opens the release in your browser |

You can always download a version by hand from the
[Releases page](https://github.com/awakening-of-mono/awakening-of-mono/releases).

## What is sent

The check contacts GitHub, which sees your IP address as it does for any page you open. The game adds nothing about you or
your device. [Privacy](https://github.com/awakening-of-mono/awakening-of-mono/blob/main/PRIVACY.md) has the details.
