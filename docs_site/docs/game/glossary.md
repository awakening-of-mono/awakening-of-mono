# Glossary

The words these pages use, each with the page that explains it best. Names from the game's code are spelled as the
code spells them.

[A](#a) [B](#b) [C](#c) [D](#d) [E](#e) [F](#f) [G](#g) [H](#h) [I](#i) [K](#k) [L](#l) [M](#m) [N](#n) [O](#o)
[P](#p) [R](#r) [S](#s) [T](#t) [U](#u) [V](#v) [W](#w) [X](#x) [Y](#y)

## A

**ACTION**{ #action }: a field of a collision triangle's [attribute](#attribute) that gives the surface a behaviour
of its own. ACTION 25 and 26 are the [push and fly walls](#push-wall). See [Push and fly walls](climbing.md#push-and-fly-walls).

**ADPCM**{ #adpcm }: the console's compressed sound format. The game's music and ambient sound play from ADPCM
streams on the disc, fed each tick by the ADPCM stream task. See [Music and ambient sound](../tutorials/music-and-sound.md).

**Agro**{ #agro }: Wander's horse. The code calls her the horse (`src/gamecore/horse/`); a mod reads and moves her
with the `agro` table. See [Creatures and Agro](../tutorials/creatures-and-agro.md#agro).

**Area**{ #area }: one square of [the world's grid of 100](stages.md#world-grid), named `A0` to `J9`. Each area names the [stages](#stage) it
needs and has a record of its fog and light. See [Stages](stages.md) and [Fog and light](fog-and-light.md#each-areas-record).

**Attribute**{ #attribute }: the 64-bit word of flags on every collision triangle. It says whether the hands can hold
the surface (GRIP, BOSS), whether they slide off (SLIP), whether it is a [weak point](#weak-point), and its material
and body part. See [What can be held](climbing.md#what-can-be-held).

## B

**Backend**{ #backend }: a host file named `*_backend.h`. With the [bridges](#bridge), the backends are the only place
host code may stand in for the console; ported code never mixes with them. See [The rules](../contributing/rules.md#what-a-port-is).

**Banner**{ #banner }: the one comment line above every ported function, which tools read:
`// Exact port of <name> (<BUILD> <MODULE> 0xADDR)`. See [Comments](../contributing/rules.md#comments).

**Baseline**{ #baseline }: the log of a green run of `main` that a [gate](#gate) compares a new run with.
See [The gates](../port/checking.md#the-gates).

**bgfx**{ #bgfx }: the rendering library the port draws with in place of the [GS](#gs), on Direct3D 11, Vulkan or
OpenGL. See [Building](../contributing/building.md).

**Bone names**{ #bone-names }: the game's skeleton nodes have Japanese names. The trunk runs `Bone_KOSI` (the hips,
the root), `Bone_HARA` (the spine), `Bone_MUNE` (the chest), `Bone_KUBI` (the neck) and `Bone_KAO` (the head).
See [The rig](../authoring-blender.md#the-rig).

**Boss**{ #boss }: the code's word for a colossus, as in `BossWork`, `SCRExecBossPreProcess` and the `BossStatus_`
records. See [A colossus](colossus.md).

**Boss Rush**{ #boss-rush }: an extra opened by clearing the game: the sixteen colossi one after another, in Normal,
Hard or Co-op. See [Boss Rush](../play/extras.md#boss-rush).

**Brain**{ #brain }: what a colossus does each tick. A colossus of the game runs the start function and loop its
definition names; a mod colossus runs a brain of its own in Lua. See [The brain](colossus.md#the-brain).

**Bridge**{ #bridge }: host glue in `src/link/bridges/`, kept apart from the ported code: calls between the game's
modules and through stored code words, the entry points of its threads, and the glue of PC upgrades such as co-op.
See [The rules](../contributing/rules.md#what-a-port-is).

**Buddha**{ #buddha }: the code's name for Malus's body: his model `buddha_A`, his start function `nico_buddhaStart` and
his missiles `SCRFuncBuddhaMissileMain`. His status record is `BossStatus_EVIS`. See [Codenames](#codenames).

## C

**Cell**{ #cell }: one of the game's named globals. The source reaches it by its `cell::` name and a mod by
`cell.<name>`, never by its address. See [Cells](../reference/data/cells.md).

**Chip**{ #chip }: one square of the open world's ground, 100 units across, in a grid of 60 by 60. The game streams the
chips near the camera in two levels of detail. See [A piece of the world's ground](../tutorials/terrain-chip.md).

**Codenames**{ #codenames }: these pages call the colossi by the names players use, Valus to Malus. The game's data
calls each by a code name, with a `BossStatus_<code>` record, and its functions and files mostly use the same word.

| | Colossus | Code name | Also in names |
|---|---|---|---|
| I | Valus | `MINOTOUR` | `minotaur_A` (his model), `nico_BossMinotaurAStart` |
| II | Quadratus | `MAMMOTH` | `mammoth`, `mammos`, `BOSS_A` |
| III | Gaius | `KNIGHT` | `Knight` (`nico_KnightBossStart`) |
| IV | Phaedra | `KIRIN` | `kirin` |
| V | Avion | `BIRD` | `bird` |
| VI | Barba | `MINOTOUR_B` | `minotaur_B`, `nico_BossMinotaurStart` (no letter) |
| VII | Hydrus | `EEL` | `eel`, [`unagi`](#unagi) |
| VIII | Kuromori | `YAMORI_B` | `yamori`, `yamori2` |
| IX | Basaran | `TORTOISE` | `tortoise`, [`kame`](#kame) |
| X | Dirge | `NARGA` | `narga` |
| XI | Celosia | `LEO` | `leo` |
| XII | Pelagia | `POSEIDON` | `poseidon` |
| XIII | Phalanx | `SNAKE_C` | `snake` |
| XIV | Cenobia | `CERBERUS` | `cerberus` |
| XV | Argus | `MINOTOUR_C` | `minotaur_C`, `nico_BossMinotaurCStart` |
| XVI | Malus | `EVIS` | `evis`, [`buddha`](#buddha) |

**ColRes**{ #colres }: the code's name for a collision file (`loadCdColResFile`). The repository's tools name these
files `.clb`; the code never uses that name. See [Game data](data.md#from-archive-to-records).

**Command**{ #command }: a script function that changes the game, named `SCRFunc...`, such as `SCRFuncSetGripDamage`.
See [NICO scripts](data.md#nico-scripts).

**Condition**{ #condition }: a script function that tests the game, named `SCRCondition...`, such as
`SCRConditionLessPlayerGrip`. See [NICO scripts](data.md#nico-scripts).

**Control status**{ #control-status }: a named state of a character, such as `SCRPlayerJump`, set with
`CharaCtrlSetScriptCtrlStatus` from a `ScriptCtrlDef_` [definition](#definition). What the character does with it is up
to its script. See [NICO scripts](data.md#nico-scripts).

**Co-op**{ #co-op }: two players on one screen split down the middle, each with a horse. See
[Co-op](../play/extras.md#co-op).

**Core**{ #core }: a mod API call marked Core keeps its name, arguments and results. Before one changes or goes, it is
[deprecated](#deprecated) for a release. See [Mods](../mods/index.md).

## D

**Damage class**{ #damage-class }: the part of a character that takes hits. A colossus reads it each tick for what
struck it, and it sizes each hit (`calcDamageClassWeightOutput`); Hard mode switches it to its hard damage table. See
[Weak points and damage](colossus.md#weak-points-and-damage).

**Definition**{ #definition }: a record in a [sheet](#sheet) that code looks up by name, never by address. Its prefix
says what it is: `ScriptCtrlDef_`, `ScrIntrDef_`, `SkelFocusDef_`, `MotionKind_`. See [Definitions](data.md#definitions).

**Demo**{ #demo }: the code's word for a cutscene. The game's demo state draws the letterbox bars, holds the player and
turns the HUD and pause off. See [Cutscenes](../tutorials/cutscenes.md).

**Deprecated**{ #deprecated }: a core call that will change or go in a named later API. A mod's first call of one
writes a line to its log. See [Breaking a call, deprecating one](../contributing/mod-api.md#breaking-a-call-deprecating-one).

**Developer mode**{ #developer-mode }: the setting `developer_mode = 1`, which turns on the tools for making mods: the
Mods window on <kbd>F12</kbd>, reloading a mod when its files are saved, and the colossus surface overlay.
See [Developer mode](../getting-started/developer-mode.md).

**DMA**{ #dma }: direct memory access, the console's transfers of memory to its other chips. The game sends its
chains of drawing packets to the [GS](#gs) this way (`iosDlTrans`); the port has a host equivalent.
See [The rules](../contributing/rules.md#what-a-port-is).

**Dormin**{ #dormin }: the voice in the shrine that speaks of the next colossus after each one falls. Its giant form,
group 136, is the template every colossus made in Blender takes the place of.
See [Dormin's lines and hints](../tutorials/shrine-lines-and-hints.md).

## E

**EE**{ #ee }: the Emotion Engine, the console's main processor (an R5900 core). The game's three
[modules](#module) run on it, and the port is a translation of their instructions. See
[The three modules](index.md#the-three-modules).

**Emission**{ #emission }: a ported function is emitted when the build compiles its body into the game: its file is
built and something calls it. Progress is measured by what is emitted, not by rows marked ported.
See [The tracking database](../contributing/rules.md#the-tracking-database).

**Experimental**{ #experimental }: a mod API call that may change in any release. A new call starts experimental, and
every change is listed in [API changes](../reference/api_changes.md). See [Mods](../mods/index.md).

## F

**Fiber**{ #fiber }: how the port runs the game's threads, standing in for the way the console switched between them.
Each runs until it [yields](#yield), then the next one runs. See [Inside gamecoreTick](tick.md#inside-gamecoretick).

**Field**{ #field }: one video field of the console, 1/50 s or 1/59.94 s. Each [tick](#tick) advances the game by one
field, whatever the display's rate. See [Fixed-step simulation](tick.md#fixed-step-simulation-smooth-display).

**Fly wall**: see [Push wall](#push-wall).

**Fog volume**{ #fog-volume }: a sphere or box placed by a stage that sets the fog while the camera is inside it.
Fog volumes do most of what makes one place look unlike another. See [Fog volumes](fog-and-light.md#fog-volumes).

**FUN_**{ #fun }: the name of a function the game's symbol tables leave unnamed, made from its address
(`FUN_4016eea0`). Once ported it gets a readable `display_name` in the [tracking database](#tracking-database).
See [The tracking database](../contributing/rules.md#the-tracking-database).

**Function pointer**{ #function-pointer }: a hookable function that takes a pointer to a function, which Lua cannot
make. `game.call` refuses it, and a hook cannot change that argument.
See [Reading the tables](../reference/functions/index.md#reading).

## G

**game.call**{ #gamecall }: calls one of the game's functions from Lua, by its name in the code. It works only from `on_tick`, an observer or a hook. See [game.call](../tutorials/hooks.md#gamecall).

**GAMECORE**{ #gamecore }: the [module](#module) that holds the game itself: the player, the colossi, stages, the
camera, menus. Its source is `src/gamecore/`. See [The three modules](index.md#the-three-modules).

**GameObject**{ #gameobject }: an object definition (`_GameObject`) that ties a character together: its skeleton,
collision, start motion and start function, under a name such as `LEO` or `CERBERUS`. See
[Building the body](colossus.md#building-the-body).

**Gate**{ #gate }: a headless run of the game on the retail disc whose log is compared with a [baseline](#baseline).
A maintainer runs the gates before a change to the game lands on `main`. See [The gates](../port/checking.md#the-gates).

**GIF**{ #gif }: the [GS](#gs)'s way in: packets that set its registers and carry the primitives it draws. The port
reads those packets in its GIF interpreter (`gif_interp_backend.h`). See [The rules](../contributing/rules.md#what-a-port-is).

**Grip**{ #grip }: the player's stamina, one number up to a maximum between 100 and 700. Each motion drains or refills
it at its own rate, and at 0 the player's control status becomes `SCRPlayerJump`. See [The grip gauge](climbing.md#the-grip-gauge).

**Group**{ #group }: a numbered bundle of game data, such as a character's or a stage's models, skeleton, motions,
textures and collision. A mod can add groups of its own or read one in place of the game's.
See [groups/ and textures/](../getting-started/folder-layout.md#groups-and-textures).

**GS**{ #gs }: the Graphics Synthesizer, the console's graphics chip. It keeps the frame buffer and textures in its own
memory and draws the primitives sent to it; the port draws with [bgfx](#bgfx) instead.
See [The rules](../contributing/rules.md#what-a-port-is).

## H

**Hard mode**{ #hard-mode }: the game's harder difficulty. `setGameHardMode` sets the flag and switches the damage
tables; a colossus gets a harder weak-point table, and some weak points exist only on Hard.
See [Weak points and damage](colossus.md#weak-points-and-damage).

**Headless**{ #headless }: a run with no window (`AOM_HEADLESS=1`), as the gates and the mod probes run. It reads and
writes no settings file. See [Running](../contributing/building.md#running).

**Hokora**{ #hokora }: Japanese for a shrine, and the code's word for [the shrine](#shrine): `ScrIntrDef_JUMP_HOKORA`
takes the player back there after a colossus falls.

**Hook**{ #hook }: Lua that runs when one of the game's functions is called: before it, after it, or in its place.
See [Hooks](../tutorials/hooks.md).

**Hookable function**{ #hookable-function }: a function of the game that a mod can hook or call by its name in the
code. See [Hookable functions](../reference/functions/index.md).

**Host**{ #host }: the computer the port runs on, and the port's code that is not the game's. Where the game's code
met the console, host code stands in for the hardware and for the way the console switched between threads. See [How the game works](index.md).

**Host equivalent**{ #host-equivalent }: host code that does what a piece of console hardware or plumbing did, such as
the sound mixer that stands in for the [SPU2](#spu2). Everything above that boundary is the game's own logic.
See [The rules](../contributing/rules.md#what-a-port-is).

**Hot**{ #hot }: a hookable function called more than about ten times a frame. `hook.add` refuses it; `hook.rule` and
`hook.observe` work on it. See [Hot and may-yield functions](../tutorials/hooks.md#hot-and-may-yield-functions).

## I

**IK**{ #ik }: inverse kinematics, bending a chain of [nodes](#node) so its end reaches a place, such as a foot onto
the ground. A skeleton file holds its IK chains. See [Feet on the ground](../tutorials/leg-ik.md).

**Interrupt**{ #interrupt }: a signal (`scriptIntrSignal`) that makes a script waiting on it jump to its handler, named
by a `ScrIntrDef_` [definition](#definition) such as `ScrIntrDef_DEAD_BOSS`. See [NICO scripts](data.md#nico-scripts).

**IOP**{ #iop }: the console's input/output processor, a second CPU with 2 MB of memory of its own. It runs the drivers
for the disc, the controllers, the memory card and sound; the port keeps the sound driver's logic
(`src/kernel/sound/iop/`) and has host equivalents for the rest. See [The rules](../contributing/rules.md#what-a-port-is).

**iScheduler**{ #ischeduler }: the game's small task table, run each tick, with room for three tasks. In this game
only the [sheet servicer](#sheet-servicer) registers one. See [Inside gamecoreTick](tick.md#inside-gamecoretick).

## K

**Kaisou**{ #kaisou }: the code's word for [Reminiscence](#reminiscence): `gstatKaisouMode` is set while it runs.

**Kame**{ #kame }: Japanese for a turtle or tortoise. Basaran's script functions are named `SCRFuncKame...` and work on
its `TortoiseWork`. See [Codenames](#codenames).

**KERNEL**{ #kernel }: the [module](#module) with threads, the frame loop, files and the disc, the controller and
memory. Its source is `src/kernel/`. See [The three modules](index.md#the-three-modules).

**Knight**{ #knight }: the code's name for Gaius, the third colossus. See [Codenames](#codenames).

**Koke**{ #koke }: in the player's motion names, a trip: `slope_koke_*` are his trips down a slope.
See [Push and fly walls](climbing.md#push-and-fly-walls).

## L

**Layout object**{ #layout-object }: an object a stage places from its layout table when it loads (`initlayout`), such
as a statue with its collision, or a [fog volume](#fog-volume). See [Objects placed in the world](../tutorials/placed-objects.md).

**Life**{ #life }: the health of the player or of a colossus. A colossus's life is its maximum less the damage taken by
each of its parts, and at 0 it dies. See [Weak points and damage](colossus.md#weak-points-and-damage).

**LuaLS**{ #luals }: the Lua language server. The definition files for it in `mods_sdk/annotations` let VS Code
complete and check a mod's use of the API. See [VS Code](../getting-started/vscode.md).

## M

**MANAGER**{ #manager }: the [module](#module) with models, motions, collision, the script system and file loading:
the engine. Its source is `src/manager/`. See [The three modules](index.md#the-three-modules).

**May yield**{ #may-yield }: a hookable function that can pause and let another game thread run. `game.call` refuses
it; hooks on it work. See [Hot and may-yield functions](../tutorials/hooks.md#hot-and-may-yield-functions).

**Minotaur**{ #minotaur }: the code's name for three colossi: `MINOTOUR` is Valus, `MINOTOUR_B` Barba and `MINOTOUR_C`
Argus. Their start functions are `nico_BossMinotaurAStart` (Valus), `nico_BossMinotaurStart` with no letter (Barba) and
`nico_BossMinotaurCStart` (Argus). See [Codenames](#codenames).

**Mod**{ #mod }: a folder in the game's `mods` folder with a `mod.json` and usually a `main.lua`, run in a Lua state of
its own. See [What a mod is](../getting-started/what-is-a-mod.md).

**Mod API**{ #mod-api }: the names the game gives a mod's Lua. Its version goes up by one with every change that can
break a mod, and each change is listed. See [API changes](../reference/api_changes.md).

**Module**{ #module }: one of the three programs the original game is made of, [KERNEL](#kernel), [MANAGER](#manager)
and [GAMECORE](#gamecore). They load into one memory space, and the source keeps them apart.
See [The three modules](index.md#the-three-modules).

**Mono**{ #mono }: the young woman Wander carries to the shrine to bring her back to life. Here she can also be
played: the game builds her from your copy of the game at the first start. See [Playing as Mono](../play/extras.md#playing-as-mono).

**Motion**{ #motion }: one animation of a character (an `.anb` file), with data the game reads while it plays, such as
how fast grip drains. A `MotionKind_` definition names a kind of motion. See [The grip gauge](climbing.md#the-grip-gauge).

## N

**NICO**{ #nico }: the name of the game's data archive, `NICO.DAT`, and of its script system (`src/manager/nico/`).
Many of the game's functions start `nico_`, such as the Knight's start function `nico_KnightBossStart`. See [NICO scripts](data.md#nico-scripts).

**NICO.DAT**{ #nicodat }: the one archive on the disc the game reads its data from. It loads in
[segments](#segment). See [Game data](data.md).

**NMO, NTO, NSO, SKB, ANB, NPE**{ #file-types }: the game's file types: a model, textures, a shadow model, a skeleton,
a motion and a particle effect. See [From archive to records](data.md#from-archive-to-records).

**Node**{ #node }: one joint of a skeleton. A model bends at its nodes, and its collision groups follow them.
See [Formats](../formats.md).

## O

**Observer**{ #observer }: a Lua function given to `hook.observe`, which gets every call of one game function in a
tick, in one list, once a tick before `on_tick`. It works on hot functions.
See [hook.observe](../tutorials/hooks.md#hookobserve-a-ticks-calls-at-once).

**Omake**{ #omake }: Japanese for a bonus. In the code: the bonus items a Time Attack win gives
(`_omakeGetFlagSet` marks one earned), and `omakeStat`, a block of the save's state with the clear counts and the Hard
mode flag.
See [Cells](../reference/data/cells.md).

**on_tick**{ #on_tick }: the mod callback that runs once a game tick, after the game's own tick.
See [on_tick](../tutorials/callbacks.md#on_tick).

**OP1, OP2**{ #op1 }: the game's two opening scenes. The quick gates play the first and the full gates the second
too. See [The gates](../port/checking.md#the-gates).

## P

**Pad script**{ #pad-script }: button presses at set frames, read from `AOM_PAD_SCRIPT`, as every gate run uses to
pass the first-start screen. See [The gates](../port/checking.md#the-gates).

**Pass**{ #pass }: one tick as the host's main loop runs it, from reading the controllers to sending the frame to the
GPU. Up to 4 run in one display frame. See [A pass](tick.md#a-pass).

**PC upgrade**{ #pc-upgrade }: a change to a ported body for something the original lacks: an option, an extra, mods.
It works only behind a setting and carries `// UPGRADED: <setting> -- ...` under the banner.
See [The rules](../contributing/rules.md#what-a-port-is).

**Port**{ #port }: the C++ for one function of the binary, reproducing its real logic. A function that cannot be
finished is a [skip](#skip) instead. See [What a port is](../contributing/rules.md#what-a-port-is).

**Preview**{ #preview }: an earlier build of the game (disc `SCPS_150.97`) that the port was first made from. A body
since brought up to [retail](#retail) carries `// RETAIL-UPGRADE: replaces PREVIEW ...`.
See [The rules](../contributing/rules.md#what-a-port-is).

**Probe**{ #probe }: a test mod under `tests/mods/` that `tools/run_mod_probes.py` runs headless and checks.
See [Checks](../contributing/mod-api.md#checks).

**PS2 address**{ #ps2-address }: an address in the console's memory as the game itself uses it, from 0 to 0xFFFFFFFF.
A mod's reads and writes through `mem` and struct views use them. See [Game data](../tutorials/game-data.md).

**Ptr32**{ #ptr32 }: a pointer field of a [struct view](#struct-view), 4 bytes as on the console. It reads as the
address it holds; `struct.deref` opens what it points to. See [Struct views](../reference/data/views.md).

**Push wall**{ #push-wall }: collision that counts only for some motions. Push walls (ACTION 25) and fly walls
(ACTION 26) stop a player who falls, trips down a slope or is blown off his hold; one on foot passes through.
See [Push and fly walls](climbing.md#push-and-fly-walls).

## R

**Records**{ #records }: an extra page with each colossus's Time Attack bests and story fight times, kept across every
save. See [Records](../play/extras.md#records).

**Relocation**{ #relocation }: a record in a module file that tells the loader which address to patch into an
instruction or a data word. The port reads them to learn which function or global an instruction really means.
See [What a port is](../contributing/rules.md#what-a-port-is).

**Reminiscence**{ #reminiscence }: a variant of [Time Attack](#time-attack) that refights a colossus under an old-film
look and gives no reward. The code calls it [kaisou](#kaisou). See [Display](../play/options.md#display).

**Re-struct**{ #re-struct }: rewriting a ported body's reads at a base address plus an offset as named fields of a
struct. It counts as a refactor, not a change of behaviour. See [Progress](../progress.md).

**Retail**{ #retail }: the game as sold. The port's only target is the European PlayStation 2 release, SCES-53326;
other releases are refused. See [Your copy of the game](../play/first-start.md).

**Rule**{ #rule }: a fixed change to one argument or the result of a game function, made by `hook.rule` in the game's
own code on every call, with no Lua. See [hook.rule](../tutorials/hooks.md#hookrule-a-change-with-no-lua).

## S

**Script object**{ #script-object }: an object the script system runs, a colossus or the stage streaming thread among
them. Each tick `execScript` runs every object's thread, in 16 groups. See [NICO scripts](data.md#nico-scripts).

**SE**{ #se }: a sound effect, one of the game's short sounds, played by name from its `SeList_` tables.
See [Sounds](../tutorials/input-screen-sound-text.md#sounds).

**Segment**{ #segment }: a piece of `NICO.DAT` that loads as one, made of [sheets](#sheet). The stages are segments.
See [Game data](data.md).

**Sheet**{ #sheet }: a typed table of records in a segment, which code finds by name; a sheet's own name starts `SH_`.
Each type of sheet carries the function that loads its entries. See [Game data](data.md).

**Sheet servicer**{ #sheet-servicer }: the thread (`sheetRequestServicerThread`) that takes load and unload requests and
streams segments from the disc, beside the game rather than stopping it. See [Loading one stage](stages.md#loading-one-stage).

**Shrine**{ #shrine }: the Shrine of Worship, where Wander wakes after each colossus falls and Dormin speaks of the
next. Time Attack starts at its idols. The code calls it [hokora](#hokora). See [Dormin's lines and hints](../tutorials/shrine-lines-and-hints.md).

**Sigil**{ #sigil }: the glowing mark on a colossus's weak point. In co-op the colossi get extra sigils, weak points
of their own read from `coop_sigil_table.h`. See [Sigils, mask and eyes](../tutorials/colossus-from-a-model.md#3-sigils-mask-and-eyes).

**Skip**{ #skip }: the state of a function in the [tracking database](#tracking-database) that is not ported, with a
specific reason, such as a raw console-hardware function. See [What a port is](../contributing/rules.md#what-a-port-is).

**SPU2**{ #spu2 }: the console's sound chip: 2 MB of sound memory and the voices that play from it. The port mixes the
voices itself in its place (`spu2_backend.h`). See [The rules](../contributing/rules.md#what-a-port-is).

**Stage**{ #stage }: a segment of game data that an [area](#area) needs. The stage manager keeps the stages around the
camera loaded and drops the others, so the land streams in without a loading screen. See [Stages](stages.md).

**Stamina**: see [Grip](#grip).

**Struct view**{ #struct-view }: a Lua view of one of the game's structs at an address: its fields by their names in
the code. Reading a field reads memory now; assigning writes it. See [Struct views](../reference/data/views.md).

**Sword's light**{ #swords-light }: the beam of the raised sword, which gathers when it points toward the next
colossus and makes weak points glow. It deals no damage. See [The sword's light](../tutorials/world-map-progress.md).

## T

**Tick**{ #tick }: one step of the game: everything the console did in one video [field](#field). `on_tick` runs once
a tick, whatever the display's rate. See [One frame](tick.md).

**Time Attack**{ #time-attack }: after a clear, a colossus fought again against a time limit, started at its idol in the
shrine. Beating the limit unlocks an item, with limits and items of its own on Hard. See [Records](../play/extras.md#records).

**Tracking database**{ #tracking-database }: the maintainers' database, with a row for every function of the binary: its
state, its file and notes. See [The tracking database](../contributing/rules.md#the-tracking-database).

## U

**Unagi**{ #unagi }: Japanese for an eel. Hydrus's functions are named both `eel` and `unagi`, as in
`nico_unagiBossStart`. See [Codenames](#codenames).

**UNRECOVERABLE**{ #unrecoverable }: the comment that marks a fact the binary cannot decide: it names the fact, says
why, and labels the choice made as a choice. See [What a port is](../contributing/rules.md#what-a-port-is).

## V

**Variation**{ #variation }: which set of stages the world streams. Each area record holds one entry per variation,
and a change reloads the near areas. See [Other paths](stages.md#other-paths).

**VIF**{ #vif }: the way into [VU1](#vu1): its packets unpack data into VU1's memory and start a microprogram there.
See [The rules](../contributing/rules.md#what-a-port-is).

**VU0**{ #vu0 }: one of the console's two vector units, which the game's code uses as a coprocessor for vector and
matrix maths. The port translates those instructions with `vu0_intrinsics.h`, to the same bits. See [The rules](../contributing/rules.md#what-a-port-is).

**VU1**{ #vu1 }: the second vector unit. It runs the game's microprograms (`src/manager/vu1_microcode/`), which prepare
models, particles and shadows for the [GS](#gs); the port draws them with bgfx instead.
See [The rules](../contributing/rules.md#what-a-port-is).

## W

**Wander**{ #wander }: the hero of the original game. The code calls him the player (`PlayerWork`, `setPlayerGrip`).
See [Playing as Mono](../play/extras.md#playing-as-mono).

**Weak point**{ #weak-point }: a place where a sword strike damages a colossus. It is not an object of its own but a mark
in the [attribute](#attribute) of the triangles that make it up. See [Weak points and damage](colossus.md#weak-points-and-damage).

**Work**{ #work }: the code's word for an object's working memory: a struct of its state, such as `BossWork` for a
colossus or `PlayerWork` for the player. See [The brain](colossus.md#the-brain).

## X

**XFF**{ #xff }: the file format of the game's three modules (`KERNEL.XFF`, `MANAGER.XFF`, `GAMECORE.XFF`): sections
and [relocations](#relocation), so a module can load at any address. The files inside `NICO.DAT` come in XFF
containers too. See [The three modules](index.md#the-three-modules).

## Y

**Yield**{ #yield }: a thread's pause: it gives way until the next tick, or until what it waits for is ready, and the
next thread runs. A function that may yield cannot be called with `game.call`. See [One frame](tick.md).
