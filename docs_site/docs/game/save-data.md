# Save data

A save is written to a memory card, as on the console. The MANAGER module's card thread owns the card: it lays out
the save file, checks it and writes it, and GAMECORE hands it two blocks to store, the **game data** and the
**options**. This page describes the file that comes out, for anyone writing a tool that reads or edits saves.
Where the saves are kept on each system is in [Saves and settings](../play/saves.md).

Numbers in the files are little-endian, as the console stores them. Offsets are in hexadecimal.

## The files

The game keeps everything in one directory on the card, `BESCES-53326nico` (the cell `mcSaveDirPath`), which holds
three files:

| File | Size | Holds |
|---|---|---|
| `BESCES-53326nico` | `0x37C00` bytes | The **main file**: a header, the options and ten saves |
| `icon.sys` | As in the game data | The card's icon description |
| `boy_blk.ico` | As in the game data | The card's icon |

The two icon files are copied byte for byte from `NICO.DAT` (its direct files 0 and 1), and are written again only
when one is missing or its size differs. Everything a tool needs is in the main file.

```mermaid
flowchart LR
    MENU["save screen<br/>mcCardIoScript"] --> REQ["mcSaveGameData<br/>a request"]
    REQ --> W["mcSaveGameDataWorker<br/>the card thread"]
    W --> GS["gStatMcSave<br/>game data"]
    W --> GO["gOptionMcSave<br/>options"]
    GS --> MW[mcWrite]
    GO --> MW
    W --> IO["iosMcWriteFile<br/>the card"]
    MW --> IO
```

`initMcManager` <a class="aom-src" href="aom-src:src/manager/save/memory_card.h#initMcManager" title="The source on GitHub" aria-label="Source"></a>
starts the card thread, `mcManager` <a class="aom-src" href="aom-src:src/manager/save/memory_card.h#mcManager" title="The source on GitHub" aria-label="Source"></a>,
and is given three lists by GAMECORE: the icon files, the option handlers (`gOptionMcSave`, `gOptionMcLoad`) and the
game handlers (`gStatMcSave`, `gStatMcLoad`). Each request (`mcSaveGameData`, `mcLoadGameData` and the rest) posts a
command to the thread and waits for its result. A handler reads or writes its block through `mcWrite` and `mcRead`
<a class="aom-src" href="aom-src:src/manager/save/memory_card.h#mcWrite" title="The source on GitHub" aria-label="Source"></a>,
which keep a file offset and complain when a block runs past the space reserved for it.

## The main file

<figure id="main-file" class="aom-shot aom-diagram" markdown style="--room: 1rem; --ratio: 1288 / 656; --phone: 1288 / 546; --pin1: 43.29% 78.9% auto 2.2%; --key1: #3e8ec7; --pin2: 43.29% 55% auto 22.0%; --key2: #9a72c9; --pin3: 43.29% 16.1% auto 64.5%; --key3: #3a9a50; --pin4: 89.6% 76% auto 3.1%; --key4: #2a9d8f; --pin5: 89.6% 48.4% auto 32.2%; --key5: #c9772b; --pin6: 89.6% 15% auto 60.0%; --key6: #d9534f">

