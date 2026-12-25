-- A mod's own music (docs_site/docs/tutorials/music-and-sound.md, "Your own audio files"). music/theme.wav holds
-- generated sine notes, no recorded sound, made with
--   python tools/make_mod_music.py tone tests/mods/music_sample/music/theme.wav
--       --notes 220:0.6,294:0.6,330:0.6,392:0.6,330:0.6 --loop-start 0.6
-- so its smpl chunk loops it from 0.6 s to its end; the first note plays once.

-- --8<-- [start:define]
-- "music_sample:theme", converted now; the loop is the file's own
music.define("theme")
-- --8<-- [end:define]

-- --8<-- [start:zone]
-- round the plain east of the shrine: the theme instead of the wind, faded over two seconds
ambient.zone("theme", { x = 150, z = -294, r = 60, music = "music_sample:theme", sound = false, blend = 2 })
-- --8<-- [end:zone]
