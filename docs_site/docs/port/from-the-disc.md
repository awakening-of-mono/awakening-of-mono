# From the disc to names

## The preview disc

The port began with a preview build of the game, on a disc whose boot program is `SCPS_150.97`, a Japanese product
code. On that disc, as on the retail one, the program is not one file:

- **A boot program**, `SCPS_150.97`. It starts the console's second processor, the [IOP](../game/glossary.md#iop),
  then reads `STARTUP.XFF`: a single line of text that names `KERNEL.XFF`.
- **Three program modules**, `KERNEL.XFF`, `MANAGER.XFF` and `GAMECORE.XFF`: the system, the engine and the game
  itself (see [The three modules](../game/index.md#the-three-modules)). Nearly all of the port is these three.
- **Drivers for the IOP** (`.IRX` files), among them `SG2IOPM1.IRX`, the game's sound driver.
- **The game's data**, `NICO.DAT`: models, motions, stages, scripts (see [Game data](../game/data.md)).

```mermaid
flowchart LR
    DISC[("Preview disc<br/>SCPS_150.97")] --> BOOT["Boot program<br/>no symbol table"]
    DISC --> XFF["KERNEL.XFF, MANAGER.XFF, GAMECORE.XFF<br/>code, relocations, a symbol table each"]
    DISC --> IRX["IOP drivers<br/>SG2IOPM1.IRX, the sound driver"]
    XFF --> NAMES["The developers' names<br/>initgc, execScript, iosCreateThread"]
    XFF -- "KERNEL's imports" --> BOOT
    XFF --> FUN["A function no table names<br/>FUN_ plus its address"]
```

## Why it mattered: the names survived

A module in the [XFF](../game/glossary.md#xff) format does not know where in memory it will load. It carries its
code with [relocations](../game/glossary.md#relocation), the records that say which addresses to patch in once it
is placed, and a **symbol table**: the names of its functions and globals, with their places in the module. The
console needs the names. It links the three modules to each other by name as it loads them, and the game looks some
functions up by name while it runs, such as the entry points its scripts call.

So the names the developers gave their functions are still on the disc, and the port uses them: `initgc`,
`execScript`, `iosCreateThread`, `SCRPlayerCallHorse`. The debug functions kept theirs too, such as `DebugControl`
and `DebugDispPosition`. The preview carries its debug code compiled in and switched off: its `getDebugDispType`
<a class="aom-src" href="aom-src:src/gamecore/debug/debug_disp_type_accessors.h#getDebugDispType" title="The source on GitHub" aria-label="Source"></a>
returns 0.

The boot program has no symbol table of its own. Its functions are named through KERNEL's table, which lists every
boot function KERNEL imports.

On 10 May 2026 all three preview modules were read out, their relocations applied and their names listed. The
first list of KERNEL's names and relocations came from Fantaskink's SOTC project; the GAMECORE and MANAGER tables
were read out of the modules themselves the same day. The tables
are kept as text, one name and address per line.

## Not every function has a name

The tables are not complete. Measured on 5 September 2026, against the calls the relocations reveal, 37% of
GAMECORE's functions, 28% of MANAGER's and 19% of KERNEL's have no name in any table. Such a function is called
[`FUN_`](../game/glossary.md#fun) plus its address, such as `FUN_4016eea0`. Once ported, it gets a readable name in
the [tracking database](function-by-function.md#the-tracking-database), and its source says that the name is the
port's: `// Name invented: not in the binary`.

<!-- Measured 2026-12-02: ported rows of the tracking database against the names in the preview and retail symbol tables;
     unnamed = a name starting FUN_ or func_. -->

Where the names of the 7,909 ported functions come from, on 2 December 2026:

| Name | Functions |
|---|---|
| From the preview's symbol tables | 5,335 |
| Only the retail release's tables have it | 577 |
| None: `FUN_` or `func_` plus the address, with a readable name beside it | 1,884 |
| Made up for the port: the sound driver's functions (below) | 60 |
| From a lighting tool on the E3 demo disc (below) | 14 |
| Other names in none of these tables | 39 |

## The sound driver: no names

The IOP's sound driver, `SG2IOPM1.IRX`, is an IOP module, a different kind of file, and it keeps no names for its
own functions. Its calls into the console's libraries go by number; the name of each library function it calls was
matched to its number by reading that library's own code. The driver's 60 functions were read
in October 2026 and ported under names made up for the port, each marked
`// Name invented: not in the binary`.

## The other discs

- **The European release** (`SCES_533.26`, the PAL disc) was opened beside the preview from 10 May 2026. Its
  modules carry symbol tables of the same kind (2,742 names in GAMECORE, 2,413 in MANAGER, 1,002 in KERNEL), kept in
  `tools/retail_*_XFF_symbols.txt` since 15 May 2026. It became the port's only target in October 2026: see
  [The retail switch](retail-switch.md).
- **An E3 demo disc** has a `TOOLS` folder that neither the preview nor the retail disc ships: eight debug-tool
  modules (`DBGCORE`, `DBGMGR`, `GRPTOOLS`, `MAPTOOL`, `MDLTOOL`, `PATHTOOL`, `PRTTOOL`, `SHTTOOL`). Their code
  gave the tree of the original debug menu, which the port's debug menu follows (9 October 2026), and the
  global light editor of `GRPTOOLS` is ported: 14 functions, used by the debug tools only (1 November 2026).

The port plays the game's data from the player's own copy (see [Your copy of the game](../play/first-start.md)).
