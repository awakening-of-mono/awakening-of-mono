'use strict';
// The addresses test_issue_url prints, taken as GitHub takes them: the query's values fill the form named by
// `template`, and the submitted body goes through .github/scripts/issue_reports.js.
//   AOM_TEST_ISSUE_URL=<path to test_issue_url> node --test tests/issue_url_roundtrip.test.js
const test = require('node:test');
const assert = require('node:assert');
const fs = require('node:fs');
const path = require('node:path');
const { execFileSync } = require('node:child_process');
const root = path.join(__dirname, '..');
const lib = require(path.join(root, '.github/scripts/issue_reports.js'));

// [id, label, render] of each field, read from the form itself.
function formFields(name) {
  const text = fs.readFileSync(path.join(root, '.github/ISSUE_TEMPLATE', name), 'utf8').replace(/\r\n/g, '\n');
  return text.split(/\n  - type: /).slice(1).map((b) => ({
    id: (b.match(/\n    id: (\S+)/) || [])[1],
    label: (b.match(/\n      label: (.+)/) || [])[1],
    render: (b.match(/\n      render: (\S+)/) || [])[1],
  })).filter((f) => f.id);
}
function submit(url) {
  const q = new URL(url).searchParams;
  const fields = formFields(q.get('template'));
  for (const k of q.keys())
    assert.ok(['template', 'title'].includes(k) || fields.some((f) => f.id === k), `${k} is not a field of the form`);
  const body = fields.map((f) => {
    const v = q.get(f.id);
    return `### ${f.label}\n\n${!v ? '_No response_' : f.render ? '```' + f.render + '\n' + v + '\n```' : v}`;
  }).join('\n\n');
  return { q, title: q.get('title'), body, form: lib.detectForm(body), fields: lib.parseIssueForm(body) };
}

const urls = execFileSync(process.env.AOM_TEST_ISSUE_URL, ['--urls'], { encoding: 'utf8' }).trim().split(/\r?\n/);

test('a crash address comes back whole', () => {
  const r = submit(urls[0]);
  assert.equal(r.form, 'crash');
  for (const id of ['version', 'signature', 'hardware', 'game_state', 'mod_list', 'debug_used', 'stack', 'log_tail'])
    assert.equal(r.fields[id], r.q.get(id), id);
  assert.deepEqual(lib.parseSignature(r.fields.signature), { sig: 'bb2dab35', modded: true, debug: true });
  assert.equal(lib.signatureFromTitle(r.title), 'bb2dab35');
  assert.deepEqual(lib.hardwareFacts(r.fields.hardware),
    { gpu_vendor: 'nvidia', renderer: 'vulkan', driver: 'nvidia 566.36', os: 'Windows 11' });
});
test('a cut crash address still groups', () => {
  assert.ok(urls[1].length < 8192);
  const r = submit(urls[1]);
  assert.equal(r.form, 'crash');
  assert.match(r.fields.log_tail, /\n\[\.\.\. \d+ lines cut\]$/);
  assert.equal(lib.parseSignature(r.fields.signature).sig, 'bb2dab35');
});
test('the hand-filed forms are found from their fields', () => {
  assert.deepEqual(urls.slice(2).map((u) => submit(u).form), ['bug', 'ps2-difference', 'performance', 'mods']);
});
