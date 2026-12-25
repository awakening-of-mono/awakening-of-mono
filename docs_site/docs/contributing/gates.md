# Checking a change

Check your change yourself before you open a pull request, and say in it what you ran and what you saw.

## Without a disc

```
python tools/gen_mod_lua_annotations.py --check
python tools/gen_mod_docs.py --check
python tools/gen_mod_data_tables.py --check
python tools/check_shader_provenance.py
node --test .github/scripts/issue_reports.test.js
```

The first three say whether a generated file is out of date. The fourth checks that the compiled shaders match their
source. It needs a configured build folder ([Building](building.md#cmake)); without one it exits 2, which means "not
checked". The last tests the scripts that sort issue reports. CI runs all of them again on the pull request, and builds
the game for Windows, Linux and Android.

## With the disc

Start the game and play the part you changed. If you could not test something, say that in the pull request too. "Not
tested" is a good answer; a guess is not.

## What a maintainer runs

A maintainer runs the full checks on a pull request that changes the game, with their own disc: the start, the opening
scenes, a New Game, and a save and load. Those scripts are not in the repository.
[Checking every change](../port/checking.md) tells how these checks work.
