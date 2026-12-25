# How it was rebuilt

Awakening of Mono was not written from scratch. Each function of the original program was read from the
PlayStation 2 binary and written again in C++, under its original name where the game's own files keep one. These
pages follow that process, from the disc to a checked change on `main`.

```mermaid
flowchart TD
    D[("The discs<br/>preview, retail, E3 demo")] --> M["The modules<br/>KERNEL, MANAGER, GAMECORE:<br/>code, relocations, symbol tables"]
    M --> R["Reading<br/>Ghidra, the repository's<br/>disassembler"]
    R --> P["A port<br/>one C++ function, its banner,<br/>its row in the tracking database"]
    P --> C["Checks<br/>the build, the gates"]
    C --> MAIN["main"]
```

## The pages

- **[From the disc to names](from-the-disc.md)**: the preview disc the port started from, why its symbol tables
  mattered, and what the other discs were used for.
- **[Reading the code](reading-the-code.md)**: how a module is opened and read: relocations, the decompiler, the
  vector unit, and the parts that spoke to the console's hardware.
- **[Porting function by function](function-by-function.md)**: what a port must be, the banner above it, the
  tracking database, and how many functions it came to.
- **[The retail switch](retail-switch.md)**: how the port moved from the preview build to the European release.
- **[Checking every change](checking.md)**: the gates, why hand-made "expected values" were dropped, and the history
  behind the [rework timelapse](../progress.md).

For what is the original game and what the PC adds, see [Original and new](../game/original-and-new.md). For the
rules as a contributor follows them, see [The rules](../contributing/rules.md).

## In numbers

<!-- Measured 2026-12-02: git log --reverse (first commit, 2d345083e); git log of the first symbol
     tables (0a93f04a6); the tracking database's counts; git rev-list --count origin/main (014fa4c18);
     git tag -l preview-final v0.1.0. -->

| | |
|---|---|
| First commit | 7 May 2026 |
| The three preview modules read out, with their names | 10 May 2026 |
| Functions with a row in the [tracking database](../game/glossary.md#tracking-database) | 10,686 |
| ... ported | **7,909** |
| ... left out, each with its reason ([skip](../game/glossary.md#skip)) | 1,649 |
| ... second rows for a function that already has one | 1,128 |
| Preview build frozen (tag `preview-final`) | 20 October 2026 |
| `main` switches to the European release (v0.1.0) | 27 October 2026 |
| Commits on `main`, 2 December 2026 | 36,138 |
