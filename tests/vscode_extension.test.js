'use strict';
// The modders' VS Code extension: the .vsix as tools/package_vscode_extension.py packs it, and what extension.js in it
// does, with a stand-in for VS Code. Needs Python (PYTHON names another one) and no VS Code.
//   node --test tests/vscode_extension.test.js
const test = require('node:test');
const assert = require('node:assert');
const fs = require('node:fs');
const os = require('node:os');
const path = require('node:path');
const zlib = require('node:zlib');
const Module = require('node:module');
const { spawnSync } = require('node:child_process');

const root = path.join(__dirname, '..');
const work = fs.mkdtempSync(path.join(os.tmpdir(), 'aom_vscode_'));
test.after(() => fs.rmSync(work, { recursive: true, force: true }));

function pack(out, ...args) {
  return spawnSync(process.env.PYTHON || 'python',
    [path.join(root, 'tools/package_vscode_extension.py'), '--out', path.join(work, out), ...args], { encoding: 'utf8' });
}
function unzip(file) {
  const zip = fs.readFileSync(file);
  const end = zip.lastIndexOf('PK\x05\x06', undefined, 'latin1');
  const out = new Map();
  let at = zip.readUInt32LE(end + 16);
  for (let n = zip.readUInt16LE(end + 10); n > 0; n--) {
    const [size, nameLength, extra, comment] = [zip.readUInt32LE(at + 20), ...[28, 30, 32].map((o) => zip.readUInt16LE(at + o))];
    const local = zip.readUInt32LE(at + 42);
    const start = local + 30 + zip.readUInt16LE(local + 26) + zip.readUInt16LE(local + 28);
    out.set(zip.toString('utf8', at + 46, at + 46 + nameLength), zlib.inflateRawSync(zip.subarray(start, start + size)));
    at += 46 + nameLength + extra + comment;
  }
  return out;
}

const packed = pack('a', '--version', '1.2.3-rc.4');
assert.strictEqual(packed.status, 0, packed.stderr || String(packed.error));
const vsix = path.join(work, 'a', 'awakening_of_mono-1.2.3-rc.4-vscode.vsix');
const files = unzip(vsix);
const installed = path.join(work, 'installed');
for (const [name, data] of files) {
  if (!name.startsWith('extension/')) continue;
  const target = path.join(installed, name.slice('extension/'.length));
  fs.mkdirSync(path.dirname(target), { recursive: true });
  fs.writeFileSync(target, data);
}
const extension = require(path.join(installed, 'extension.js'));

test('the .vsix holds every file, with a plain version', () => {
  const manifest = JSON.parse(files.get('extension/package.json'));
  assert.strictEqual(manifest.version, '1.2.3');
  assert.match(files.get('extension.vsixmanifest').toString(), /<Identity [^>]*Version="1\.2\.3"/);
  assert.ok(files.has('[Content_Types].xml'));
  for (const name of [manifest.main.replace('./', ''), manifest.icon, 'README.md', 'LICENSE.txt', 'luarc.json'])
    assert.ok(files.has('extension/' + name), name);
  const annotations = fs.readdirSync(path.join(root, 'mods_sdk/annotations')).sort();
  assert.ok(annotations.length > 0);
  assert.deepStrictEqual(
    [...files.keys()].filter((n) => n.startsWith('extension/annotations/')).map((n) => path.basename(n)).sort(), annotations);
  const types = files.get('[Content_Types].xml').toString();
  for (const name of files.keys())
    if (name !== '[Content_Types].xml') assert.ok(types.includes(`Extension="${path.extname(name)}"`), name);
});

test('packing twice gives the same bytes', () => {
  assert.strictEqual(pack('b', '--version', '1.2.3-rc.4').status, 0);
  assert.ok(fs.readFileSync(vsix).equals(fs.readFileSync(path.join(work, 'b', path.basename(vsix)))));
});

test('versions', () => {
  for (const bad of ['1.2', 'v1.2.3', '1.02.3', '1.2.3-', '1.2.3-rc.01', '1.2.3+1', '1.2.3\n', '../1.2.3', '1.2.\u0663'])
    assert.strictEqual(pack('bad', '--version=' + bad).status, 2, JSON.stringify(bad));
  assert.ok(!fs.existsSync(path.join(work, 'bad')));
  assert.strictEqual(pack('own').status, 0);
  const own = JSON.parse(fs.readFileSync(path.join(root, 'mods_sdk/vscode/package.json'))).version;
  assert.deepStrictEqual(fs.readdirSync(path.join(work, 'own')), [`awakening_of_mono-${own}-vscode.vsix`]);
});

