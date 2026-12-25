# The retail switch

The port was first built from the [preview](../game/glossary.md#preview) build. Since 20 October 2026 its only
target is the [retail](../game/glossary.md#retail) game as sold in Europe: the PAL disc, `SCES_533.26`. This page
tells how it moved from one to the other.

```mermaid
flowchart TD
    A["10 May 2026<br/>both discs opened"] --> B["3 September<br/>preview first,<br/>retail later"]
    B --> C["17 October<br/>the retail roadmap"]
    C --> D["20 October<br/>retail the only target<br/>tag preview-final"]
    D --> E["20 to 27 October<br/>retail bodies on<br/>their own branch"]
    E --> F["27 October<br/>v0.1.0: main is retail"]
```

## Preview first

The retail disc was opened beside the preview from the start, and its symbol tables have been in `tools/` since
15 May 2026. For months, though, the work followed one rule, written down on 3 September 2026: preview first, retail
later. The preview was the build the project could test thoroughly, so where a function exists in both builds, its
preview body was ported. A function only the retail build has was still real work, only later, and a body read from
retail had to say so in its banner.

## Retail the only target

A roadmap drafted on 17 October 2026 made retail the only target, with no
preview compatibility: no converting data, no preview bodies kept as a fallback. On 20 October 2026 it became the
rule, with the European release chosen for its language selector, and the last preview state was tagged
`preview-final`.

The first step was to compare every function of the two builds. A tool pairs each preview
function with its retail twin and compares the whole body, with the relocated fields masked so that a function moved
to a new address does not read as changed. It sorts them into six groups:

<!-- Measured 2026-12-02: the bucket column of the function comparison's table (written 2026-10-20,
     re-paired 2026-11-25). -->

| Group | Functions | Means |
|---|---:|---|
| identical | 4,664 | the same in both builds |
| constants | 1,218 | the same code with different numbers, most often a struct field that moved |
| checks | 250 | a few instructions added or changed, such as a new null test |
| rewritten | 1,098 | more changed than that |
| retail only | 898 | not in the preview |
| preview only | 311 | not in the retail build |

## Names, not addresses

The preview's code had been reached by its preview addresses. Before retail bodies could land, nothing could depend
on a build's addresses any more:

- **A registry of names.** The game looks functions up by name in the modules' symbol tables. The port now answers
  those lookups from a registry generated from both discs, and every code address kept
  for later, such as a callback, became a handle into that registry. A port reaches other code by name.
- **No disc locations in PC code.** The PC code that found files in the preview's `NICO.DAT` by their position now
  finds them by type and name, through the tables the game's own ported loader reads.
- **The retail disc read as it is.** The retail release splits its data across `NICO.DAT` and four more files; the
  port reads them as one stream.
- **Game memory at retail addresses.** The game's globals moved to their retail places, each spelled by name: a
  game-memory cell is reached through its `cell::` name (see [Cells](../reference/data/cells.md)), and no retail
  address is written into the code.

## Retail bodies

From 20 October 2026 retail bodies landed on a branch of their own, `retail`, while `main` stayed on the preview for
the work going on there. The functions whose numbers changed were upgraded one struct type at a time: each pass
moved every reader and writer of that struct's fields together. The rewritten and retail-only functions were ported
against the retail disc as its boot reached them. A test script measured how far the retail boot got;
on 20 October 2026 it ran 2,000 frames without a crash and stopped in the language menu.

An upgraded body keeps its banner and gains one line, naming the preview function it replaces and what changed:

```cpp
// Exact port of aiCameraTargetingTick (RETAIL GAMECORE 0x40147678)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40141B28 -- same eight states; pi is 0x40490FDA in every state
```

On 27 October 2026 `main` switched to the retail port, tagged v0.1.0: it booted through the opening scene and New
Game, and all sixteen colossi loaded. The [gates](checking.md#the-gates) have run on the retail disc since then, and
the preview's are frozen at `preview-final`.

## Where it stands

<!-- Measured 2026-12-02: grep -rh "// RETAIL-UPGRADE:" src | wc -l; the build field of every
     "// Exact port of <name> (<BUILD> <MODULE> 0xADDR)" banner in src/; PREVIEW banners of the three EE modules looked
     up by module and preview address in the same table. -->

On 2 December 2026, 2,730 functions carry a `// RETAIL-UPGRADE:` line. 3,928 banners read `RETAIL`, and 4,133 still
read `PREVIEW`. A `PREVIEW` banner is rarely a leftover: of the 4,064 in the three program modules, 4,011 sit on a
function the retail build left [identical](#retail-the-only-target), so the preview body is the retail body. The
other 69 are the boot program's and the sound driver's.

The preview state of every file is kept at the tag `preview-final`.
