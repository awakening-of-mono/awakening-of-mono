# Sound and music

On the console, sound is split between two processors. The game, on the main processor (the EE), decides what
to play. The sound processor (the IOP) runs the game's sound driver, which drives the SPU2 sound chip. The port keeps
the game's side and the driver as the game's own code. Host code stands in only for the chip, the link between the
two processors and the speakers.

## From trigger to speaker

```mermaid
flowchart TD
    subgraph EE["The game: EE"]
        T["objects, motions, menus<br/>sePlay3D, sePlaySystemSound"] --> R["sndSepReq<br/>32 effect records"]
        R --> ST["sndSepTickProc<br/>Sg2SepPlay"]
        P["sound packages<br/>ambient, fight, cutscene, event"] --> C["3 stream channels<br/>processAnimControlEntities"]
        C --> A["3 ADPCM streams<br/>adpcmSchedulerTask"]
        ST --> SQ["Sg2CtrlTickProc<br/>sequencer, voice slots"]
        SQ --> Q["command ring<br/>Sg2RemoteSend"]
        A --> Q
    end
    A --> D["disc reads<br/>sheetFsLoadAdpcmInt"]
    Q --> RPC["Sg2RemoteTickProc<br/>one call a field"]
    subgraph IOPS["The sound processor: IOP"]
        RPC --> DRV["SG2IOPM1<br/>the sound driver"]
        D --> RAM[("IOP RAM<br/>stream rings")]
        RAM --> DRV
    end
    DRV --> SPU["SPU2<br/>48 voices, reverb"]
    SPU --> OUT(["audio device"])
```

Sound runs on two clocks:

- **Once a game tick**, in `gamecoreTick` (see [One frame](tick.md)): `sndSepTickProc` <a class="aom-src" href="aom-src:src/kernel/sound/sg2_seq.h#sndSepTickProc" title="The source on GitHub" aria-label="Source"></a>
  starts and ends sound effects, `execScript` runs the objects that ask for sounds, then
  `adpcmSchedulerTask` <a class="aom-src" href="aom-src:src/manager/audio/adpcm_channel_control.h#adpcmSchedulerTask" title="The source on GitHub" aria-label="Source"></a>
  runs the music and ambience and moves the streams along. `adpcmMgrInit` stores that task in a KERNEL cell
  (`schedAdpcmFunc`); the frame loop calls it there, not through the iScheduler task table.
- **Once a field** (1/50 s or 1/59.94 s), on the vscheduler thread, `initTimingSystem` <a class="aom-src" href="aom-src:src/kernel/thread/scheduler.h#initTimingSystem" title="The source on GitHub" aria-label="Source"></a>
  calls `tickProcSound` <a class="aom-src" href="aom-src:src/kernel/sound/sg2_seq.h#tickProcSound" title="The source on GitHub" aria-label="Source"></a>
  and then `adpcmVolumePitchTick` <a class="aom-src" href="aom-src:src/manager/audio/adpcm_channel_control.h#adpcmVolumePitchTick" title="The source on GitHub" aria-label="Source"></a>,
  which moves each stream's volume, pan and pitch one step. `tickProcSound` runs the sound library's tick table
  (`Sg2CtrlTickProc`) in order: the players (`Sg2SmfpTickProc`, `Sg2SepTickProc`, `Sg2ModTickProc`), the voice
  slots (`Sg2SlotTickProc`), then `Sg2RemoteTickProc` <a class="aom-src" href="aom-src:src/kernel/sound/sg2_remote.h#Sg2RemoteTickProc" title="The source on GitHub" aria-label="Source"></a>,
  which sends the commands queued since the last field to the driver in one call. While the scheduler is stopped,
  `tickProcSound` mutes the master volume and skips the tick.

## What runs on PC

