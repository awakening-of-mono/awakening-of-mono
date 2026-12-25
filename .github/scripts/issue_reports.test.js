'use strict';
// Run: node --test .github/scripts/issue_reports.test.js
const test = require('node:test');
const assert = require('node:assert/strict');
const crypto = require('node:crypto');
const r = require('./issue_reports.js');

const FRAMES = 'EXCEPTION_ACCESS_VIOLATION|bossClimbUpdate|playerGripMove|playerUpdate|gameObjExec|stageMain';

// The signature as the game computes it.
function signature({ modded = false, debug = false } = {}) {
  const canonical = FRAMES + (modded ? '|modded' : '') + (debug ? '|debug' : '');
  const sig = crypto.createHash('sha1').update(canonical, 'utf8').digest('hex').slice(0, 8);
  const marks = (modded ? ' modded' : '') + (debug ? ' debug' : '');
  return { sig, field: `${sig}${marks}\n${canonical}` };
}

function formBody(fields) {
  return Object.entries(fields)
    .map(([label, value]) => `### ${label}\n\n${value === '' ? '_No response_' : value}\n`)
    .join('\n');
}

function crashBody({ modded = false, debug = false } = {}) {
  return formBody({
    'What were you doing?': '',
    'How often does this happen?': 'Sometimes',
    'Game version': '```text\nv0.1.0\n```',
    'Crash signature': signature({ modded, debug }).field,
    System: '```text\nOS: Windows 11\nGPU: NVIDIA GeForce RTX 3060 driver 566.14\nRenderer: D3D11\n```',
    'Where in the game': '',
    'Mods loaded': modded ? '```text\nfox_colossus 1.0.0\n```' : '',
    'Debug options used': debug ? '```text\nfree_camera\nwarp\n```' : '',
    'Stack trace': '```text\nbossClimbUpdate\n```',
    'Last log lines': '',
  });
}

const NO_MODS_DEBUG = '- [X] No mods were loaded and no debug options were used.';

function bugBody() {
  return formBody({
    'Game version': 'v0.1.0',
    System: 'OS: Windows 11',
    'What happened?': 'x',
    'What should have happened?': 'y',
    'How can it be repeated?': '1.',
    'How bad is it?': 'It only looks wrong',
    'Screenshots or video': '',
    'Mods and debug options': NO_MODS_DEBUG,
  });
}

// A fake Octokit holding a list of issues; records the calls the Action makes.
function fakeGithub(issues) {
  const calls = [];
  const find = (n) => issues.find((i) => i.number === n);
  const rest = {
    issues: {
      addLabels: async (a) => {
        calls.push(['addLabels', a.issue_number, a.labels]);
        const it = find(a.issue_number);
        if (it) it.labels.push(...a.labels.map((name) => ({ name })));
      },
      removeLabel: async (a) => calls.push(['removeLabel', a.issue_number, a.name]),
      createComment: async (a) => calls.push(['createComment', a.issue_number, a.body]),
      update: async (a) => {
        calls.push(['update', a.issue_number, a.state || null]);
        const it = find(a.issue_number);
        if (it) Object.assign(it, a.body ? { body: a.body } : {}, a.title ? { title: a.title } : {}, a.state ? { state: a.state } : {});
      },
      get: async (a) => ({ data: find(a.issue_number) }),
      listForRepo: 'listForRepo',
    },
    search: { issuesAndPullRequests: async () => ({ data: { items: [] } }) },
  };
  const paginate = async (fn, opts) => (fn === 'listForRepo' ? issues.filter((i) => i.state === opts.state) : []);
  return { github: { rest, paginate }, calls };
}

function issue(number, body, title) {
  return { number, body, title: title || '[Crash] x', state: 'open', labels: [{ name: 'crash' }], author_association: 'NONE' };
}

async function open(issues, newIssue) {
  const { github, calls } = fakeGithub([...issues.filter((i) => i.number !== newIssue.number), newIssue]);
  const context = { repo: { owner: 'o', repo: 'r' }, payload: { issue: newIssue } };
  const core = { info: () => {} };
  const outcome = await r.handleIssueOpened({ github, context, core });
  return { outcome, calls };
}

const labelsAdded = (calls, n) => calls.filter((c) => c[0] === 'addLabels' && c[1] === n).flatMap((c) => c[2]);

test('signature field carries the modded and debug markers', () => {
  assert.deepEqual(r.parseSignature(signature().field), { sig: signature().sig, modded: false, debug: false });
  const both = r.parseSignature(signature({ modded: true, debug: true }).field);
  assert.equal(both.modded, true);
  assert.equal(both.debug, true);
  assert.equal(r.parseSignature(signature({ debug: true }).field).modded, false);
});

