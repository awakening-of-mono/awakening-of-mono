# Security

## Report a problem in private

Use GitHub's private form:
[Report a vulnerability](https://github.com/awakening-of-mono/awakening-of-mono/security/advisories/new).
Only you and the maintainers can read it. Please do not open a public issue for a security problem.

Say which version and system you used, what an attacker can do, and how to repeat it. A small example mod or file helps.
Do not attach the game's files.

This is a free-time project. There is no promised answer time and no reward. When a problem is fixed, the advisory is
published, with your name if you want it there.

## Versions

Only the newest release gets security fixes.

## What a mod can do

**Mods are not locked in.** A mod is Lua code that runs inside the game. It can write any of the game's memory and call
its functions. A mod made to do harm can use that to break out. The limits below stop accidents, not attacks. Install
only mods from people you trust.

The limits a mod should meet are:

- Its Lua has no `io`, `package` or `debug`, no `dofile` or `loadfile`, and only the clock and date parts of `os`.
- `load` takes text only, never compiled Lua.
- `require` loads Lua files only from the mod's own folder.
- `json` reads and writes only in the mod's `data` folder.

## What to report here

- A way past one of the limits above that does **not** need to write game memory or call game functions. For example, a
  file path that reaches outside the mod's folder.
- Harm from only **adding** a mod, before the player turns it on. For example, a `.zip` that writes files outside the
  mods folder.
- Harm from another kind of file the game reads: a disc image, a save, a texture pack or a settings file.
- Private data in a crash report that [PRIVACY.md](PRIVACY.md) says is taken out.
- A problem in how releases are built or published.

## What is already known

- A mod that is turned on can crash the game, damage saves or do harm through game memory. That is the warning above, not
  a new report.
- The Windows builds are not signed. The [README](README.md#download) says how to check a file.

A crash with no way to use it for harm is a normal bug: use the crash report form.
