# Checking every change

A port can compile and still be wrong, and a check can report "clean" having looked at nothing. So every change
passes the same steps before it reaches `main`, and the checks are checked too.

```mermaid
flowchart TD
    C["A change"] --> B["The build<br/>PASS, FAIL or UNMEASURED"]
    B --> Q["Quick gates<br/>boot, the opening scene,<br/>New Game"]
    Q --> F["Full gates<br/>plus the second scene,<br/>save and load"]
    F --> DBG["Quick gates again<br/>on the Debug build"]
    DBG --> M["main"]
```

## The build

The build script exits 0 whether the build worked or not, so its exit code proves nothing. A tool
reads the build's log instead and answers PASS, FAIL or UNMEASURED. UNMEASURED, such as a build that had nothing to
rebuild and so measured nothing new, is never read as PASS.

## The gates

A [gate](../game/glossary.md#gate) runs the game [headless](../game/glossary.md#headless) on the retail disc,
pressing buttons at set frames, and compares its log with a [baseline](../game/glossary.md#baseline): the log of a
green run of `main`. A maintainer runs the gates;
[Checking a change](../contributing/gates.md) says what a contributor can run.

The heart of it is the opening scene, [OP1](../game/glossary.md#op1). Played fast, it ends at about frame 1,220, and
the title screen's attract loop then replays it about every 575 frames. So a run of 2,566 frames holds three
passes, and each pass must reach its end: its camera cut count reaching 15, and the scene's end signal raised. A
change that breaks the opening shows up there, three times over.

What a gate trusts:

- **The exit code, the crash count, and lines that disappear.** A line that appears where it did not before is noise;
  a line that vanishes means something stopped running.
- **Families, not totals.** Lines are compared as sets and counted by tag, so a whole family of lines falling to
  zero fails even when the total looks right.
- **A wiring change inverts the gate.** When a change wires a port so that it runs, the lines it was meant to
  remove disappearing is the success, and the families that must stay unchanged are named before the run.
- **The Debug build as well.** The release build missed a stack overrun that the Debug build's run-time checks
  caught on its first boot (fixed on 3 October 2026). The quick gates run on the Debug build once more before work is
  handed back.

## Not by hand

The rules say to verify against the binary, not a hand-made oracle. Quaternion and matrix code was checked against
expected values worked out by hand, and those expected values were themselves wrong, more than once: the field order,
the transpose, a sign. They produced "bugs" that were not there. So a port is checked
against the instructions it came from, and a body that follows them is right by construction. Rendered output is
judged by numbers a headless run can print (node counts, flags, exit codes) or by a person looking at it.

## Checking the checks

A tool can be wrong in the way that looks best: by finding nothing. So:

- **A check that could not see its subject says UNMEASURED, never PASS**, and that is tested by running it on
  something it must refuse. One checker printed `0 unbalanced hunk(s) in --help` for its whole history: it took its
  own option for something to check. 49 tools were fixed after that was found.
- **The exit code is captured, not read through a pipe**, which reports the last command's code instead.
- **A count is quoted with its commit and its tool**, and run again rather than copied.

## Ported is not running

A row marked ported means a faithful body exists. It does not mean the body is in the program: most ports are
inline functions in headers, and one that nothing calls never reaches the program. On 18 September 2026, of 7,796
rows marked ported, at most 2,834 (36%) were compiled into the game; 4,734 sat in files that compiled but had no
caller. So the measure of progress became
[emission](../game/glossary.md#emission), what the build actually puts into the game, and the work turned to giving
ported functions their callers. Emitted is still not running: only the gates' runs say what the game reaches.

## The function history

A tool replays every commit that reached `main`, oldest first. It splits each changed
file at its [banners](function-by-function.md#the-banner), hashes each function's body with comments and whitespace
removed, and calls each change of hash behavioural, or a refactor when it only renames, names a field, adds a hook
line or similar. That is the data behind the [rework timelapse](../progress.md), where the method is given in full and
any function can be looked up.