test('mod.json is told from other files of that name', () => {
  const samples = path.join(root, 'mods_examples');
  for (const id of fs.readdirSync(samples)) {
    const file = path.join(samples, id, 'mod.json');
    if (fs.existsSync(file)) assert.ok(extension.isModJson(fs.readFileSync(file, 'utf8')), id);
  }
  assert.strictEqual(extension.folderKind(samples), 'mods');
  assert.strictEqual(extension.folderKind(path.join(samples, 'hud_demo')), 'mod');
  assert.strictEqual(extension.folderKind(path.join(root, 'mods_sdk')), undefined);
  for (const other of ['', 'null', '[]', '{', '{"id":"x","name":"X","version":"1","author":"","api":"2"}',
    '{"id":"Some-Mod","name":"X","version":"1.0.0","author":"a","api":1}', '{"name":"X","version":"1.0.0","author":"a"}'])
    assert.ok(!extension.isModJson(other), other);
});

test('paths and lists', () => {
  const home = path.join(work, 'home');
  const lib = path.join(home, 'x y', 'annotations');
  assert.strictEqual(extension.settingPath(lib, home, undefined), '~/x y/annotations');
  assert.strictEqual(extension.settingPath(lib, home, home), '~/x y/annotations');
  assert.strictEqual(extension.settingPath(lib, home, work), lib.replace(/\\/g, '/'));
  assert.strictEqual(extension.settingPath(work, home, undefined), work.replace(/\\/g, '/'));
  const ours = '~/new/globalStorage/a.b/annotations';
  assert.deepStrictEqual(extension.mergeLibrary(['mine', '/old/globalStorage/a.b/annotations'], ours), ['mine', ours]);
  assert.deepStrictEqual(extension.parseJsonc('{ // x\n "a": "// , }", /* y */ "b": [1,], }'), { a: '// , }', b: [1] });
});

// A window with these folders open, each with its .vscode/settings.json in memory; `answer` is the button pressed.
async function open(dirs, { settings = {}, never = [], answer, command } = {}) {
  const seen = { settings, never, questions: [], messages: [] };
  const commands = {};
  const folders = dirs.map((dir) => ({ name: path.basename(dir), uri: { scheme: 'file', fsPath: dir, toString: () => dir } }));
  const message = async (text, ...buttons) => {
    (buttons.length ? seen.questions : seen.messages).push(text);
    return buttons.length ? answer : undefined;
  };
  const vscode = {
    ConfigurationTarget: { WorkspaceFolder: 3 },
    commands: { registerCommand: (name, run) => { commands[name] = run; } },
    window: { showInformationMessage: message, showWarningMessage: message, showErrorMessage: message },
    workspace: {
      workspaceFolders: folders,
      onDidChangeWorkspaceFolders: () => undefined,
      getConfiguration: (section, uri) => ({
        inspect: (key) => ({ workspaceValue: settings[uri.fsPath]?.[`${section}.${key}`] }),
        update: async (key, value, target) => {
          assert.strictEqual(target, 3);
          (settings[uri.fsPath] ??= {})[`${section}.${key}`] = value;
        },
      }),
    },
  };
  const load = Module._load;
  Module._load = (name, ...rest) => (name === 'vscode' ? vscode : load(name, ...rest));
  try {
    extension.activate({
      extensionPath: installed, subscriptions: [], globalStorageUri: { fsPath: storage },
      workspaceState: { get: () => seen.never, update: async (key, value) => { seen.never = value; } },
    });
  } finally {
    Module._load = load;
  }
  await new Promise(setImmediate);
  if (command) await commands['awakeningOfMono.setUp']();
  return seen;
}
const storage = path.join(work, 'globalStorage', 'awakening-of-mono.awakening-of-mono-mods');
const library = extension.settingPath(path.join(storage, 'annotations'), os.homedir(), process.env.HOME);
const modJson = '{"id":"m","name":"M","version":"0.1.0","author":"","api":2}';
function folder(name, contents) {
  const dir = path.join(work, 'folders', name);
  for (const [file, text] of Object.entries(contents)) {
    fs.mkdirSync(path.dirname(path.join(dir, file)), { recursive: true });
    fs.writeFileSync(path.join(dir, file), text);
  }
  return dir;
}

