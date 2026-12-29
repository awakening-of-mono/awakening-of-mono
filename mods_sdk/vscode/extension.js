'use strict';
const fs = require('node:fs');
const os = require('node:os');
const path = require('node:path');

const LIBRARY = 'workspace.library';
const NEVER = 'neverAsk';

function readText(file) {
  try {
    return fs.readFileSync(file, 'utf8').replace(/^\uFEFF/, '');
  } catch {
    return undefined;
  }
}

/** JSON with comments and trailing commas, as LuaLS reads .luarc.json. Undefined when it does not parse. */
function parseJsonc(text) {
  const keepStrings = (pattern) => (s) => s.replace(pattern, (all, string) => string ?? '');
  const noComments = keepStrings(/("(?:\\.|[^"\\])*")|\/\/[^\r\n]*|\/\*[\s\S]*?\*\//g);
  const noTrailingCommas = keepStrings(/("(?:\\.|[^"\\])*")|,(?=\s*[}\]])/g);
  try {
    return JSON.parse(noTrailingCommas(noComments(text)));
  } catch {
    return undefined;
  }
}

/** Whether the text is an Awakening of Mono mod.json: the five keys the game requires, with their types. */
function isModJson(text) {
  let mod;
  try {
    mod = JSON.parse(text);
  } catch {
    return false;
  }
  return mod !== null && typeof mod === 'object' && typeof mod.id === 'string' && /^[a-z0-9_]{1,64}$/.test(mod.id) &&
    ['name', 'version', 'author'].every((key) => typeof mod[key] === 'string') &&
    Number.isInteger(mod.api) && mod.api >= 1;
}

/** 'mod' for a mod's folder, 'mods' for a folder with mods directly in it, else undefined. */
function folderKind(dir) {
  const isMod = (d) => isModJson(readText(path.join(d, 'mod.json')) ?? '');
  if (isMod(dir)) return 'mod';
  let entries = [];
  try {
    entries = fs.readdirSync(dir, { withFileTypes: true });
  } catch {
    // An unreadable folder holds no mods.
  }
  return entries.some((e) => !e.isFile() && isMod(path.join(dir, e.name))) ? 'mods' : undefined;
}

/** The template's settings without the "Lua." prefix, with the library replaced. */
function luaSettings(templateText, kind, library) {
  const settings = parseJsonc(templateText);
  delete settings.$schema;
  // With several mods in the folder, a require is relative to a subfolder, which the strict search does not find.
  if (kind === 'mods') delete settings['runtime.pathStrict'];
  settings[LIBRARY] = [library];
  return settings;
}

/** The library a .luarc.json sets. LuaLS takes it in place of the one in the VS Code settings. */
function luarcLibrary(dir) {
  const find = (object, prefix) => {
    for (const [key, value] of Object.entries(object)) {
      const full = prefix + key;
      if (full.replace(/^Lua\./, '') === LIBRARY) return value;
      if (value !== null && typeof value === 'object' && !Array.isArray(value)) {
        const found = find(value, full + '.');
        if (found !== undefined) return found;
      }
    }
    return undefined;
  };
  for (const name of ['.luarc.json', '.luarc.jsonc']) {
    const rc = parseJsonc(readText(path.join(dir, name)) ?? '');
    if (rc !== null && typeof rc === 'object') return find(rc, '');
  }
  return undefined;
}

/** The path as the settings hold it. "~" keeps the modder's user name out of a mod's folder, which gets shared. */
function settingPath(dir, home, envHome) {
  const relative = path.relative(home, dir);
  // LuaLS expands "~" to HOME when it is set, on Windows too.
  const sameHome = !envHome || path.relative(home, envHome) === '';
  const inside = sameHome && !relative.startsWith('..') && !path.isAbsolute(relative);
  return (inside ? '~/' + relative : dir).replace(/\\/g, '/');
}

/** Whether a library entry is this extension's, from this computer or another one. */
function isOurs(entry, library) {
  const tail = library.split('/').slice(-3).join('/').toLowerCase();
  return typeof entry === 'string' && entry.replace(/\\/g, '/').toLowerCase().endsWith('/' + tail);
}

/** The library list with this extension's entry in it once and every other entry kept. */
function mergeLibrary(current, library) {
  return [...(Array.isArray(current) ? current : []).filter((e) => !isOurs(e, library)), library];
}

/** Makes `to` hold the same files as `from`, writing only what differs. */
function syncFolder(from, to) {
  fs.mkdirSync(to, { recursive: true });
  const names = fs.readdirSync(from);
  for (const name of fs.readdirSync(to)) {
    if (!names.includes(name)) fs.rmSync(path.join(to, name), { recursive: true });
  }
  for (const name of names) {
    const text = fs.readFileSync(path.join(from, name));
    const target = path.join(to, name);
    if (!fs.existsSync(target) || !text.equals(fs.readFileSync(target))) fs.writeFileSync(target, text);
  }
}

