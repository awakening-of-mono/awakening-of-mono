# Replacing the game's files

Any mod can put its own copy of one of the game's data groups in place of the game's, and its own pictures in place
of the game's textures. Nothing else is needed: no script, no colossus. Both apply when the game starts, so a
change shows at the next start.

`mantle_tint` (`mods_examples/mantle_tint` in the repository) does both: it replaces the group that holds Wander's
cloak with a copy whose cloak is red, and draws his tunic in one plain blue.

!!! note "Early tools"
    The tools and their files may change between releases.

## Groups

The game's data lives in numbered **groups**: one holds a stage's pieces, one a character's model, one Wander's
cloak (group 102). A group replacement is a whole group in the mod's `groups/` folder, named in `mod.json`:

```json
--8<-- "mods_examples/mantle_tint/mod.json"
```

`"replace_groups"` maps the game's group number, as a string, to a folder in `groups/`. Whenever the game reads that
group it reads the mod's instead, entry for entry. `"groups"` is different: it adds a mod's group as a new one,
which only the mod's own calls load (see [A colossus fight](colossus-fight.md)).

### Taking a group to change

```text
python tools/extract_mod_assets.py replace --group 102 mods/mantle_tint --name mantle --nico NICO.DAT
```

writes every entry of group 102 into `mods/mantle_tint/groups/mantle/` and adds `"102": "mantle"` to the mod's
`mod.json` (it writes a small `mod.json` if there is none). The folder holds `group.json`, the entries in the
group's order; `defs/`, one sheet def per entry; and `files/`, the model, texture, cloth and other files at the paths
the game asks for them by. The tool checks that the folder packs back to exactly the game's bytes before it
finishes.

Change a file, then compare with the game's group:

```text
python tools/extract_mod_assets.py diff --group 102 mods/mantle_tint/groups/mantle --nico NICO.DAT
changed nto/wanda_mantle_LV0_mip.nto
1 changed, 0 added, 0 removed against group 102
```

`tools/write_mod_assets.py dump` turns a model, skeleton, motion, collision or texture file into JSON you can edit,
and `build` turns it back. `mantle_tint`'s `make_mod.py` does its edit that way: it takes the cloak texture's 16
palette colours and turns each into a shade of red, keeping its brightness and alpha.

Names are case-sensitive on Linux: the folder named in `"replace_groups"`, and every path in `group.json`, must
match the files' names letter for letter, as the tool writes them.

The game packs the folder when it starts. A file it cannot read, or a group number the game does not have, leaves
that group as the game's own, and the Mods window says why.

### Size

A group has no fixed space of its own: when it loads, the game takes room for each of its files from its main
memory, which other things share. A replacement no bigger than the game's group always loads. A bigger one is
checked each time the game loads it, against the room free at that moment; when it does not fit, the game loads its
own group that time instead and the mod's **Assets** section says so, with the sizes. Keep a replacement close to
the size of the group it replaces.

### Groups with a copy per language

Some groups hold one copy per language the game can be played in, such as group 114. They are
replaced with `"replace_tex_groups"` instead, either in every language or in one, by its number from 1 to 5
(English, French, German, Italian, Spanish):

```json
"replace_tex_groups": {"114": "menu_all", "3.2": "logo_fr"}
```

```text
python tools/extract_mod_assets.py replace --tex 114 --lang 2 mods/my_mod --name menu_fr --nico NICO.DAT
python tools/extract_mod_assets.py diff --tex 114 --lang 2 mods/my_mod/groups/menu_fr --nico NICO.DAT
```

Without `--lang` the tool takes the English copy and maps `"114"`, which every language then reads. When two mods
replace the same language of a group, the one that loads later is used, language by language.

## Textures

A mod's `textures/` folder works like a texture pack: each picture is a `.png` or `.dds` named by the game texture
it replaces, in the same naming as PCSX2 texture packs. Sub-folders are fine, and a pack's own
`replacements` layout is found as it is in a pack.

The name is the texture's key. `tools/hash_pcsx2_texture.py` prints the keys of a texture file from a group:

```text
python -I tools/hash_pcsx2_texture.py groups/mantle/files/nto/wanda_mantle_LV0_mip.nto
```

Use the `base` line with the `clut` key: that is the one the game looks up. `make_mod.py` names its tunic picture
that way.

Mod textures are drawn over the texture pack chosen in the options, so a mod's picture of a texture wins over the
pack's. With no pack chosen, the mods' textures are drawn on their own.

## When two mods replace the same thing

Mods load in the Mods page's [order](../getting-started/installing.md#load-order), a mod always after the mods it
depends on. When two mods replace the same group,
or give a picture for the same texture, the one that loads later is used. The Mods window marks both mods with the
number of conflicts, and each mod's **Assets** section lists what it replaced and which other mod also replaces it.

To make one mod's choice the one used, move it below the other on the Mods page (L1 / R1). A mod that must always win
lists the other in its `dependencies`: it then always loads after it.

## Building the example

`mantle_tint` ships no game files. Build them from your own:

```text
python mods_examples/mantle_tint/make_mod.py --nico NICO.DAT
```

then copy the `mantle_tint` folder into `mods/` and enable it.
