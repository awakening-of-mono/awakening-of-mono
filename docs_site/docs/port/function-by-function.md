# Porting function by function

## What a port is

A [port](../game/glossary.md#port) is one C++ function for one function of the binary: the same name, the same
logic, the same constants. The rules, in one line each (the full text is in [The rules](../contributing/rules.md)):

- **Match the binary, never guess.** Every function, constant and offset comes from the binary.
- **Real logic, or a skip.** No empty bodies and no stand-ins. A function that cannot be finished is left out, with
  its reason.
- **Nothing invented.** No helpers or wrappers of the port's own in the game's code. PC code lives apart, in
  `*_backend.h` files and the bridges.
- **PC code only at the boundary**, where the game spoke to the console's hardware or its plumbing (see
  [Host equivalents](#host-equivalents) below).
- **Finish or revert.** No half-ports, no TODOs.
- **Mark what the binary cannot decide `UNRECOVERABLE:`**, and label the choice made as a choice.

The rules came early. On 10 May 2026, the day the modules were first read, the improvised game code written until
then was removed and only code read from the binary was kept. The rules file followed on 11 May, and the rules
against empty bodies and half-finished ports on 12 May. Later audits went back over the rows marked ported, and
bodies with no real logic behind them went back to work; the [rework timelapse](../progress.md) shows the counts.

## The banner

Every ported function has one comment line above it, the banner:

```
// Exact port of <name> (<BUILD> <MODULE> 0xADDR)
```

It names the function, the build it was read from (`PREVIEW`, `RETAIL`, or `E3DEMO` for the demo's lighting tool),
its module and its address there. Tools read it: on 2 December 2026, 79 of the scripts in `tools/` look for it,
among them the one that adds the mod hook lines (and with them the [hookable functions](../reference/functions/index.md))
and the one behind the [rework timelapse](../progress.md).
A few more lines may follow it: `// Name invented: not in the binary` for a name the port made up,
`// RETAIL-UPGRADE:` (see [The retail switch](retail-switch.md)), `// UPGRADED:` for a PC addition behind a setting
(see [Original and new](../game/original-and-new.md#the-rule)), and the hook line that lets a mod hook the function.

A whole port, from GAMECORE
<a class="aom-src" href="aom-src:src/gamecore/ai/ai_util/animal_ai_setup.h#AI_SetSurprisedArea" title="The source on GitHub" aria-label="Source"></a>:

```cpp
// Exact port of AI_SetSurprisedArea (PREVIEW GAMECORE 0x4018AC08)
// UPGRADED: mods -- AI_SetSurprisedArea is hookable
// UNRECOVERABLE: the C parameter ORDER. PS2 EABI draws GPR and FP argument registers from
// independent pools, so `f(float, int*)` and `f(int*, float)` both compile to this exact word
// pair and the binary cannot distinguish them. CHOICE (a choice, not a derivation): keep
// (value, work). Tie-breaker -- it is what the sole in-tree spelling already uses, and on the
// x64 host the pools are NOT independent, so every call site must agree with whichever order
// stands.
inline void AI_SetSurprisedArea(float value, int32_t* work) {
    AOM_MOD_HOOK(AI_SetSurprisedArea, value, work);
    reinterpret_cast<float*>(work)[1] = value;
}
```

## What the binary cannot decide

Most questions have an answer in the binary. A few do not, and the example above is the common one. On the console,
whole-number arguments and float arguments travel in two separate sets of registers, so a function that takes a
float and a pointer compiles to the same instructions whichever comes first. The order cannot be read back. On a PC
the two sets are not separate, so the port picks one order, says it is a choice and why, and every call agrees with
it.

Such a note starts `UNRECOVERABLE:`; on 2 December 2026 the source has 577 of them, in 340 files. It is never a way
around reading: a value behind a relocation, or a function a relocation names, can be recovered, and is never
marked so.

## The tracking database

An SQLite database has a row for every function of the binary: its name, module and address, its
state, the file that holds its port, notes, a readable name for an unnamed function, its other names, and how it
compares with the retail build. Only the maintainers have it (see
[The rules](../contributing/rules.md#the-tracking-database)).

```mermaid
flowchart LR
    U["unported"] -- "lock" --> L["locked<br/>being worked on"]
    L -- "port" --> P["ported"]
    L -- "skip, with a reason" --> S["skip"]
    L -- "unlock" --> U
    P -. "found defective,<br/>corrected back" .-> U
    D["duplicate<br/>a second row for one function"]
```

- **unported**: not done yet. `tracking_db.py next` hands these out in a fixed order, and they are taken in that order,
  never skipping to an easier one.
- **locked**: a function being worked on is locked, so no one else takes it.
- **ported**: the port reproduces the real logic.
- **skip**: not ported, with a specific reason in the notes. Many skips are rows that turned out not to be functions
  at all, such as an address inside another function or a block of data; others are functions that wrote the
  console's hardware directly, which a host equivalent replaces.
- **duplicate**: one function with two rows, for example under two names at one address.
- A fifth state, **stub**, marked a body that was not yet the real logic; none is left.

<!-- Measured 2026-12-02: the tracking database's counts, and SELECT module, status, COUNT(*) FROM functions
     GROUP BY module, status (read-only) for the duplicate column. -->

On 2 December 2026:

| Module | Ported | Skip | Duplicate |
|---|---:|---:|---:|
| GAMECORE, the game | 3,860 | 248 | 153 |
| MANAGER, the engine | 3,002 | 1,109 | 948 |
| KERNEL, the system | 973 | 290 | 27 |
| IOP, the sound driver | 60 | 0 | 0 |
| GRPTOOLS, the E3 demo's lighting tool | 14 | 2 | 0 |
| **Total** | **7,909** | **1,649** | **1,128** |

No row is unported. Of the 7,909, 1,884 have no name in the game's tables, and 1,879 of those have a readable name
beside their `FUN_` one.

With the queue empty, the work turned to what the row count cannot show: wiring ported code so that the game reaches
it, correcting ports found defective, and folding duplicate bodies together. A row goes back into work only when it
is corrected back in. See [Checking every change](checking.md#ported-is-not-running).

## Host equivalents

The console's hardware, and the plumbing that ran the game's threads and joined its modules, have no PC
counterpart to translate. There the port has host equivalents: `*_backend.h` files for the hardware, the game's
threads run as fibers, and bridges in `src/link/bridges/` for calls between the modules and for code addresses kept in
the game's data. A host equivalent says which function it stands in for:

```cpp
// Host equivalent of iosCdStRead (PREVIEW KERNEL 0x40000498): read from stream
```

How many there are, and what each system does in place of the console:
[Original and new](../game/original-and-new.md#in-numbers).

## One function per commit

Each port is its own commit, pushed when it is made: the change, and at most three lines on the one fact that
decided it. Anything longer goes into `docs/reference/` or a note in the tracking database. From the first commit on
7 May 2026 to 2 December 2026, `main` gathered 36,138 commits. The commit rules are in
[The rules](../contributing/rules.md#commits).