| On the console | In the port |
|---|---|
| The game's sound code on the EE: requests, sequencer, stream manager | The game's own code, ported |
| The call that carries the commands to the IOP (`sceSifCallRpc`) | Host code: it first advances the SPU2 by one field, then copies the commands into the driver's buffer, wakes the driver's thread and runs the IOP until all its threads wait |
| SG2IOPM1, the sound driver on the IOP | The game's own driver, ported. Its threads are fibers on a scheduler of their own. After the driver starts they run only from that call, so the driver moves on the game's clock |
| IOP memory | A model of its 2 MB; disc reads for streams land in it (`iosIopRead`) |
| The libsd library and the SPU2 chip | A mixer written from the chip's public documentation <a class="aom-src" href="aom-src:src/kernel/sound/spu2_backend.h#advanceField" title="The source on GitHub" aria-label="Source"></a>: two cores of 24 voices, 2 MB of sound memory, PS2 ADPCM decoding, envelopes and reverb, 48 kHz |
| The audio output | SDL's audio device (AAudio on Android), 48 kHz stereo <a class="aom-src" href="aom-src:src/kernel/sound/spu2_output_backend.h#openOutput" title="The source on GitHub" aria-label="Source"></a> |

The mixer runs on the game's thread: each field it makes 960 samples at 50 Hz, or 800.8 at 59.94 Hz (the fraction
is carried to the next field). The audio device only drains a ring of finished samples, so nothing the game sees
depends on the audio thread. When the game runs ahead of the device, the oldest samples are skipped so the sound stays
current; when it falls behind, the device plays silence until enough is queued again. Sound follows game time: a
frame drawn again at a high refresh rate makes no sound.

## Streams

Music, ambience, voices and cutscene sound are **streams**: long files read from the disc while they play, in the
PS2's ADPCM format. A stream starts with an `EXST` header (channel count, rate, loop), and each 2048-byte sector holds
an equal share of every channel.

A stream goes through four layers, three of each:

1. A **record** of a sound package (`_AdpcmOrient`) names the stream and when to play it.
2. A **channel** (`bgmChannels`) plays one record: `bgmStandbyWithPriority` <a class="aom-src" href="aom-src:src/gamecore/audio/bgm.h#bgmStandbyWithPriority" title="The source on GitHub" aria-label="Source"></a>
   gives it one, and `processAnimControlEntities` <a class="aom-src" href="aom-src:src/gamecore/animation/anim_control_entities.h#processAnimControlEntities" title="The source on GitHub" aria-label="Source"></a>
   runs it each tick.
3. A **slot** (`bgmSlots`) opens, plays and closes the stream: `bgmScriptThreadEntry` <a class="aom-src" href="aom-src:src/gamecore/audio/bgm.h#bgmScriptThreadEntry" title="The source on GitHub" aria-label="Source"></a>
   runs the slots. `CreateBgmThread` stores it where `adpcmSchedulerTask` calls it first on each pass.
4. An **ADPCM stream** of MANAGER (`_adpcmOpenReq`) reads the file and feeds the driver.

A channel moves through these states:

| State | What happens |
|---|---|
| 0 free | |
| 1 standing by | The stream opens and its first sectors load |
| 2 held | Loaded, waiting to be released (cutscenes start theirs together) |
| 3 waiting | The record's start delay |
| 4 playing | The volume follows the record's curve; the record's end test runs |
| 5, 6 stopping | Fading out, then the channel is free again |

**Reading from the disc.** `adpcmSchedulerTask` queues sector reads for each open stream with `sheetMgrAdpcmIntLoad`
<a class="aom-src" href="aom-src:src/manager/asset/sheet_mgr_requests.h#sheetMgrAdpcmIntLoad" title="The source on GitHub" aria-label="Source"></a>.
The sheet servicer (the same thread that loads [stages](stages.md)) runs `sheetFsLoadAdpcmInt`
<a class="aom-src" href="aom-src:src/manager/asset/sheet_fs/sheet_fs_load_root_segment.h#sheetFsLoadAdpcmInt" title="The source on GitHub" aria-label="Source"></a>,
which reads the sectors straight into the stream's ring in IOP memory. Once the first sectors are in, the stream is
ready to start (`adpcmPlay`). The driver then refills each voice's two halves of sound memory from the ring, and the EE queues more
reads as the driver reports what it has used.

