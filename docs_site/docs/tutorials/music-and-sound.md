# Music and ambient sound

How the game does it:

- **Exploring has no music.** What you hear is the **ambient sound** of the square you stand in: wind, the plain, the
  sea against a cliff, a lake, the inside of a ruin. Each square has a short list of streams, and the game plays one
  at a time, chosen by the **ground** under the player (open ground, a cliff by the sea, a building) and changed at
  random when one ends.
- **A colossus fight has its own music list**: its battle music, its "pinch" music when things go badly, and its death
  jingle. The fight's own conditions start and stop them, faded in and out.
- The shrine scenes, the cutscenes and Dormin's voice play their own streams.

All of it is streamed on the same three channels, and a mod uses the same ones: it names the game's own tracks, or
its own audio files, and the game plays them with its own fades.

!!! note "Early API"
    The `music` calls, and the `music`, `fight_music` and `sound` fields of a look, are experimental: they may change
    in any release, and [API changes](../reference/api_changes.md) lists each break. `sound.play`, which is core, plays a short WAV or OGG as an effect; music and ambient sound of a mod's
    own go through `music.define` (below).

## The tracks

`music.tracks()` lists every stream on the disc by name, with the fights and squares that use it:

```lua
for _, t in ipairs(music.tracks()) do
    if #t.fights > 0 then log.info(t.name .. " (" .. table.concat(t.fights, ", ") .. ")") end
end
```

The fight music is `M10B` .. `M15P_04_b` (`B` battle, `P` pinch), `encount_07` .. `encount_10` and a few more; the
ambience is `Plain_amb03`, `Wat_amb27`, `Mount_lake_amb13` and the rest of the `*_amb*` names. A colossus's name stands
for its fight's music: `"valus"` is `M12B_01`, `"avion"` is `M13B_01`.

## A place's music and sound

A **look** (the one of [Fog and light](fog-and-light.md)) takes three more fields:

```lua
ambient.set { music = "M14B_01" }        -- this track while the look holds; the game's fight music is held back
ambient.set { music = false }            -- no music at all here
ambient.set { sound = "G2" }             -- the ambience of square G2 (its forest, lake and cliffs), as the game plays it there
ambient.set { sound = "Wat_amb27" }      -- one stream, on and on
ambient.set { sound = false }            -- silence
ambient.set { fight_music = "M14B_01" }  -- the game's own fight plays this when it would play its own
ambient.reset()                          -- the game's music and sound again
```

The look's `blend` is the fade in and out. `music_volume` and `sound_volume` (0 to 1) set the level.

To turn the game's own ambience down without choosing its sound, as under a track of your own, use `music.ambient`:
the streams stay the game's (they still follow the ground), only their level changes, over the seconds you give.

```lua
music.play("beach_episode:orchestral_beach", { volume = 0.7, fade = 3 })
music.ambient(0.6, 3)   -- the wind at 0.6 of its level, dipping with the music's fade in
music.stop(4)
music.ambient(1, 4)     -- back to its full level with the fade out
```

`sound` takes everything `use` takes: a square, an area number, a colossus's name (the ambience of its fight's
square) or `"here"`. A square's set keeps the game's rules: its streams follow the ground under the player, so a cliff
by the sea sounds like one wherever you are.

`music` and `fight_music` differ in **when**. `music` plays as soon as the look holds (on entering a zone, when an
arena stands). `fight_music` waits for the game: Valus's fight with `fight_music = "M14B_01"` stays quiet until
Valus's fight would start its music, and then plays M14B_01. The death jingles stay the game's.

## A zone, an arena, a cutscene

Everything that takes a look takes them:

```lua
ambient.zone("ruins", { x = 110, z = -230, r = 80, sound = "Build_l_amb20", music = false })
arena.enter { ..., music = "valus", sound = "none" }
cutscene.play {
    { music = "M13B_01" },              -- started at once
    { ambient = { sound = false } },    -- the ambience off for the scene
    { camera = { keys = keys } },
    { music = false, time = 2 },        -- faded out over two seconds
    { ambient = false },
}
```

An ambient zone in the workbench's Placement tab has **Music** and **Ambient sound** fields that save with the zone.

## On demand

```lua
music.play("M14B_01", { fade = 2 })    -- faded in over two seconds, over any look's music
music.stop(3)                          -- faded out over three; the look's or the game's comes back
```

`music.play(name, { fade = 0 })` starts it at once. `colossus.music(name)` did the same and is deprecated: it goes in
mod API 3.

`music.get()` reads what the game plays now: its three channels (track, whose it is, volume, the fade), the streams,
the sound packages standing (a fight's list, the ambient sets round the player) and the mod's layers. Log it to see
what the game does in a place before you change it.

## Your own audio files

Put a WAV, OGG or MP3 in your mod's `music/` folder. Its track is named `"<mod id>:<track>"`, the file's name without
`.wav`, `.ogg` or `.mp3` (with two files of one name, the game takes the `.ogg`, then the `.wav`, then the `.mp3`),
and it goes everywhere a game track goes: `music.play`, a look's `music`, `fight_music` and `sound`, zones, arenas
and cutscene steps. The sample mod `music_sample` (`tests/mods/music_sample` in the repository) plays
`music/theme.wav` round a spot east of the shrine:

```lua
--8<-- "tests/mods/music_sample/main.lua:define"
--8<-- "tests/mods/music_sample/main.lua:zone"
```

The game converts the file into one of its own streams (the disc's format: two channels near 22050 Hz, compressed the
PlayStation 2 way), so it fades, waits for a free channel, gives way to the game's cutscenes and is swapped into a
fight exactly as a disc track is. `music.define` converts it at once (a long track takes a moment, so call it when
the mod loads); a track named without it is converted the first time it plays. Expect it to sound like the game's own
music: 22 kHz, a little soft at the top.

**Loops.** A track loops unless you say otherwise, and the loop comes from, in this order:

```lua
music.define("theme", { loop_start = 12.5, loop_end = 71.25 })  -- seconds; loop_end defaults to the file's end
music.define("sting", { loop = false })                          -- plays once, then the channel falls silent
music.define("theme")                                            -- the file's own loop, else the whole file
```

A file's own loop is a WAV's loop point (the `smpl` chunk most audio editors write) or an OGG's `LOOPSTART` with
`LOOPLENGTH` or `LOOPEND` tags, in samples. An MP3 has no loop tag: it loops whole unless `music.define` gives its
`loop_start` and `loop_end`. Everything before the loop's start plays once, as an intro; anything
after its end is never heard. A loop lasts a second or more. The game's streams loop on whole blocks of about 81 ms,
so the loop's part is stretched by well under one percent to fit (and played that much faster or slower to keep its
length and pitch), and up to 81 ms of silence goes before the intro so the loop starts on a block.

To make a test tone, or to measure what you made, the repository's `tools/make_mod_music.py`:

```
python tools/make_mod_music.py tone music/test.wav --notes 330:1,440:1,550:1 --loop-start 1
python tools/make_mod_music.py envelope music/test.wav --window 0.1 --freqs 330,440,550
```

## What a mod cannot do yet

- **Its own conditions inside a game fight's list** (the pinch music when the colossus is low, for instance): a mod
  fight changes the music itself with `music.play` from its brain or `on_tick`.