<svg viewBox="0 -36 1288 656" preserveAspectRatio="xMidYMin slice" role="img" aria-label="The main file as a bar: a header, the options and ten equal saves. One save is opened below: a small record at its start, a gap, the large game data and an unused rest. A block marked in red sits in the header, in the record and near the end of the game data.">
<path d="M40 90H1248V180H40Z" style="stroke: rgba(var(--aom-ink), 0.4); stroke-width: 2px"/><path d="M750 180L40 340M830 180L1248 340" style="stroke: rgba(var(--aom-ink), 0.4); stroke-width: 2px; stroke-dasharray: 8 8"/><path d="M40 340H1248V430H40Z" style="stroke: rgba(var(--aom-ink), 0.4); stroke-width: 2px"/><text x="80" y="68">0x0</text><text x="276" y="68">0x400</text><text x="470" y="68">0x800</text><text x="1160" y="68">0x37C00</text><text x="80" y="476">+0x0</text><text x="380" y="476">+0x400</text><text x="1160" y="476">+0x5800</text>
<g><rect x="40" y="90" width="180" height="90" style="fill: var(--key); fill-opacity: 0.25"/></g>
<g><rect x="226" y="90" width="180" height="90" style="fill: var(--key); fill-opacity: 0.25"/></g>
<g><rect x="414" y="90" width="80" height="90" style="fill: var(--key); fill-opacity: 0.25"/><rect x="498" y="90" width="80" height="90" style="fill: var(--key); fill-opacity: 0.25"/><rect x="581" y="90" width="80" height="90" style="fill: var(--key); fill-opacity: 0.25"/><rect x="665" y="90" width="80" height="90" style="fill: var(--key); fill-opacity: 0.25"/><rect x="748" y="90" width="80" height="90" style="fill: var(--key); fill-opacity: 0.25"/><rect x="832" y="90" width="80" height="90" style="fill: var(--key); fill-opacity: 0.25"/><rect x="916" y="90" width="80" height="90" style="fill: var(--key); fill-opacity: 0.25"/><rect x="999" y="90" width="80" height="90" style="fill: var(--key); fill-opacity: 0.25"/><rect x="1083" y="90" width="80" height="90" style="fill: var(--key); fill-opacity: 0.25"/><rect x="1166" y="90" width="80" height="90" style="fill: var(--key); fill-opacity: 0.25"/></g>
<g><rect x="44" y="340" width="150" height="90" style="fill: var(--key); fill-opacity: 0.25"/></g>
<g><rect x="330" y="340" width="620" height="90" style="fill: var(--key); fill-opacity: 0.25"/></g>
<g><rect x="100" y="90" width="60" height="90" style="fill: var(--key); fill-opacity: 0.9; stroke: none"/><rect x="89" y="340" width="60" height="90" style="fill: var(--key); fill-opacity: 0.9; stroke: none"/><rect x="850" y="340" width="96" height="90" style="fill: var(--key); fill-opacity: 0.9; stroke: none"/></g>
</svg>
<svg viewBox="0 -36 1288 656" aria-hidden="true">
<g><path d="M150 248L70 166"/><circle cx="70" cy="166"/></g>
<g><path d="M402 248L352 166"/><circle cx="352" cy="166"/></g>
<g><path d="M956 248L955 166"/><circle cx="955" cy="166"/></g>
<g><path d="M150 552L172 416"/><circle cx="172" cy="416"/></g>
<g><path d="M540 552L540 416"/><circle cx="540" cy="416"/></g>
<g><path d="M898 552L898 416"/><circle cx="898" cy="416"/></g>
</svg>

- Header
- Options
- Ten saves
- Record
- Game data
- Stat block

<figcaption markdown>

