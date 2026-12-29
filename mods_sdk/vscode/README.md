# Awakening of Mono Mods

Completion and checks for [Awakening of Mono](https://github.com/awakening-of-mono/awakening-of-mono) mods in VS Code. It
holds the mod API's definition files and sets up the **Lua** extension by sumneko, which it installs with it.

Open a mod's folder (the one with `mod.json`), or the folder that holds your mods, and choose **Set Up** when asked. The
settings go into `.vscode/settings.json` in that folder. Settings already there are kept, and other folders are not
touched.

- **A new mod, or the question was closed:** run **Awakening of Mono: Set Up Lua for This Mod** from the Command Palette.
- **The folder has a `.luarc.json`:** it is never changed. If it sets `workspace.library`, that entry wins over this
  extension: remove it, then run the command.
- **A new version:** install the new `.vsix` over the old one. Mods that are set up use its definitions from then on.