**Priority.** Every request comes with a priority. With all three channels busy, a request stops the
lowest-priority channel below its own, and gets a channel itself on a later tick. If one of the three is already
stopping, its fade-out is cut short instead.

| Who asks | From | Priority |
|---|---|---|
| `envBgmAttributeDispatch` | The ambient set of the player's area | 1 |
| `bgmPackageTickProc` | The colossus stage's package: its first list, then its second | 4, 3 |
| `bgmDemoPackagePreload` | A cutscene's records | 5 |
| `soundScriptTickProc` | The event packages | 8 |

`initAdpcmPackage` <a class="aom-src" href="aom-src:src/gamecore/audio/adpcm_package.h#initAdpcmPackage" title="The source on GitHub" aria-label="Source"></a>
files each package as its sheet loads with a stage, by its kind: kind 1 (one at a time) for the colossus stage, kind 2
(up to 4) for ambient sets, kind 3 (up to 5) for events. It also files kind 0 (up to 4), but no code in the port reads
that list.

## Ambient sound

`bgmScriptTickProc` <a class="aom-src" href="aom-src:src/gamecore/audio/bgm_script_status.h#bgmScriptTickProc" title="The source on GitHub" aria-label="Source"></a>
runs the channels, then `envBgmAttributeDispatch` <a class="aom-src" href="aom-src:src/gamecore/audio/bgm.h#envBgmAttributeDispatch" title="The source on GitHub" aria-label="Source"></a>,
as long as a channel is free or one plays below priority 3. It keeps one ambient stream going:

- **Picking one.** It takes the kind-2 packages of the area the player stands in (`GetStageAreaNumberByPos`), keeps
  the records that match the sound attribute of the ground the player last touched (`getPlayerLastAttrStatus`), and
  picks one at random. It starts it at priority 1, at the volume the record gives that ground.
- **While it plays.** The volume follows the ground, except while the player rides Agro or holds on to the colossus.
  The pan is set each tick from the camera (`adpcmSetPan`). When the ground's attribute changes, the stream stops,
  once it has played for more than a second, and the next tick picks a new one. A stream that ends by itself is
  replaced the same way.