The main file, and one of its saves opened: not to scale. The [stat block](#the-stat-block) is kept three times: in the header for the last save written, in each record, and at the end of the game data. The numbers are offsets, in the lower bar from the start of the save; plain gaps carry nothing.

</figcaption>
</figure>

| Offset | Size | Holds |
|---|---|---|
| `0x0000` | `0x98` | The [header record](#records) |
| `0x0098` | `0x368` | Not written once the file exists |
| `0x0400` | `0x88` | The [options](#the-options) |
| `0x0488` | `0x378` | Not written once the file exists |
| `0x0800 + n × 0x5800` | `0x98` | Save *n*'s [record](#records), *n* from 0 to 9 |
| `0x0898 + n × 0x5800` | `0x368` | Not written once the file exists |
| `0x0C00 + n × 0x5800` | `0x3C90` | Save *n*'s [game data](#the-game-data) |
| `0x4890 + n × 0x5800` | `0x1770` | The rest of the `0x5400` bytes reserved for save *n*'s game data; not written |
| `0x37800` | `0x400` | Not written once the file exists |

Each save takes a block of `0x5800` bytes: its record, then its game data `0x400` bytes later. The last block ends at
`0x37800`; nothing reads or writes the last `0x400` bytes of the file.

The file is made whole on the first save. `mcSaveGameDataWorker` <a class="aom-src" href="aom-src:src/manager/save/mc_game_data_workers.h#mcSaveGameDataWorker" title="The source on GitHub" aria-label="Source"></a>
creates it and writes all `0x37C00` bytes at once. On the console the first word of that write is the worker's own
address and the rest is whatever was in memory; Awakening of Mono writes a handle for the worker and then zeros.
Every byte the game later reads is written again before it is read, so these bytes carry nothing.

The worker writes a save in pieces, and marks its record empty first. On the console, pulling the card out in the middle
loses that save, the old one included. Awakening of Mono makes the changes in a copy of the main file, which takes its
place once every piece is written: a save that fails leaves the old one as it was.

!!! warning "A main file of the wrong size is replaced"
    When the save worker finds no main file, or one whose size is not exactly `0x37C00`, it deletes it and makes a
    new one. That empties all ten saves. A tool that edits the file must keep its size. Awakening of Mono first keeps
    the old file as `save_damaged.bak`, beside the `BESCES-53326nico` folder.

## Records

The header and each save have a record of `0x98` bytes:

| Offset | Size | Holds |
|---|---|---|
| `+0x00` | 10 | The magic `MCSTAT047` with its closing zero (the cell `mcStatMagic`) |
| `+0x0A` | 2 | Zero |
| `+0x0C` | 4 | 1 when the record holds a save, 0 when it is empty |
| `+0x10` | 4 | Header: the save written last, 0 to 9. A save's record: 0 |
| `+0x14` | 4 | Zero |
| `+0x18` | `0x70` | A copy of the save's [stat block](#the-stat-block) |
| `+0x88` | 10 | The magic again |
| `+0x92` | 6 | Zero |

The save and load screens are drawn from the records alone: a save's place on the map, play time, colossi, clears
and Hard mode mark come from its record's stat block, and its game data is not read
(`updateUIListEntries` <a class="aom-src" href="aom-src:src/gamecore/ui/ui_list_entries.h#updateUIListEntries" title="The source on GitHub" aria-label="Source"></a>).
The header's stat block is the last save's, with extra bits set (below); the game reads it at boot.

## The stat block

The stat block is `0x70` bytes. The live copy is the cell `omakeStat` (the code calls it the omake stat, the bonus
record); the game data holds one at `+0x3C20`, and each record holds one at `+0x18`.

| Offset | Size | Holds |
|---|---|---|
| `+0x00` | 1 | The place saved at: the save point's place id, 99 when the save was not made at one |
| `+0x01` | 1 | [Flag bits](#flag-bits) |
| `+0x02` | 8 | The bonus items earned (`omakeGetFlags`): one bit per item, set by `_omakeGetFlagSet` |
| `+0x0A` | 10 | The bonus items in use (`omakeSelectFlags`): one bit per item. Items 1 to 4, 5 to 7 and 8 to 14 are three groups; `_omakeSelectFlagSet` clears the rest of an item's group |
| `+0x14` | 4 | Play time (`savedGameTime`): the game clock in video fields; the save list shows it |
| `+0x18` | 4 | `bossClearCnt`: the row of the colossus the story is on (`setBossClearCnt`, with game work word 8); the save list shows it |
| `+0x1C` | 4 | `gameClearCnt`: how many times the game was finished. The save list shows it plus one, up to 99 |
| `+0x20` | 4 | 1 when a save of *Ico* was on a card at boot and the game was then started new (`gameDataExistIcoData`, set by `omakeStatInit`) |
| `+0x24` | 4 | Hard mode (`gameHardMode`); the save list marks a Hard mode save |
| `+0x28` | 8 | The clock at the save (`savedClock`), as the console's clock gives it: status, seconds, minutes, hours, 0, day, month, two-digit year, in BCD and in Japan time |
| `+0x30` | `0x40` | The Time Attack bests (`timeAttackBestTimes`): one float per row of `SH_BossStatusDEFAULT`, room for 16. 0 means no time yet; a lower time replaces it (`time_attack_set_best_time`) |

When a save is written, `gStatMcSave` puts the place, the play time and the clock into the game data's copy, and
`mcSaveGameDataWorker` copies that copy into the records.

### Flag bits

The byte at `+0x01` holds bits 8 to 15 of the block's first 64-bit word:

| Bit | Holds |
|---|---|
| 8 | Set at the end of the game, before the save made there (`setClearGameHotStartFlag`). Loading a save with it set starts a New Game that keeps the save's state, and clears it |
| 9 | The game has been finished. Header only |
| 10 | Every Normal Time Attack reward is earned. Header only |
| 11 | Every Hard Time Attack reward is earned. Header only |
| 12 | The display ran at 50 Hz when the save was made. Header only |
| 13 to 15 | The language code the game ran in. Header only |

The worker sets bits 9 to 15 as it writes the header, after the save's own record and game data are written, so the
header is where to read them. Bit 9 comes from `mcSetGameClearFlag` <a class="aom-src" href="aom-src:src/manager/save/mc_game_clear_flag.h#mcSetGameClearFlag" title="The source on GitHub" aria-label="Source"></a>
or a clear count above 0, bits 10 and 11 from `mcSetCompleteTimeAttack` <a class="aom-src" href="aom-src:src/manager/save/time_attack_save.h#mcSetCompleteTimeAttack" title="The source on GitHub" aria-label="Source"></a>.
Reading the card back, `mcGetMainDataInfoWorker` sets the cells `mcGameClearFlag`, `mcCompleteTimeAttack1` and
`mcCompleteTimeAttack2` from bits 9 to 11. At boot, `bootChooseLangScript` <a class="aom-src" href="aom-src:src/gamecore/boot/boot_choose_lang_script.h#bootChooseLangScript" title="The source on GitHub" aria-label="Source"></a>
takes the language from the newest header (by its clock) through `mcBootGetDisplayMode` and skips the language
menu. `mcBootGetDisplayMode` also reads bit 12; nothing uses it.

## The game data

A save's game data is the image the game keeps in the cell `checkpointSaveImage`, `0x3C90` bytes, written and read
whole. `gStatCheckPointSaveCore` <a class="aom-src" href="aom-src:src/gamecore/gamestat/gstat_checkpoint_save_core.h#gStatCheckPointSaveCore" title="The source on GitHub" aria-label="Source"></a>
fills it at each checkpoint; when the save screen opens at a save point, `memoryCardSaveScript` <a class="aom-src" href="aom-src:src/gamecore/ui/memory_card_save_script.h#memoryCardSaveScript" title="The source on GitHub" aria-label="Source"></a>
fills it again first. `gStatMcSave` <a class="aom-src" href="aom-src:src/gamecore/save/gstat_save.h#gStatMcSave" title="The source on GitHub" aria-label="Source"></a>
writes it, `gStatMcLoad` <a class="aom-src" href="aom-src:src/gamecore/save/save_data.h#gStatMcLoad" title="The source on GitHub" aria-label="Source"></a>
reads it back, and `gStatCheckPointLoad` <a class="aom-src" href="aom-src:src/gamecore/save/gstat_save.h#gStatCheckPointLoad" title="The source on GitHub" aria-label="Source"></a>
copies it into the game.

| Offset | Size | Holds |
|---|---|---|
| `0x0000` | `0x50` | The game flags (`gameFlags`): 640 bits (`_gameFlagChk`). Flags 626 to 632 are cleared in the saved copy |
| `0x0050` | `0x14` | Unknown: nothing found writes it |
| `0x0064` | `0x68` | The game work (`gameWork`): 26 words. See [below](#game-work) |
| `0x00CC` | `0x128` | Unknown: nothing found writes it |
| `0x01F4` | `0x190` | The fruit taken (`fruitsFlags`): bit *tree* × 32 + *fruit*, 100 trees (`fruitsFlagSet`) |
| `0x0384` | `0x320` | The white tails eaten (`tailsFlags`): bit *area* × 64 + *lizard*, 100 areas (`tailsFlagSet`) |
| `0x06A4` | `0x320` | The lizards killed (`gexsFlags`): the same numbering, set as a killed lizard sinks (`gexsFlagSet`) |
| `0x09C4` | `0x24C` | The back-stage block (`backStageCheckPointSave`): at `+0x00` a game object's record (object id, position, rotation), at `+0x24` a second record of that shape, at `+0x48` the boss save area, where a colossus keeps each part's damage ([A colossus](colossus.md)) |
| `0x0C10` | `0x2D00` | The sprite log: the ring of 8-byte records the map draws its trail from |
| `0x3910` | `0x300` | Unknown: nothing found writes it |
| `0x3C10` | `0x0C` | The sprite log's status |
| `0x3C1C` | 1 | The stage segment variation at the checkpoint (`gStatCheckPointSave` passes `stagemanager_getSegmentVariation`) |
| `0x3C1D` | 3 | Unknown |
| `0x3C20` | `0x70` | The [stat block](#the-stat-block) |

`gameFlagCheckPointSave` <a class="aom-src" href="aom-src:src/gamecore/gamestat/game_flags.h#gameFlagCheckPointSave" title="The source on GitHub" aria-label="Source"></a>
copies the flags, the game work, the three flag tables and the stat block from the cells named above, which the
[Cells](../reference/data/cells.md) page lists. The unknown spans are saved as they are in memory; no code found
reads them back.

Which colossi have fallen is in the game flags: each colossus's row in `SH_BossStatusDEFAULT` names a game flag at
its `+0x18`, and `bossStatSetDeadBoss` <a class="aom-src" href="aom-src:src/gamecore/boss/boss_status_records.h#bossStatSetDeadBoss" title="The source on GitHub" aria-label="Source"></a>
clears that flag when the colossus falls.

### Game work

| Word | Holds |
|---|---|
| 8 | The row of `SH_BossStatusDEFAULT` the story is on, -1 for none |
| 9, 10 | When the last white tail was eaten, in seconds (high word, low word), from `setTailCutTime`. The tails grow back once enough time has passed since |
| 11 | The player's maximum life, a float, at most 570 |
| 12 | The player's maximum grip, a float |

The other words are read and written by `_gameWorkChk` and `_gameWorkSet`; this page does not settle them.

## The options

The options are the cell `optionFlags`: 34 words, `0x88` bytes, at `0x400` in the main file. There is one copy per
main file, shared by its ten saves, and it holds only what the console's Options menu sets.
`gOptionMcSave` <a class="aom-src" href="aom-src:src/gamecore/save/gstat_save.h#gOptionMcSave" title="The source on GitHub" aria-label="Source"></a>
writes it with every save; `gOptionMcLoad` <a class="aom-src" href="aom-src:src/gamecore/ui/option.h#gOptionMcLoad" title="The source on GitHub" aria-label="Source"></a>
reads it, applies it with `optionMenuParamSetLoadData` and keeps the old values if the read fails. At boot,
`st_mcBootChk` <a class="aom-src" href="aom-src:src/gamecore/boot/st_mc_boot_chk.h#st_mcBootChk" title="The source on GitHub" aria-label="Source"></a>
can read it from the card holding the newest save.

| Word | Holds |
|---|---|
| 0 | Unknown: no code reads it by number |
| 1 | Brightness |
| 2 | Wide screen |
| 3 | Sound mode |
| 4, 5 | Screen offset, x and y |
| 6 | Progressive output |
| 7 to 16 | The button assignment, copied to the player's button context; 12, 13 and 14 also set the boss look, zoom and look keys (`setBossInterestKey`, `setZoomKey`, `setInterestKey`) |
| 17 | Vibration |
| 18, 19 | Free camera reversed up and down, left and right |
| 20 | Free camera turn speed ratio |
| 21, 22 | Aiming reversed up and down, left and right |
| 23 to 33 | Unknown: no code reads them by number |

The options Awakening of Mono adds are kept in the settings file, `aom_settings.ini`, never in the save. Its Options
menu still leaves the original words as the console's menu would, so the card's copy stays what the game expects.

## Saving, step by step

`mcSaveGameDataWorker` writes a save in this order:

1. If the card has no `BESCES-53326nico` directory, it makes one; if the main file is missing or the wrong size, it
   makes it whole (above).
2. It writes save *n*'s record empty: zeros and the two magics.
3. It runs the game handler, `gStatMcSave`, which writes the game data at `0x0C00 + n × 0x5800`.
4. It writes save *n*'s record again, marked as holding a save, with the stat block.
5. It writes the header empty, runs the option handler, `gOptionMcSave`, which writes the options at `0x400`, and
   writes the header again: marked, with *n* as the save written last and the stat block with its extra bits.
6. It writes `icon.sys` and `boy_blk.ico` if either is missing or the wrong size.

The record goes back to empty before the data is written, so a save cut off half way reads as an empty save.

## Loading

- `mcGetMainDataInfoWorker` <a class="aom-src" href="aom-src:src/manager/save/mc_game_data_workers.h#mcGetMainDataInfoWorker" title="The source on GitHub" aria-label="Source"></a>
  reads the header and the ten records for the save and load screens. A record whose two magics are not both
  `MCSTAT047` is taken as empty. It also checks the card's free space: with the files already on the card counted,
  a card without room for a whole save is reported full.
- `mcLoadGameDataWorker` <a class="aom-src" href="aom-src:src/manager/save/mc_game_data_workers.h#mcLoadGameDataWorker" title="The source on GitHub" aria-label="Source"></a>
  runs `gStatMcLoad`, which reads the save's game data into the image and sets the game clock and saved clock from
  its stat block. It does not read the record again.
- `mcLoadGameData` keeps the loaded save's clock, so `mcGetLastSaveGameDataIndex` <a class="aom-src" href="aom-src:src/manager/save/memory_card.h#mcGetLastSaveGameDataIndex" title="The source on GitHub" aria-label="Source"></a>
  can put the cursor on that save next time; failing that, on the header's last save.

Deleting a save (`mcDeleteGameDataWorker` <a class="aom-src" href="aom-src:src/manager/save/mc_game_data_workers.h#mcDeleteGameDataWorker" title="The source on GitHub" aria-label="Source"></a>)
writes its record empty. Its game data stays in the file, and the header is not changed.

!!! note "No checksum"
    Nothing in the game computes a checksum. The magic in each record, the main file's size and the free-space check
    are all the validation there is; a tool that keeps the layout can change any value.

## How Awakening of Mono keeps the card

The card is a folder. The console's card functions are replaced by host ones in
`mc_backend.h` <a class="aom-src" href="aom-src:src/kernel/save/mc_backend.h#iosMcWriteFile" title="The source on GitHub" aria-label="Source"></a>
that work on ordinary files, so the card's directory is a folder and its files are files of the same names and sizes.

- Only the first card slot has a card; the second always reports none.
- The card is `saves/page01` in the data location, with one folder per save page (`page01`, `page02` and on): each
  page is a card of its own, with its own main file and ten saves. The settings file's `save_pages` sets how many
  pages there are (10 when empty), and `save_page` remembers the one last used. With `pc_save_ui` set to 0 the card
  is `saves` itself and there are no pages. Co-op keeps its own cards under `saves/coop`.
- The work is done at once: a command is finished before the game first waits on it.
- The free space reported is the drive's, up to 8000 KB, the size of an empty 8 MB card; with `pc_save_ui` set to
  0 it is always 8000 KB.
- A host card function answers with the console's own result codes: 0 done, 1 no card, 6 no such file, 7 already
  there, 8 any other error.

The full path of the first page's main file is therefore
`saves/page01/BESCES-53326nico/BESCES-53326nico`.

### The port's own files

When `gStatMcSave` or `gStatMcLoad` succeeds, the port also writes or reads files of its own in the card directory,
beside the main file (`mcHostCallHandler` in `link/bridges/frontend_mc_save.h`):

| File | Holds |
|---|---|
| `character.dat` | Ten records of 64 bytes, one per save (below) |
| `save_mods.txt` | Per save, the mods in force when it was made, as `id version`, and in `#name` lines the name each had then (see [Saves and records made with mods](../getting-started/installing.md#saves-and-records-made-with-mods)) |
| `mod_state_n.txt` | The mods' own saved state for save *n*, counted from 0 (see [Saved progress](../tutorials/world-map-progress.md#saved-progress)) |
| `coop.dat` | On a co-op card only: per save, the second player's maximum life and grip, look, difficulty and pickups |

Each record in these files is bound to its save by a 32-bit FNV-1a hash of the save's `0x3C90` bytes of game data as
they are in the main file. A record whose hash does not match the save now there is not used, so a save changed by a
tool keeps its game data but loses what the port kept beside it.

A `character.dat` record (`saveCharacterWrite` in `save_character_backend.h`
<a class="aom-src" href="aom-src:src/gamecore/ui/save_character_backend.h#saveCharacterWrite" title="The source on GitHub" aria-label="Source"></a>):

| Offset | Size | Holds |
|---|---|---|
| `+0x00` | 4 | The magic `AOCH` |
| `+0x04` | 4 | The version, 3 |
| `+0x08` | 4 | The hash of the save's game data |
| `+0x0C` | 44 | The character the save is played with, ending in a zero |
| `+0x38` | 4 | The rider's look: 0 Journey, 1 Untouched, 2 Possessed |
| `+0x3C` | 4 | The colossi felled as Mono in this playthrough, one bit per colossus, for the achievements |
