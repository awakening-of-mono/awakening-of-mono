# Folder layout

```text
mods/
  my_mod/             the folder's name is the mod's id
    mod.json          required
    main.lua          optional: runs once when the mod loads
    lib/counter.lua   any other script: require("lib.counter")
    data/             the only folder json.load and json.save reach
      settings.json
    groups/           optional: game data groups, read at startup (mod.json "groups", "replace_groups",
                      "replace_tex_groups")
    textures/         optional: replacement textures, read at startup
    sounds/           optional: WAV and OGG files sound.play plays
    music/            optional: OGG, WAV and MP3 files, the mod's own music and ambient sound
    text/             optional: en.txt, fr.txt, de.txt, it.txt, es.txt, ja.txt: game text set when the mod loads
```

## Scripts

`main.lua` is the mod's main chunk. It runs once each time the mod loads: at launch, after a reload, and when the
mod is enabled. It sets up state and adds callbacks; the game calls those later. A mod with no `main.lua` loads and
does nothing.

`require("a.b")` loads `a/b.lua` from the mod's folder, once, and returns what it returned. Each part of the name
is letters, digits and `_`. Nothing outside the mod's folder can be required. The test mod `sample_mod` keeps a
helper in `lib/counter.lua`:

```lua
--8<-- "tests/mods/sample_mod/lib/counter.lua"
```

and loads it with:

```lua
--8<-- "tests/mods/sample_mod/main.lua:require"
```

## data/

`json.load(path)` and `json.save(path, value)` take a relative path inside `data/` made of `A-Z`, `a-z`, `0-9`,
`_`, `.` and `-` parts: no `..`, no absolute path. `json.load` returns `nil` and a message when the file does not
exist. `json.save` writes through a temporary file, so a crash never leaves half a file.

Files in `data/` belong to the mod: settings, saved state, measurements. In [developer mode](developer-mode.md) a
change under `data/` does not reload the mod; a change to `mod.json` or any `.lua` file does.

## groups/ and textures/

Each folder in `groups/` is one game data group, as `tools/extract_mod_assets.py` writes it. `mod.json` says what
each is for: `"groups"` adds it as a new group, `"replace_groups"` reads it in place of one of the game's, and
`"replace_tex_groups"` in place of one language's copy of a group that has one per language. Every
picture in `textures/` replaces the game texture its file name names. The game reads both once, when it starts;
see [Replacing the game's files](../tutorials/replacing-assets.md).

## Other folders

`sounds/` and `text/` are read when the mod loads; see
[Buttons, the screen, sounds and text](../tutorials/input-screen-sound-text.md). A file in `music/` is found by its name
when a call or a look asks for it; see [Your own audio files](../tutorials/music-and-sound.md#your-own-audio-files). The
game reads nothing else.