There is no music while Wander explores. Instead, 49 squares of [the world's grid](stages.md#world-grid) each have a set
of ambient streams, from one to seven:

<figure id="sound-map" class="aom-shot" markdown style="--map: 0.68; --ratio: 1288 / 843; --pin1: 14.0% 1% auto 69.6%; --key1: #c9772b; --pin2: 27.5% 1% auto 69.6%; --key2: #9a72c9; --pin3: 41.0% 1% auto 69.6%; --key3: #3a9a50; --pin4: 54.6% 1% auto 69.6%; --key4: #2a9d8f; --pin5: 81.6% 1% auto 69.6%; --key5: #3e8ec7; --pin6: 95.1% 1% auto 69.6%; --key6: #d9534f; --pin7: 68.1% 1% auto 69.6%; --key7: #e8c547">

![The map of the land in squares A to H and 0 to 8. Each square is marked with the kind of ambient sound it plays: plains in the middle, mountains along the north and west, desert in the far north and in one square of the south, sea cliffs at the southern corners, one forest square and two of wind. A strip of waves marks squares where part of the ground sounds like sea cliffs, and a ring marks those with a sound for echoing places.](../assets/media/docs/learn/sound-map.webp)
<svg viewBox="0 0 1288 843" aria-hidden="true">
<g><path d="M896 118L642.0 82.0"/><circle cx="642.0" cy="82.0"/></g>
<g><path d="M896 232L742.0 209.7"/><circle cx="742.0" cy="209.7"/></g>
<g><path d="M896 346L742.0 339.1"/><circle cx="742.0" cy="339.1"/></g>
<g><path d="M896 460L742.0 540.5"/><circle cx="742.0" cy="540.5"/></g>
<g><path d="M896 688L842.0 767.6"/><circle cx="842.0" cy="767.6"/></g>
<g><path d="M896 802L642.0 813.6"/><circle cx="642.0" cy="813.6"/></g>
<g><path d="M896 574L741.0 597.2"/><circle cx="741.0" cy="597.2"/></g>
<text x="112" y="46" style="stroke: #0b0d10; stroke-width: 4px; paint-order: stroke; fill: #f2f2f2; text-anchor: middle; font-weight: 700; font-size: 42px">A</text>
<text x="212" y="46" style="stroke: #0b0d10; stroke-width: 4px; paint-order: stroke; fill: #f2f2f2; text-anchor: middle; font-weight: 700; font-size: 42px">B</text>
<text x="312" y="46" style="stroke: #0b0d10; stroke-width: 4px; paint-order: stroke; fill: #f2f2f2; text-anchor: middle; font-weight: 700; font-size: 42px">C</text>
<text x="412" y="46" style="stroke: #0b0d10; stroke-width: 4px; paint-order: stroke; fill: #f2f2f2; text-anchor: middle; font-weight: 700; font-size: 42px">D</text>
<text x="512" y="46" style="stroke: #0b0d10; stroke-width: 4px; paint-order: stroke; fill: #f2f2f2; text-anchor: middle; font-weight: 700; font-size: 42px">E</text>
<text x="612" y="46" style="stroke: #0b0d10; stroke-width: 4px; paint-order: stroke; fill: #f2f2f2; text-anchor: middle; font-weight: 700; font-size: 42px">F</text>
<text x="712" y="46" style="stroke: #0b0d10; stroke-width: 4px; paint-order: stroke; fill: #f2f2f2; text-anchor: middle; font-weight: 700; font-size: 42px">G</text>
<text x="812" y="46" style="stroke: #0b0d10; stroke-width: 4px; paint-order: stroke; fill: #f2f2f2; text-anchor: middle; font-weight: 700; font-size: 42px">H</text>
<text x="32" y="119.8" style="stroke: #0b0d10; stroke-width: 4px; paint-order: stroke; fill: #f2f2f2; text-anchor: middle; font-weight: 700; font-size: 42px">0</text>
<text x="32" y="205.6" style="stroke: #0b0d10; stroke-width: 4px; paint-order: stroke; fill: #f2f2f2; text-anchor: middle; font-weight: 700; font-size: 42px">1</text>
<text x="32" y="291.2" style="stroke: #0b0d10; stroke-width: 4px; paint-order: stroke; fill: #f2f2f2; text-anchor: middle; font-weight: 700; font-size: 42px">2</text>
<text x="32" y="376.9" style="stroke: #0b0d10; stroke-width: 4px; paint-order: stroke; fill: #f2f2f2; text-anchor: middle; font-weight: 700; font-size: 42px">3</text>
<text x="32" y="462.7" style="stroke: #0b0d10; stroke-width: 4px; paint-order: stroke; fill: #f2f2f2; text-anchor: middle; font-weight: 700; font-size: 42px">4</text>
<text x="32" y="548.4" style="stroke: #0b0d10; stroke-width: 4px; paint-order: stroke; fill: #f2f2f2; text-anchor: middle; font-weight: 700; font-size: 42px">5</text>
<text x="32" y="634.1" style="stroke: #0b0d10; stroke-width: 4px; paint-order: stroke; fill: #f2f2f2; text-anchor: middle; font-weight: 700; font-size: 42px">6</text>
<text x="32" y="719.8" style="stroke: #0b0d10; stroke-width: 4px; paint-order: stroke; fill: #f2f2f2; text-anchor: middle; font-weight: 700; font-size: 42px">7</text>
<text x="32" y="805.5" style="stroke: #0b0d10; stroke-width: 4px; paint-order: stroke; fill: #f2f2f2; text-anchor: middle; font-weight: 700; font-size: 42px">8</text>
</svg>

- Desert
- Mountains
- Plains
- Forest
- Sea cliffs
- Wind
- Echoing places

<figcaption markdown>

What each square of the world plays in the open. A strip of waves marks squares where some of the ground plays the sea cliffs instead; a ring marks squares with another sound for echoing places.

</figcaption>
</figure>

The square decides which streams can play, the ground under Wander chooses among them. In 20 squares some of the ground
plays the sea cliffs, and in others the desert, a forest or a beach. Nine squares also have a stream for echoing places,
such as caves and buildings. In most plains squares the stream comes in three versions, and one is picked at random each
time.

The game's **reverb mode** has two bits, and the ambience reads both:

- Bit 0: the camera is inside a light volume whose name does not start with `RVOFF_` (`SetCameraReverbFlag`
  <a class="aom-src" href="aom-src:src/manager/lighting/light_col_man.h#SetCameraReverbFlag" title="The source on GitHub" aria-label="Source"></a>).
  An ambient record is for open air, for reverb spaces, or for both. Outside a reverb space, a reverb-only stream
  stops. Inside one, an open-air stream slides its pitch down to half and stops.
- Bit 1: the player is under water (`updateUnderwaterAmbience` <a class="aom-src" href="aom-src:src/gamecore/gameflow/gameflow_phase_leaves.h#updateUnderwaterAmbience" title="The source on GitHub" aria-label="Source"></a>,
  which also loops the `SeList_in_water_muddy1` effect). The ambient stream stops, and none starts.

## Colossus fight music

The colossus's brain runs `updateScriptDataSystem` each tick (see [A colossus](colossus.md)). When its script data
names a boss sound script, that calls `bgmScriptBossTickProc`, which runs `bgmPackageTickProc`
<a class="aom-src" href="aom-src:src/gamecore/audio/bgm_package_tick.h#bgmPackageTickProc" title="The source on GitHub" aria-label="Source"></a>
on the stage's kind-1 package. The package has two lists of records: the first at priority 4, the second at 3. In the
game's data the first holds the colossus's voices (its waking, Dormin's hints) and the second the fight's music;
`music.get` shows them as `fight_voices` and `fight`.

```mermaid
flowchart LR
    B["the colossus's tick<br/>updateScriptDataSystem"] --> P[bgmPackageTickProc]
    P --> L1["first list, priority 4<br/>execConditionSlotLoop"]
    P --> L2["second list, priority 3<br/>execConditionSlotLoopCurrent"]
    L1 --> S{"a record's<br/>condition holds?"}
    L2 --> S
    S -- yes --> CH["bgmStandbyWithPriority<br/>a channel"]
    S -- "failed for longer<br/>than its delay" --> STOP["stop it,<br/>try the next record"]
```

Each record carries two conditions, and `execConditionSlotLoop` and `execConditionSlotLoopCurrent`
<a class="aom-src" href="aom-src:src/gamecore/audio/bgm_package_tick.h#execConditionSlotLoopCurrent" title="The source on GitHub" aria-label="Source"></a>
test them each tick in the colossus's script context (`execCondition`). The first record whose condition holds gets a
channel. A playing record whose condition stops holding keeps playing until the condition has failed for longer than
the record's delay; then it stops and the next record whose condition holds takes over. This is how a fight moves
between its tracks: the battle music, the pinch music, and back.

While a fight record plays, `processAnimControlEntities` can also:

- scale its volume by a curve record (`_AdpcmVolControl`): full volume up to a near distance, none past a far one,
  straight in between, and times a factor for each of up to three conditions that hold. The distance is read from the
  colossus's control work;
- end it after a time, after a number of loops, or after its first loop. `bossNormalHook` counts the loops.

The conditions are data on the disc. The code runs them but does not say what they test, so this page cannot say
what starts the pinch music for a given colossus.

## Cutscenes and events

- **Cutscenes.** `bgmDemoPackagePreload` stands by each of a cutscene's records at priority 5 and holds them until
  all are loaded. `bgmDemoPackagePlay` then releases them together. `bgmPlayerDemoEndTypeAllClose` closes the records
  that end after their first loop.
- **Events.** `soundScriptTickProc` <a class="aom-src" href="aom-src:src/gamecore/script/script_tasks/sound_script_tick.h#soundScriptTickProc" title="The source on GitHub" aria-label="Source"></a>
  runs the kind-3 packages with the same two condition passes, at priority 8. A script can also start a stream
  directly (`SCRFuncSoundPlay`), and test one of 32 sound signals (`SCRConditionSoundSignal`), each set by
  `bgmScriptSendSoundSignal` and cleared when tested.

## Sound effects

Short sounds are **effects**. They come from sound banks: a header file and a body of ADPCM samples
(`seLoadHDFile`, `seLoadBDFile`) that is moved into the chip's sound memory. An effect is a short sequence that the
sound library's sequencer plays from a bank.

The game asks for one in four ways. Each claims one of 32 records with `sndSepReq`
<a class="aom-src" href="aom-src:src/kernel/sound/sg2_seq.h#sndSepReq" title="The source on GitHub" aria-label="Source"></a>;
with all 32 in use, the request makes no sound.

| Call | Type | Used for |
|---|---|---|
| `sePlay` | 0 | A plain effect |
| `sePlaySystemSound` <a class="aom-src" href="aom-src:src/manager/audio/se_bd_file.h#sePlaySystemSound" title="The source on GitHub" aria-label="Source"></a> | 1 | Menus and the HUD: the cursor, pause, a full grip gauge |
| `sePlayStageEnv` | 2 | A stage's environment sound |
| `sePlay3D` <a class="aom-src" href="aom-src:src/manager/audio/se_request.h#sePlay3D" title="The source on GitHub" aria-label="Source"></a> | 0 | An effect at a place in the world, with a tick that follows it |

Each game tick `sndSepTickProc` walks the 32 records. A new record runs its handler, `seHandlerNodeLink`, which finds
the bank and the sequence from the effect's node, and starts it (`Sg2SepPlay`). After that the record runs its tick
function each tick. When the sequence ends, its delete hook runs and the record is free again. Volume and pan move
toward their targets in steps (`sndSepRampParams`).

**Sounds in the world.** `sePlay3D` gives an effect one of three ticks, chosen by its node: `se3DTickOneShot` runs
once as the sound starts, `se3DTickTrack` runs every tick and follows a moving source, and `se3DTickTrackOnce` runs
every tick but reads the source's position only once. Each reads the source's position and the camera's, then
`sound3DCalc` <a class="aom-src" href="aom-src:src/manager/audio/sound_3d_calc.h#sound3DCalc" title="The source on GitHub" aria-label="Source"></a>
sets volume and pan. Three ranges from the game's effect parameter table set the volume: full close in, falling through
a middle range, silent past an outer one. The pan is the source's direction seen from the camera. Under water an
effect plays at 0.6 of its volume; an effect marked for under water is silent above it.

**What starts an effect.**

- Game code calls these directly: the sword, the grip gauge running low, the menus.
- Data does the rest. An **effect node** (see [Game data](data.md)) can be a sound: `_SeList`, `_RandomSE` (one of
  several at random) or `_SECondKind` (one chosen by conditions). When the node is kicked, `ExecEff` walks it and
  `SequenceKickSE` <a class="aom-src" href="aom-src:src/manager/animation/anime_table_walker.h#SequenceKickSE" title="The source on GitHub" aria-label="Source"></a>
  plays the sound with `sePlay3D` at the node's place. It ties the sound to a small object made there
  (`CreateSubLinkObjByGeometryPointer`): the object is deleted when the sound ends, and deleting the object stops a
  looping sound. Nodes are kicked by an
  object animation's sound track (`updateSEGeo`), by a body touching a surface (`execEffOnSurfaceEnter`), by hits and
  by the player's own moves.

**Reverb.** A note an effect plays goes to the reverb when its sound asks for it and the reverb mode (above) is set.
`initSound` <a class="aom-src" href="aom-src:src/kernel/sound/init_sound.h#initSound" title="The source on GitHub" aria-label="Source"></a>
sets up the reverb of both cores at start.

## Pause

The pause menu, `st_menupause` <a class="aom-src" href="aom-src:src/gamecore/ui/pause_menu.h#st_menupause" title="The source on GitHub" aria-label="Source"></a>,
calls `adpcmGamePause(1)` and `sndSepPauseAll(1)`, then plays `SeList_pause`. The Time Attack menu
(`timeAttackMenuStartThread`) does the same.

While paused:

- streams fade to half their volume, by 0.03 a field, and the ones whose record is marked as pausable stop where
  they are;
- every effect but the system sounds fades to silence, so the menu's own sounds still play.

Both are released with 0 when the game goes on.

## Volume and options

The [Audio options](../play/options.md#audio) are Master, Music, Ambience, Effects and Reverb volume, and Sound
(Stereo or Mono).

**Stereo or Mono** is the game's own option. `setOptionSoundMode` calls `setSoundMode`
<a class="aom-src" href="aom-src:src/kernel/sound/sg2_voice.h#setSoundMode" title="The source on GitHub" aria-label="Source"></a>,
which sets the effects' output mode. The streams read it when they start (`adpcmPlay`) and on each pass of the ADPCM
task, so a stream already playing switches too.

**The five volumes** are a PC addition. They act only in the host mixer, so at 100% the game's own mix is
unchanged:

- When the driver starts a voice, the mixer gives it a category (`classifyVoice` <a class="aom-src" href="aom-src:src/kernel/sound/spu2_output_backend.h#classifyVoice" title="The source on GitHub" aria-label="Source"></a>).
  A stream voice of the ambient channel is Ambience. Any other stream voice is Music, voices and cutscene streams
  included. Every other voice is Effects.
- Each voice is scaled by its category's volume before it reaches the dry mix and the reverb. A movie's sound comes in
  through the chip's sound-data input and takes the Music volume. Reverb scales the reverb's output, and Master the
  whole.
- A volume is squared before it is used, so each step of 10 sounds like a similar change in loudness. The mixer reads
  the settings once a field, so a change is heard at once.

The settings behind them are `AOM_VOLUME_MASTER`, `AOM_VOLUME_MUSIC`, `AOM_VOLUME_AMBIENCE`, `AOM_VOLUME_EFFECTS`
and `AOM_VOLUME_REVERB` (0 to 100). `AOM_MUTE` turns the output off.

In split-screen co-op, an effect in the world is heard from the camera nearer to it (`sound3DCalc`), and the reverb
mode follows player 1's camera (`SetCameraReverbFlag`).

## For mods

A mod uses the same three channels as the game, with the game's fades and priorities:

- `music.play` plays a track over the game's music; a look's `music`, `fight_music` and `sound` change them for a
  place. A mod's track is a record of its own, started and stopped with the calls above. A mod's ambient set is a
  kind-2 package that `envBgmAttributeDispatch` reads in place of the game's.
- A mod's own audio file is converted into one of the game's streams. The game opens, loops and fades it as a disc
  track; only its sectors come from the converted file instead of the disc (the mod layer serves
  `sheetFsLoadAdpcmInt`'s reads for it).
- `music.ambient` turns the ambient channel down without changing what it plays.
- `sound.play` mixes a mod's short sound over the chip's output at the Master and Effects volumes;
  `sound.play_se` plays one of the game's effects through `sePlaySystemSound`.

See [Music and ambient sound](../tutorials/music-and-sound.md), the [`music` reference](../reference/api/music.md) and
[`sound.play`](../reference/api/interface.md#sound-play). Every game function named on this page with a source link
can also be [hooked](../tutorials/hooks.md).

## What the code does not settle

- What a fight's conditions test. They are data, and the code only runs them.
- Many field names in the records above (`_AdpcmOrient`, the channel and slot records, `_AdpcmVolControl`) are marked
  as guesses in the source. The behaviour on this page comes from what the code does with them, not from the names.
- Nothing in the port reads the kind-0 package list, so its use is unknown.
