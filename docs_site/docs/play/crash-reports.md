# Crash reports

When the game crashes or stops responding, it writes a report of what went wrong to a text file on your device. The
next time it starts, it offers to report the problem on GitHub, where the game's bugs are tracked. No report is ever
sent by itself.

## After a crash

The next start says **The game closed unexpectedly last time**, or **The game stopped responding last time**, before the
logos. Under that are the problem, where in the game it happened, how long you had played, the game's version and the
report's file name. Then you choose:

| Choice | What it does |
|---|---|
| **Report** | Opens the report on GitHub in your browser, filled in, and starts the game |
| **View** | Shows everything the report contains |
| **Not Now** | Starts the game, which will not ask about this crash again. The file stays |
| **Never Ask** | Starts the game and turns Crash Reports off |

On GitHub, say how often the crash happens, add what you were doing if you remember, and submit the form. That takes a
GitHub account. If the crash is already known, your report is added to the existing one.

If you already opened a report for the same crash, the choices are **See on GitHub**, to see if it has been fixed,
**Report Again** and **Continue**.

### When the game cannot start

If the game closed before it could show that screen, a system window asks at the next start instead. **Report** opens
the same page. **Start without mods** turns every [mod](mods.md) off, in case one of them is the cause, and **Start
normally** leaves them as they are. After **Report**, or if you close the window, a start that failed with mods on
turns them off.

### When the game freezes

A freeze is recorded after about 15 seconds without a new picture. Nothing appears on the screen and the game is not
closed. If it starts moving again, the next start does not ask about it; if you have to close it, the next start does.

Some endings leave no report, and the next start does not ask: a power cut, the system closing the game, and a few
kinds of memory error on Windows.

## What a report holds

- The game's version, and the kind of error with the parts of the game's code that were running.
- Your system: operating system (on Android, also the device's model), processor, memory, graphics card and driver,
  renderer, resolution, frame rate limit and texture pack.
- Where in the game you were, the difficulty or mode, and how long you had played.
- The mods that were on, and any debug options used.
- The last lines of the game's log.

Your user name, your computer's name and the folders in file locations are taken out. Saves, photos and the settings
file are not part of it.

**Report** puts this text in the address of the GitHub page, so GitHub receives it when the page opens. It becomes a
public report only when you submit it, and you can change or delete any of it first.

## Where reports are kept

| System | Folder |
|---|---|
| Windows, Linux | `Reports`, beside the saves (see [Saves and settings](saves.md)) |
| Android | `Download/Awakening of Mono`. The file is copied there the next time the game starts |

The files are named by date, such as `crash_2026-12-22.txt` or `freeze_2026-12-22.txt`. The game keeps the newest 20
in `Reports`. They are plain text, and you can delete them.

On Windows most crashes also leave a larger file, a minidump, in `%LOCALAPPDATA%\CrashDumps`; the game keeps its last
three. It is never sent, and the game does not ask for it. Someone may ask for it on GitHub when the report is not
enough to find the cause. It can contain your Windows user name, and anything attached on GitHub is public, so share
it only if you are comfortable with that.

## Turning it off

**Crash Reports**, on the General tab of Options, sets whether the game asks after a crash. It starts On. With it Off
the files are still written, but the game does not mention them.

## Reporting anything else

For a problem that is not a crash, open Options and choose **Report a Problem** in the line of buttons at the bottom
(Select on a controller, <kbd>P</kbd> on the keyboard). Then choose what kind it is:

| Choice | For |
|---|---|
| **Bug** | Something is broken or behaves wrongly |
| **PS2 Difference** | Something looks, sounds or plays unlike the original |
| **Performance** | Low frame rate, stutter or long loading |
| **Mods** | Loading mods, or the tools for making them |

The game asks before it opens GitHub in your browser. The page has the game's version filled in, and with it your system
(Bug, PS2 Difference and Performance), your settings (Performance) or the mods that are on (Mods). You write the rest
there, and nothing is published until you submit it.

A copy you [build yourself](../contributing/building.md#cmake) has no **Report**, **See on GitHub** or **Report a
Problem**; it still writes the files and shows **View**.