test('the four signature variants all differ', () => {
  const sigs = [{}, { modded: true }, { debug: true }, { modded: true, debug: true }].map((o) => signature(o).sig);
  assert.equal(new Set(sigs).size, 4);
  assert.deepEqual(sigs, ['6582d9b9', 'f0f46bfa', '5ef3c3b5', 'bb2dab35']);
});

test('crash form is detected, debug_used parsed', () => {
  const body = crashBody({ debug: true });
  assert.equal(r.detectForm(body), 'crash');
  assert.equal(r.parseIssueForm(body).debug_used, 'free_camera\nwarp');
});

test('a debug crash groups apart from the same crash without debug', async () => {
  const plain = issue(1, crashBody());
  const res = await open([plain], issue(2, crashBody({ debug: true })));
  assert.equal(res.outcome, 'crash');
  assert.ok(!res.calls.some((c) => c[0] === 'createComment' && c[1] === 1), 'nothing posted on the plain crash');
  assert.ok(!labelsAdded(res.calls, 2).includes('duplicate'));
  assert.deepEqual(labelsAdded(res.calls, 2), ['debug']);

  const again = await open([issue(1, crashBody())], issue(3, crashBody()));
  assert.ok(again.calls.some((c) => c[0] === 'createComment' && c[1] === 1), 'a plain repeat merges into #1');
  assert.ok(labelsAdded(again.calls, 3).includes('duplicate'));
  assert.ok(!labelsAdded(again.calls, 3).includes('debug'));
});

test('a debug repeat merges into the earlier debug crash', async () => {
  const res = await open([issue(1, crashBody()), issue(2, crashBody({ debug: true }))], issue(5, crashBody({ debug: true })));
  const posted = res.calls.find((c) => c[0] === 'createComment' && c[1] === 2);
  assert.ok(posted, 'posted on #2, not #1');
  assert.match(posted[2], /Debug options used/);
  assert.ok(labelsAdded(res.calls, 5).includes('duplicate'));
});

test('a crash both modded and debug carries both labels', async () => {
  const res = await open([], issue(7, crashBody({ modded: true, debug: true })));
  const labels = labelsAdded(res.calls, 7);
  assert.ok(labels.includes('mods'));
  assert.ok(labels.includes('debug'));
});

test('debug label from the debug_used field alone', async () => {
  const body = crashBody().replace('### Debug options used\n\n_No response_', '### Debug options used\n\nwarp');
  const res = await open([], issue(8, body));
  assert.deepEqual(labelsAdded(res.calls, 8), ['debug']);
});

test('the combined mods-and-debug checkbox is recognised by the form check', async () => {
  assert.equal(r.detectForm(bugBody()), 'bug');
  assert.equal(r.parseIssueForm(bugBody()).no_mods, NO_MODS_DEBUG);
  const perf = formBody({
    'Game version': 'v0.1.0',
    System: 'OS: Linux',
    Problem: 'Low frame rate',
    'Frame rate you see': '20',
    'Frame rate you expected': '60',
    Settings: 'x',
    'Where it happens': 'x',
    'Anything else': '',
    'Mods and debug options': NO_MODS_DEBUG,
  });
  assert.equal(r.detectForm(perf), 'performance');
  const res = await open([], { ...issue(9, bugBody(), '[Bug] shadow flickers'), labels: [] });
  assert.equal(res.outcome, 'bug');
  assert.ok(!labelsAdded(res.calls, 9).includes('invalid-template'));
});

test('the old mods-only heading no longer passes the form check', async () => {
  const old = bugBody().replace('### Mods and debug options', '### Mods');
  assert.equal(r.detectForm(old), null);
  const res = await open([], { ...issue(10, old, '[Bug] x'), labels: [] });
  assert.equal(res.outcome, 'closed');
  assert.ok(labelsAdded(res.calls, 10).includes('invalid-template'));
});

test('every form field id in the YAML is mapped from its label', () => {
  const fs = require('node:fs');
  const path = require('node:path');
  const dir = path.join(__dirname, '..', 'ISSUE_TEMPLATE');
  for (const [form, ids] of Object.entries(r.FORMS)) {
    const yml = fs.readFileSync(path.join(dir, `${form}.yml`), 'utf8').replace(/\r\n/g, '\n');
    const found = [];
    for (const m of yml.matchAll(/^ {4}id: (\S+)\n {4}attributes:\n {6}label: (.+)$/gm)) {
      assert.equal(r.FIELD_LABELS[m[2].trim()], m[1], `${form}: label "${m[2]}"`);
      found.push(m[1]);
    }
    assert.deepEqual(found, ids, `${form}: FORMS order`);
  }
});
