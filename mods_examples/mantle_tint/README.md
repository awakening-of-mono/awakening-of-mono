# mantle_tint

Group and texture replacement with no script: Wander's cloak group (102) replaced by a copy whose cloak texture is
re-coloured red, and his tunic texture replaced by one plain blue picture. The modder's page is
`docs_site/docs/tutorials/replacing-assets.md`.

**This folder commits no game data.** `groups/`, `textures/` and `build.json` are built from the player's own
NICO.DAT and are ignored by git:

```
python mods_examples/mantle_tint/make_mod.py [--nico NICO.DAT] [--tint R,G,B] [--wear R,G,B] [OUT_DIR]
```

| Path | What |
|---|---|
| `mod.json` | `"replace_groups": {"102": "mantle"}` |
| `make_mod.py` | `extract_mod_assets.py replace --group 102`, the palette edit, the tunic picture |
| `groups/mantle/` (built) | group 102's 9 entries, `files/nto/wanda_mantle_LV0_mip.nto` re-coloured |
| `textures/<key>.png` (built) | a solid colour, named by the PCSX2 key of group 100's `nto/wanda_wear_LV0_mip.nto` |
| `build.json` (built) | what was made, and the cloak palette before and after |

`tests/mods/mantle_conflict` is the same mod in other colours that loads after this one: the conflict test.