test('a mod is asked about once, and set up as the template says', async () => {
  const dir = folder('mod', { 'mod.json': modJson });
  const closed = await open([dir]);
  assert.strictEqual(closed.questions.length, 1);
  assert.deepStrictEqual(closed.settings, {});

  const template = extension.parseJsonc(fs.readFileSync(path.join(root, 'mods_sdk/template/.luarc.json'), 'utf8'));
  delete template.$schema;
  const want = Object.fromEntries(Object.entries(template).map(([k, v]) => ['Lua.' + k, v]));
  want['Lua.workspace.library'] = [library];
  const { settings } = await open([dir], { answer: 'Set Up' });
  assert.deepStrictEqual(settings[dir], want);
  assert.deepStrictEqual(fs.readdirSync(path.join(storage, 'annotations')), fs.readdirSync(path.join(installed, 'annotations')));

  // The next window: no question, and an older version's files are replaced.
  fs.writeFileSync(path.join(storage, 'annotations', 'gone.lua'), '');
  fs.writeFileSync(path.join(storage, 'annotations', 'core.lua'), 'old');
  assert.deepStrictEqual((await open([dir], { settings })).questions, []);
  assert.ok(!fs.existsSync(path.join(storage, 'annotations', 'gone.lua')));
  assert.ok(files.get('extension/annotations/core.lua').equals(fs.readFileSync(path.join(storage, 'annotations', 'core.lua'))));

  const refused = await open([dir], { answer: 'Never for This Folder' });
  assert.deepStrictEqual((await open([dir], { never: refused.never })).questions, []);
});

test('settings of the folder are kept, an entry from another computer is replaced', async () => {
  const dir = folder('kept', { 'mod.json': modJson });
  const kept = { [dir]: { 'Lua.runtime.version': 'Lua 5.3', 'Lua.workspace.library': ['mine'] } };
  await open([dir], { settings: kept, answer: 'Set Up' });
  assert.strictEqual(kept[dir]['Lua.runtime.version'], 'Lua 5.3');
  assert.deepStrictEqual(kept[dir]['Lua.workspace.library'], ['mine', library]);

  const moved = { [dir]: { 'Lua.workspace.library':
    ['~/.config/Code/User/globalStorage/awakening-of-mono.awakening-of-mono-mods/annotations'] } };
  assert.deepStrictEqual((await open([dir], { settings: moved })).questions, []);
  assert.deepStrictEqual(moved[dir], { 'Lua.workspace.library': [library] });
});

test('several mods in the folder: scripts are found in each', async () => {
  const dir = folder('mods', { 'one/mod.json': modJson, 'two/mod.json': modJson });
  const { settings } = await open([dir], { answer: 'Set Up' });
  assert.ok(!('Lua.runtime.pathStrict' in settings[dir]));
  assert.deepStrictEqual(settings[dir]['Lua.workspace.library'], [library]);
});

test('a .luarc.json is never changed, and blocks only when it sets the library', async () => {
  const own = '{ /* mine */ "Lua": { "workspace": { "library": ["x"] } } }';
  const dir = folder('luarc', { 'mod.json': modJson, '.luarc.json': own });
  const seen = await open([dir], { answer: 'Set Up', command: true });
  assert.deepStrictEqual([seen.settings, seen.questions, seen.messages.length], [{}, [], 1]);
  assert.ok(seen.messages[0].includes(library));
  assert.strictEqual(fs.readFileSync(path.join(dir, '.luarc.json'), 'utf8'), own);

  const other = folder('luarc_other', { 'mod.json': modJson, '.luarc.json': '{"diagnostics.globals": ["x"]}' });
  assert.deepStrictEqual((await open([other], { answer: 'Set Up' })).settings[other]['Lua.workspace.library'], [library]);
});

test('a folder without a mod is left alone', async () => {
  const dir = folder('other', { 'mod.json': '{"name":"X","version":"1.0.0"}', 'main.lua': '' });
  const seen = await open([dir], { answer: 'Set Up', command: true });
  assert.deepStrictEqual([seen.settings, seen.questions, seen.messages.length], [{}, [], 1]);
});
