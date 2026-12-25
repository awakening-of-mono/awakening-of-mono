# The rules

A summary of the repository's <a href="aom-src:AGENTS.md#rules">`AGENTS.md`</a>, which holds the rules in full and
wins where the two differ.

## What a port is

1. **Match the binary, never guess.** Every function, constant and offset comes from the binary. What cannot be
   derived is not ported.
2. **Port the real logic, or nothing.** No empty bodies, no `(void)param;`, no `return 0;` stand-ins, no
   approximations.
3. **Nothing invented.** Only symbols from the game's own modules (KERNEL, MANAGER, GAMECORE, and the IOP) belong in
   the ported code: no helpers, wrappers or conveniences. Host glue lives only in `*_backend.h` files and in the
   bridges under `src/link/bridges/`, never mixed into ported code.
4. **Faithful logic; host equivalents only at the boundary.** The console's hardware (graphics, DMA, sound, the disc,
   the controllers) and the game's thread and script-object plumbing get host equivalents. Everything above them is
   the game's own logic.
5. **Finish or revert.** No half-ports and no TODOs. A function body is never deleted: to move one, copy it, check it
   is at the destination, then remove the original.
6. **Verify against the binary**, not against a hand-built oracle; hand-made matrix or quaternion "expected values"
   have produced false bugs more than once.
7. **Mark what the binary cannot decide `UNRECOVERABLE:`**, naming the fact, why it cannot be decided, and the choice
   made, labelled as a choice. A value behind a relocation, or a callee named by a relocation, is recoverable and is
   never marked so.

**Retail only.** The target is the European retail release, SCES-53326. A body upgraded from the earlier preview
build carries `// RETAIL-UPGRADE: replaces PREVIEW <MODULE> 0xADDR -- <reason>`. No retail address is written into
code or data: code is reached through the name registry, and a game-memory cell by its `cell::` name
(`docs/reference/data_cell_names.tsv`).

**PC upgrades** to a ported body (new options, the extras, mods) change the game only behind a setting, so the
faithful path still runs with it off, and carry `// UPGRADED: <setting> -- <what changes>` under the banner.

## The tracking database

The maintainers keep a database with a row for every function of the binary: its state, its file and notes. It is not
in the public repository, and you do not need it to contribute.

Nearly every function is ported, so the work now is wiring ported code so that it runs, correcting defective
ports, and collapsing duplicates.

## Comments

The default is no comment. A comment says only what a reader with the disassembly open would still get wrong.

- One banner line per function, which tools parse: `// Exact port of <name> (<BUILD> <MODULE> 0xADDR)`.
- No pasted disassembly (at most the two or three instructions that decide a choice), no narration of how the port
  was made, no restating the code, no correction history. A wrong comment is replaced, not annotated.
- No emojis in code.
- Format what you edit with `clang-format -i <file>` (the repository's `.clang-format`).
- The mod hook lines are written only by a maintainers' tool; never by hand (see
  [Changing the mod API](mod-api.md)).

## Commits

- One function per commit, and only the files you changed: `git commit -F <file> -- <paths>`.
- **Never `git commit -m`.** Backticks and `$(...)` in a shell argument run as commands and fail silently, so the
  message is wrong. Write the message to a file and use `-F`.
- A subject line and at most three lines of body: the change and the one fact that decided it. Read the message back
  from `git log`.
- Install the hooks: copy `tools/hooks/pre-commit` and `tools/hooks/pre-merge-commit` into `.git/hooks/`. They
  refuse a commit that leaves a generated file stale.
- `main` changes only through pull requests, and CI must pass. A maintainer runs the full checks before a
  change to the game lands; [Checking a change](gates.md) says what you can run.

## Before you revert

A port that fails to compile or link usually names its cause in the log, and the fix is usually in the port. A port
that crashes the boot has usually made an older defect reachable: get the stack and fix that. Revert only when the
cause is not known and a green tree is needed now, revert by file, and keep the crash stack with
the work that is left.
