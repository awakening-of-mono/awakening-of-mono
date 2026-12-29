# Mods

A mod changes the game: what it shows, how a fight plays, or a whole new fight. Mods are made by players and come as
a `.zip` archive or a mod's `mod.json` with its files.

<a class="aom-banner" href="https://gamebanana.com/games/26776">
<span>**Find mods on GameBanana**All the available mods are there, ready to download.</span>
</a>

!!! warning "A mod can do anything the game can"
    A mod runs inside the game. It can crash the game, damage a save, or do harm it was written to do; the game
    cannot stop that. Install only mods from people you trust, and keep a copy of saves you care about.

## The Mods page

Open it from **Mods** on the title screen: the row is in the Bonus Material list until a mod is installed, and under
Co-op from then on (in developer mode always). **Mods** on the General tab of Options opens it too (also in the pause menu's Options). It lists
every installed mod in load order, with its name, version, author and whether it is on.

- **Add from File** opens the system's file chooser: pick the mod's `.zip` or its `mod.json` (on Android, the
  `.zip`). The game checks the mod and says in plain words why, if it refuses it. A new mod starts off.
- **Confirm** turns the selected mod on or off. Under the selected mod are its settings, if it has any.
- **L1 / R1** move it earlier or later in the load order. When two mods change the same thing, the later one wins.

The first time a mod is turned on, the page says that mods can change the game and can make it stop working. Some
changes apply only when the game starts again; such a mod says **Applies after restart**, and leaving the page from
the title screen offers to restart at once.

## When something goes wrong

- If the game crashes or freezes before the title screen with mods on, the next start turns every mod off and says so.
  Those mods are marked on the Mods page until each is turned on again. If it stopped before its first screen, a window
  may ask first, and **Start normally** there keeps the mods on (see
  [Crash reports](crash-reports.md#when-the-game-cannot-start)).
- Closing the game before the title screen keeps the mods on. If it is ended from outside, as with Task Manager, or
  stops without a trace, the mods stay on the first time and are turned off when it happens twice in a row.
- A [crash report](crash-reports.md) lists the mods that were on.
- For a mod that cannot be turned on, or that stopped with an error, the page gives the reason under the list.
- A mod made for an older mod API still runs; the page names the API it was made for and the one the game provides,
  since some calls it uses may have changed.
- Turning every mod off plays the game exactly as it plays without mod support.

## Saves and records

A save remembers the mods that were on when it was made. In the load list, **Mods** (Square) shows them. A save says
**Mods missing** when one of its mods is not on now, or is there in a different version; it can still be loaded, and
the game names the missing mods and asks first. With any mod on, the [Records page](extras/records.md) keeps its times apart and
says **Modded**, and so does [Stats](extras/stats.md) with its counts; turning the last mod off brings the others back.

[Installing a mod](../getting-started/installing.md), in the pages for mod makers, has every detail: the buttons,
installing by hand, and the files the game keeps.
