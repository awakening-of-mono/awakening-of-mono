# Rules for contributors

These rules are for everyone who changes this repository: people and coding tools. The person who opens a pull request
answers for everything in it, whatever wrote it.

Awakening of Mono is a faithful port of *Shadow of the Colossus* (PlayStation 2) to Windows, Linux and Android. It is rebuilt from the game's
binary in C++17, with SDL2 and bgfx.

## What a port is

1. **Match the binary. Never guess.** Every function, constant and offset comes from the binary. If you cannot find a
   fact there, do not port that part.
2. **Port the real logic, or nothing.** No empty bodies, no `(void)param;`, no `return 0;` stand-ins and no
   approximations.
3. **Invent nothing.** Ported code holds only functions that exist in the game's own modules (KERNEL, MANAGER, GAMECORE
   and the IOP modules). No helpers, wrappers or conveniences.
4. **Keep the game's logic; replace only the console.** Two things get a PC equivalent:
   - the PlayStation 2 hardware: graphics, DMA, sound, disc and controllers;
   - the game's thread, script-object and module-linking systems.

   This code lives only in `*_backend.h` / `*_backend.cpp` files and in `src/link/bridges/`. Never mix it into ported
   code. Everything above it stays as the game wrote it.
5. **Finish or revert.** No half-finished ports and no TODOs.
6. **Never delete a function body.** To move one: copy it, check that the copy is in place, then remove the original.
7. **Check against the binary**, not against values you worked out by hand. Hand-made matrix and quaternion results have
   produced false bugs.
8. **Say so when the binary cannot decide.** Write an `UNRECOVERABLE:` comment. Name the fact, say why the binary cannot
   decide it, and say what you chose and why. A value behind a relocation, or a function that a relocation names, can be
   found, so it is never `UNRECOVERABLE:`.

   One example: the PlayStation 2 passes integers and floats in separate registers. `f(int, float)` and `f(float, int)`
   give the same machine code there, but not on a PC. Every call must use the same order as the definition.

## The target

**Only the European retail release counts: SCES-53326.** Do not add support for another release.

**Never write an address from the game in code or data.** Reach a function through the name registry. Reach a cell of
game memory by its `cell::` name. Addresses in comments are fine.

## Changes to how the game plays

A PC addition must sit behind a setting. With the setting off, the original path runs unchanged. A ported body that has
such an addition says so under its banner:

`// UPGRADED: <setting> -- <what changes, in one line>`

Text that players see must fit every system. Do not write about disks, folders or PCs.

## Comments

Write no comment unless the reader would get the code wrong without it, even with the disassembly open.

- Every ported function has one banner line. Tools read it:
  `// Exact port of <name> (<BUILD> <MODULE> 0xADDR)`. Keep it directly above its function.
- Do not repeat what the code says. Do not tell how the port was made.
- Do not paste disassembly. Quote two or three instructions at most, and only when they decide something.
- Replace a wrong comment. Do not add a correction below it.
- Write plain text, with no emojis.
- Keep `UNRECOVERABLE:` notes, notes on a surprising constant, and warnings where correct code looks like a bug.

## Formatting

Format the lines you changed with the repository's `.clang-format`. CI uses clang-format 23.1.3 and checks only the lines
your pull request changes:

```
git clang-format origin/main
```

Never sort or move `#include` lines. Their order matters here.

## Lines and files that tools write

Do not edit these by hand:

- `AOM_MOD_HOOK...;` lines and `// UPGRADED: mods -- <name> is hookable` lines. If you add a ported function, or rename one
  or its parameters, say so in the pull request. A maintainer runs the tool.
- `mods_sdk/annotations/` and `docs_site/docs/reference/`, except `api_changes.md`. Run
  `python tools/gen_mod_lua_annotations.py` and `python tools/gen_mod_docs.py`.
- `src/shaders/compiled/`. Run `bash tools/build_shader.sh <name>.sc`.

[Changing the mod API](docs_site/docs/contributing/mod-api.md) explains the first two.

## Building

Windows, with Visual Studio 2022, Python 3 and Git:

```
cmake -B build
cmake --build build --config RelWithDebInfo --target awakening_of_mono
```

Code for all systems must stay portable: Windows calls go inside `#ifdef _WIN32`, with a working `#else`.

[Building](docs_site/docs/contributing/building.md) covers Linux, Android, the options and running the game.

## Checking

These need no disc:

```
python tools/gen_mod_lua_annotations.py --check
python tools/gen_mod_docs.py --check
python tools/gen_mod_data_tables.py --check
python tools/check_shader_provenance.py
node --test .github/scripts/issue_reports.test.js
node --test .github/scripts/malware_comments.test.js
```

`check_shader_provenance.py` needs a configured build folder. Without one it exits 2, which means "not checked".

If you have the disc, start the game and play the part you changed. Say in the pull request what you ran and what you
saw. If you could not test something, say that too. "Not tested" is a good answer; a guess is not.

If a port does not compile or link, read the error first: the fix is usually in the port. If a port crashes the game, it
may have reached an older bug. Look at the stack before you undo the port.

## Commits and pull requests

- `main` changes only through pull requests, and CI must pass.
- One subject for each pull request. One function for each commit.
- A commit message is a subject line and at most three more lines: what changed, and the fact that decided it.
- Commit only files that belong to the change.
- When you correct a document, change the wrong sentence. Do not add an "Update" section.
- **Never add game data**: no disc images, extracted files, memory dumps, screenshots of game files, decompiler output or
  disassembly listings. The same rule holds for [mods](MOD_POLICY.md).
- Do not add personal data: no home folder paths, names or keys.
- By opening a pull request you agree that your change is published under the [GPL, version 3](LICENSE).