function activate(context) {
  const vscode = require('vscode');
  // The extension's own folder has its version in its name, so the settings point at a copy that stays in place.
  const annotations = path.join(context.globalStorageUri.fsPath, 'annotations');
  const library = settingPath(annotations, os.homedir(), process.env.HOME);
  const template = fs.readFileSync(path.join(context.extensionPath, 'luarc.json'), 'utf8');
  const sync = () => syncFolder(path.join(context.extensionPath, 'annotations'), annotations);

  function folderValue(folder, key) {
    const value = vscode.workspace.getConfiguration('Lua', folder.uri).inspect(key);
    return value?.workspaceFolderValue ?? (vscode.workspace.workspaceFile ? undefined : value?.workspaceValue);
  }

  function modFolders(folders) {
    return folders.filter((f) => f.uri.scheme === 'file').map((folder) => {
      const kind = folderKind(folder.uri.fsPath);
      if (!kind) return undefined;
      const rc = luarcLibrary(folder.uri.fsPath);
      const entries = rc ?? folderValue(folder, LIBRARY);
      const ours = Array.isArray(entries) ? entries.filter((e) => isOurs(e, library)) : [];
      let state = 'new';
      if (ours.includes(library)) state = 'ready';
      else if (rc !== undefined) state = 'luarc';
      else if (ours.length) state = 'moved';
      return { folder, kind, state };
    }).filter(Boolean);
  }

  async function writeLibrary({ folder }) {
    await vscode.workspace.getConfiguration('Lua', folder.uri).update(LIBRARY,
      mergeLibrary(folderValue(folder, LIBRARY), library), vscode.ConfigurationTarget.WorkspaceFolder);
  }

  async function setUp(mod) {
    for (const [key, value] of Object.entries(luaSettings(template, mod.kind, library))) {
      if (key !== LIBRARY && folderValue(mod.folder, key) === undefined) {
        await vscode.workspace.getConfiguration('Lua', mod.folder.uri).update(key, value,
          vscode.ConfigurationTarget.WorkspaceFolder);
      }
    }
    await writeLibrary(mod);
  }

  const names = (mods) => mods.map((m) => m.folder.name).join(', ');

  async function check(folders) {
    const mods = modFolders(folders);
    if (mods.some((m) => m.state === 'ready' || m.state === 'moved')) sync();
    for (const mod of mods.filter((m) => m.state === 'moved')) await writeLibrary(mod);

    const never = context.workspaceState.get(NEVER, []);
    const fresh = mods.filter((m) => m.state === 'new' && !never.includes(m.folder.uri.toString()));
    if (!fresh.length) return;
    const yes = 'Set Up';
    const no = 'Never for This Folder';
    const answer = await vscode.window.showInformationMessage(
      `Set up Lua completion and checks for Awakening of Mono mods in ${names(fresh)}? ` +
      'This adds Lua settings to .vscode/settings.json in the folder.', yes, no);
    if (answer === yes) {
      sync();
      for (const mod of fresh) await setUp(mod);
    } else if (answer === no) {
      await context.workspaceState.update(NEVER, [...never, ...fresh.map((m) => m.folder.uri.toString())]);
    }
  }

  async function command() {
    const mods = modFolders(vscode.workspace.workspaceFolders ?? []);
    if (!mods.length) {
      vscode.window.showWarningMessage('No Awakening of Mono mod here. Open a mod\'s folder, or the folder that holds ' +
        'your mods. A mod has a mod.json with id, name, version, author and api.');
      return;
    }
    sync();
    const blocked = mods.filter((m) => m.state === 'luarc');
    const open = mods.filter((m) => m.state !== 'luarc');
    for (const mod of open) await setUp(mod);
    if (open.length) vscode.window.showInformationMessage(`Lua is set up for Awakening of Mono mods in ${names(open)}.`);
    if (blocked.length) {
      vscode.window.showWarningMessage(`The .luarc.json in ${names(blocked)} sets workspace.library, which VS Code's ` +
        `settings cannot change. Remove that entry and run this command again, or add this path to it: ${library}`);
    }
  }

  const report = (work) => work.catch((e) => {
    vscode.window.showErrorMessage(`Awakening of Mono: Lua could not be set up. ${e.message}`);
  });
  context.subscriptions.push(
    vscode.commands.registerCommand('awakeningOfMono.setUp', () => report(command())),
    vscode.workspace.onDidChangeWorkspaceFolders((e) => { report(check(e.added)); }));
  report(check(vscode.workspace.workspaceFolders ?? []));
}

module.exports = {
  activate, folderKind, isModJson, isOurs, luarcLibrary, luaSettings, mergeLibrary, parseJsonc, settingPath, syncFolder,
};
