'use strict';
// Parsing and actions for the issue-report workflows.
// Everything read from an issue is untrusted text: every parser returns a safe empty value on bad input.

// Issue-form labels as they appear in a submitted body ("### <label>"), mapped to the field ids in
// .github/ISSUE_TEMPLATE/*.yml. A label shared by two forms always maps to the same id.
const FIELD_LABELS = {
  'What were you doing?': 'description',
  'How often does this happen?': 'frequency',
  'Game version': 'version',
  'Crash signature': 'signature',
  'System': 'hardware',
  'Where in the game': 'game_state',
  'Mods loaded': 'mod_list',
  'Debug options used': 'debug_used',
  'Stack trace': 'stack',
  'Last log lines': 'log_tail',
  'What happened?': 'what_happened',
  'What should have happened?': 'expected',
  'How can it be repeated?': 'steps',
  'How bad is it?': 'severity',
  'Screenshots or video': 'media',
  'Mods and debug options': 'no_mods',
  'Compared against': 'compared_against',
  'Category': 'category',
  'What is different?': 'difference',
  'Port screenshots or video': 'port_evidence',
  'Original screenshots or video': 'original_evidence',
  'Checks': 'checks',
  'Problem': 'problem',
  'Frame rate you see': 'fps_seen',
  'Frame rate you expected': 'fps_expected',
  'Settings': 'settings',
  'Where it happens': 'where',
  'Anything else': 'details',
  'Mod API version': 'mod_api_version',
  'Smallest case that shows it': 'minimal_case',
  'Mod files or script': 'mod_files',
};

// Field ids of each form, in form order. A body is that form's only if every one of its headings is present
// (GitHub writes every field, "_No response_" for an empty one), so a label set through the API is not enough.
const FORMS = {
  crash: ['description', 'frequency', 'version', 'signature', 'hardware', 'game_state', 'mod_list', 'debug_used', 'stack', 'log_tail'],
  bug: ['version', 'hardware', 'what_happened', 'expected', 'steps', 'severity', 'media', 'no_mods'],
  'ps2-difference': ['version', 'hardware', 'compared_against', 'category', 'difference', 'port_evidence', 'original_evidence', 'checks'],
  performance: ['version', 'hardware', 'problem', 'fps_seen', 'fps_expected', 'settings', 'where', 'details', 'no_mods'],
  mods: ['version', 'mod_api_version', 'mod_list', 'what_happened', 'minimal_case', 'mod_files'],
};
const CHOOSE_URL = 'https://github.com/awakening-of-mono/awakening-of-mono/issues/new/choose';
const TRUSTED_AUTHORS = ['OWNER', 'MEMBER', 'COLLABORATOR'];
const SUMMARY_START = '<!-- aom-crash-summary:start -->';
const SUMMARY_END = '<!-- aom-crash-summary:end -->';
const DOMINANT_MIN_REPORTS = 5;
const DOMINANT_SHARE = 0.9;

function str(v) {
  return typeof v === 'string' ? v : '';
}

// A submitted field value: "_No response_" and empty become '', a single wrapping code fence is removed.
function cleanValue(raw) {
  let v = str(raw).replace(/\r\n/g, '\n').trim();
  if (v === '_No response_' || v === 'None') return '';
  const fence = v.match(/^(`{3,}|~{3,})[^\n]*\n([\s\S]*?)\n?\1\s*$/);
  if (fence) v = fence[2];
  return v.trim();
}

// { fieldId: value } from an issue-form body. Unknown headings are kept under their lowercased label.
function parseIssueForm(body) {
  const out = {};
  const text = str(body).replace(/\r\n/g, '\n');
  const parts = text.split(/^###[ \t]+(.+?)[ \t]*$/m);
  for (let i = 1; i + 1 < parts.length; i += 2) {
    const label = parts[i].trim();
    const id = FIELD_LABELS[label] || label.toLowerCase();
    if (!(id in out)) out[id] = cleanValue(parts[i + 1]);
  }
  return out;
}

// The form an issue body was submitted from, or null. Checked in FORMS order; no two forms share a field set.
function detectForm(body) {
  const present = new Set();
  for (const m of str(body).replace(/\r\n/g, '\n').matchAll(/^###[ \t]+(.+?)[ \t]*$/gm)) {
    const id = FIELD_LABELS[m[1].trim()];
    if (id) present.add(id);
  }
  for (const [form, ids] of Object.entries(FORMS)) if (ids.every((id) => present.has(id))) return form;
  return null;
}

// "Key: value" lines -> { key: value } with lowercased, space-collapsed keys.
function parseKeyValues(text) {
  const out = {};
  for (const line of str(text).split('\n')) {
    const m = line.match(/^\s*[-*]?\s*([A-Za-z][A-Za-z0-9 /_.-]{0,40}?)\s*:\s*(.*?)\s*$/);
    if (m && m[2] !== '') {
      const key = m[1].toLowerCase().replace(/\s+/g, ' ');
      if (!(key in out)) out[key] = m[2];
    }
  }
  return out;
}

// The signature field: line 1 "<8 hex>", then " modded" and/or " debug"; later lines carry the canonical string.
function parseSignature(text) {
  const t = str(text);
  const m = t.match(/\b([0-9a-fA-F]{8})\b/);
  if (!m) return null;
  return { sig: m[1].toLowerCase(), modded: /\bmodded\b/i.test(t), debug: /\bdebug\b/i.test(t) };
}

function signatureFromTitle(title) {
  const m = str(title).match(/\[sig:([0-9a-fA-F]{8})\]/);
  return m ? m[1].toLowerCase() : null;
}

// The signature an existing issue is filed under: summary marker, then signature field, then title.
function issueSignature(issue) {
  const body = str(issue && issue.body);
  const marker = body.match(/<!-- aom-sig:([0-9a-f]{8}) -->/);
  if (marker) return marker[1];
  const field = parseSignature(parseIssueForm(body).signature);
  if (field) return field.sig;
  return signatureFromTitle(issue && issue.title);
}

// SemVer with an optional leading "v"; build metadata ignored; prerelease identifiers compared per
// SemVer 2.0 (numeric ones numerically, so dev.10 > dev.9). Returns null for anything else.
function parseVersion(s) {
  const m = str(s)
    .trim()
    .match(/^v?(\d+)\.(\d+)\.(\d+)(?:-([0-9A-Za-z.-]+))?(?:\+[0-9A-Za-z.-]+)?$/);
  if (!m) return null;
  return { core: [Number(m[1]), Number(m[2]), Number(m[3])], pre: m[4] ? m[4].split('.') : [] };
}

function compareVersions(a, b) {
  const x = typeof a === 'string' ? parseVersion(a) : a;
  const y = typeof b === 'string' ? parseVersion(b) : b;
  if (!x || !y) return null;
  for (let i = 0; i < 3; i++) if (x.core[i] !== y.core[i]) return x.core[i] < y.core[i] ? -1 : 1;
  if (!x.pre.length || !y.pre.length) return x.pre.length === y.pre.length ? 0 : x.pre.length ? -1 : 1;
  for (let i = 0; i < Math.max(x.pre.length, y.pre.length); i++) {
    if (i >= x.pre.length) return -1;
    if (i >= y.pre.length) return 1;
    const p = x.pre[i];
    const q = y.pre[i];
    const pn = /^\d+$/.test(p);
    const qn = /^\d+$/.test(q);
    if (pn && qn) {
      if (Number(p) !== Number(q)) return Number(p) < Number(q) ? -1 : 1;
    } else if (pn !== qn) {
      return pn ? -1 : 1;
    } else if (p !== q) {
      return p < q ? -1 : 1;
    }
  }
  return 0;
}

// The first version-looking token of a version field.
function versionOf(text) {
  const m = str(text).match(/v?\d+\.\d+\.\d+(?:-[0-9A-Za-z.-]+)?(?:\+[0-9A-Za-z.-]+)?/);
  return m ? m[0] : str(text).split('\n')[0].trim().slice(0, 60);
}

function gpuVendor(gpu) {
  const g = str(gpu).toLowerCase();
  if (!g) return '';
  if (/nvidia|geforce|quadro|\brtx\b|\bgtx\b/.test(g)) return 'nvidia';
  if (/\bamd\b|radeon|\bati\b/.test(g)) return 'amd';
  if (/intel|\barc\b|iris|\buhd\b/.test(g)) return 'intel';
  if (/apple/.test(g)) return 'apple';
  if (/qualcomm|adreno/.test(g)) return 'qualcomm';
  if (/\bmali\b|\barm\b/.test(g)) return 'arm';
  return 'other';
}

// "Vulkan (fallback from D3D11)" -> "vulkan".
function rendererName(r) {
  const m = str(r).trim().toLowerCase().match(/^(vulkan|d3d1[12]|direct3d ?1[12]|opengl(?: ?es)?|metal)/);
  if (!m) return str(r).trim() ? 'other' : '';
  return m[1].replace(/^direct3d ?/, 'd3d').replace(/\s+/g, '');
}

function hardwareFacts(hardwareText) {
  const kv = parseKeyValues(hardwareText);
  const gpu = kv.gpu || '';
  let driver = kv.driver || '';
  if (!driver) {
    const m = gpu.match(/driver\s*([0-9][\w.-]*)/i);
    if (m) driver = m[1];
  }
  const vendor = gpuVendor(gpu);
  return {
    gpu_vendor: vendor || 'unknown',
    renderer: rendererName(kv.renderer) || 'unknown',
    driver: driver ? `${vendor || 'unknown'} ${driver}`.slice(0, 60) : 'unknown',
    os: (kv.os || 'unknown').slice(0, 60),
  };
}

function emptySummary(sig) {
  return { sig, count: 0, first_version: '', latest_version: '', gpu_vendor: {}, renderer: {}, driver: {}, os: {} };
}

function addReport(summary, fields) {
  const s = summary;
  s.count += 1;
  const v = versionOf(fields.version);
  if (v) {
    if (!s.first_version || compareVersions(v, s.first_version) === -1) s.first_version = v;
    if (!s.latest_version || compareVersions(v, s.latest_version) === 1) s.latest_version = v;
  }
  const facts = hardwareFacts(fields.hardware);
  for (const k of ['gpu_vendor', 'renderer', 'driver', 'os']) {
    const bucket = s[k] && typeof s[k] === 'object' ? s[k] : (s[k] = {});
    bucket[facts[k]] = (Number(bucket[facts[k]]) || 0) + 1;
  }
  return s;
}

// The summary stored in an issue body, or null when there is none or it does not parse.
function readSummary(body) {
  const m = str(body).match(/<!-- aom-crash-data: (\{[^\n]*?\}) -->/);
  if (!m) return null;
  try {
    const d = JSON.parse(m[1]);
    if (!d || typeof d.count !== 'number') return null;
    return Object.assign(emptySummary(d.sig), d);
  } catch (e) {
    return null;
  }
}

function countTable(title, counts) {
  const rows = Object.entries(counts || {}).sort((a, b) => b[1] - a[1]);
  if (!rows.length) return '';
  return `| ${title} | Reports |\n|---|---|\n` + rows.map(([k, n]) => `| ${escapeCell(k)} | ${n} |`).join('\n') + '\n';
}

function escapeCell(s) {
  return str(s).replace(/[|<>]/g, ' ').replace(/@/g, '@​');
}

function renderSummary(s) {
  // A "--" inside the JSON would end the HTML comment early.
  const json = JSON.stringify(s).replace(/--/g, '-‐');
  return [
    SUMMARY_START,
    `<!-- aom-sig:${s.sig} -->`,
    `<!-- aom-crash-data: ${json} -->`,
    `**Crash summary** (kept up to date automatically) - signature \`${s.sig}\``,
    '',
    `Reports: **${s.count}** - first seen in \`${escapeCell(s.first_version) || '?'}\`, latest \`${escapeCell(s.latest_version) || '?'}\``,
    '',
    countTable('GPU vendor', s.gpu_vendor),
    countTable('Renderer', s.renderer),
    countTable('Driver', s.driver),
    countTable('OS', s.os),
    SUMMARY_END,
    '',
  ].join('\n');
}

function writeSummary(body, summary) {
  const b = str(body);
  const block = renderSummary(summary);
  const start = b.indexOf(SUMMARY_START);
  const end = b.indexOf(SUMMARY_END);
  if (start !== -1 && end > start) return b.slice(0, start) + block + b.slice(end + SUMMARY_END.length).replace(/^\n+/, '');
  return block + '\n' + b;
}

// gpu:<vendor> / renderer:<name> labels for values held by >= 90% of >= 5 reports.
function dominantLabels(s) {
  const labels = [];
  if (!s || s.count < DOMINANT_MIN_REPORTS) return labels;
  for (const [key, prefix] of [['gpu_vendor', 'gpu'], ['renderer', 'renderer']]) {
    for (const [value, n] of Object.entries(s[key] || {})) {
      if (value !== 'unknown' && value !== 'other' && n / s.count >= DOMINANT_SHARE) labels.push(`${prefix}:${value}`);
    }
  }
  return labels;
}

function neutralise(text) {
  return str(text).replace(/@/g, '@​');
}

function fenced(text, lang) {
  const t = str(text);
  const longest = Math.max(2, ...(t.match(/`+/g) || []).map((x) => x.length));
  const f = '`'.repeat(longest + 1);
  return `${f}${lang || ''}\n${t}\n${f}`;
}

function reportComment(issue, fields, heading) {
  const lines = [heading || `Another report of this crash: #${issue.number}`, ''];
  lines.push(`- Version: \`${neutralise(versionOf(fields.version)) || '?'}\``);
  if (fields.frequency) lines.push(`- How often: ${neutralise(fields.frequency)}`);
  lines.push('', '**System**', fenced(fields.hardware || '(not given)', 'text'));
  if (fields.game_state) lines.push('', '**Where in the game**', fenced(fields.game_state, 'text'));
  if (fields.mod_list) lines.push('', '**Mods loaded**', fenced(fields.mod_list, 'text'));
  if (fields.debug_used) lines.push('', '**Debug options used**', fenced(fields.debug_used, 'text'));
  if (fields.description) lines.push('', '**What the player was doing**', '', neutralise(fields.description).replace(/^/gm, '> '));
  lines.push('', '<details><summary>Stack trace</summary>', '', fenced(fields.stack || '(not given)', 'text'), '', '</details>');
  if (fields.log_tail) lines.push('', '<details><summary>Last log lines</summary>', '', fenced(fields.log_tail, 'text'), '', '</details>');
  const out = lines.join('\n');
  return out.length > 60000 ? out.slice(0, 60000) + '\n\n(cut to fit a comment)' : out;
}

function fixedInVersion(issue) {
  for (const l of (issue && issue.labels) || []) {
    const name = typeof l === 'string' ? l : str(l && l.name);
    const m = name.match(/^fixed-in:\s*(.+)$/);
    if (m) return m[1].trim();
  }
  const m = str(issue && issue.body).match(/<!-- aom-fixed-in:\s*([^\s>]+)\s*-->/);
  return m ? m[1] : null;
}

function hasLabel(issue, name) {
  return ((issue && issue.labels) || []).some((l) => (typeof l === 'string' ? l : l && l.name) === name);
}

const STOPWORDS = new Set(
  'about after again also bug crash does doesnt from game have into just like mods only performance problem should some than that their them then there this when where which while with without wont would difference'.split(' ')
);

function titleKeywords(title) {
  const words = str(title)
    .replace(/\[[^\]]*\]/g, ' ')
    .toLowerCase()
    .match(/[a-z0-9][a-z0-9'-]{3,}/g);
  const seen = [];
  for (const w of words || []) {
    const k = w.replace(/'/g, '');
    if (!STOPWORDS.has(k) && !seen.includes(k)) seen.push(k);
  }
  return seen.slice(0, 5);
}

// ---- GitHub side --------------------------------------------------------------------------------

async function closeAsDuplicate(github, repo, number) {
  try {
    await github.rest.issues.update({ ...repo, issue_number: number, state: 'closed', state_reason: 'duplicate' });
  } catch (e) {
    await github.rest.issues.update({ ...repo, issue_number: number, state: 'closed', state_reason: 'not_planned' });
  }
}

async function setDominantLabels(github, repo, issue, summary) {
  const want = dominantLabels(summary);
  const have = ((issue && issue.labels) || []).map((l) => (typeof l === 'string' ? l : l.name));
  const add = want.filter((l) => !have.includes(l));
  const drop = have.filter((l) => /^(gpu|renderer):/.test(l) && !want.includes(l));
  if (add.length) await github.rest.issues.addLabels({ ...repo, issue_number: issue.number, labels: add });
  for (const name of drop) {
    try {
      await github.rest.issues.removeLabel({ ...repo, issue_number: issue.number, name });
    } catch (e) {
      // already gone
    }
  }
}

// Folds one report into the summary on the canonical issue, starting it from the canonical's own report.
async function updateSummary(github, repo, canonicalNumber, newFields, sig) {
  const { data: fresh } = await github.rest.issues.get({ ...repo, issue_number: canonicalNumber });
  let summary = readSummary(fresh.body);
  if (!summary) summary = addReport(emptySummary(issueSignature(fresh) || sig), parseIssueForm(fresh.body));
  if (newFields) addReport(summary, newFields);
  const update = { ...repo, issue_number: canonicalNumber, body: writeSummary(fresh.body, summary) };
  if (!signatureFromTitle(fresh.title)) update.title = `${str(fresh.title).trim()} [sig:${summary.sig}]`.slice(0, 250);
  await github.rest.issues.update(update);
  await setDominantLabels(github, repo, fresh, summary);
  return summary;
}

async function findSameSignature(github, repo, sig, selfNumber) {
  const found = new Map();
  const consider = (it) => {
    if (!it || it.pull_request || it.number === selfNumber || hasLabel(it, 'duplicate')) return;
    if (issueSignature(it) === sig) found.set(it.number, it);
  };
  // Open crash issues come from a listing, which is consistent; closed ones from search, which may lag.
  const open = await github.paginate(github.rest.issues.listForRepo, { ...repo, state: 'open', labels: 'crash', per_page: 100 });
  open.forEach(consider);
  try {
    const q = `repo:${repo.owner}/${repo.repo} is:issue label:crash ${sig}`;
    const res = await github.rest.search.issuesAndPullRequests({ q, per_page: 50 });
    res.data.items.forEach(consider);
  } catch (e) {
    // search is a best effort; the listing above already covers open issues
  }
  return [...found.values()].sort((a, b) => a.number - b.number);
}

async function handleCrashOpened({ github, context, core }) {
  const repo = context.repo;
  const issue = context.payload.issue;
  const fields = parseIssueForm(issue.body);
  const sigInfo = parseSignature(fields.signature) || (signatureFromTitle(issue.title) ? { sig: signatureFromTitle(issue.title), modded: false, debug: false } : null);

  const kinds = [];
  if ((sigInfo && sigInfo.modded) || fields.mod_list) kinds.push('mods');
  if ((sigInfo && sigInfo.debug) || fields.debug_used) kinds.push('debug');
  if (kinds.length) await github.rest.issues.addLabels({ ...repo, issue_number: issue.number, labels: kinds });
  if (!sigInfo) {
    core.info('No signature; leaving the report for a maintainer.');
    await github.rest.issues.addLabels({ ...repo, issue_number: issue.number, labels: ['needs-triage'] });
    return;
  }
  const sig = sigInfo.sig;
  const matches = await findSameSignature(github, repo, sig, issue.number);
  const openOlder = matches.filter((m) => m.state === 'open' && m.number < issue.number);
  const version = versionOf(fields.version);

  if (openOlder.length) {
    const canonical = openOlder[0];
    await github.rest.issues.createComment({ ...repo, issue_number: canonical.number, body: reportComment(issue, fields) });
    await updateSummary(github, repo, canonical.number, fields, sig);
    await github.rest.issues.createComment({
      ...repo,
      issue_number: issue.number,
      body: `Thank you. This crash is already reported in #${canonical.number}; your report was added there.\n\nDuplicate of #${canonical.number}`,
    });
    await github.rest.issues.addLabels({ ...repo, issue_number: issue.number, labels: ['duplicate'] });
    await closeAsDuplicate(github, repo, issue.number);
    return;
  }

  const fixed = matches
    .filter((m) => m.state === 'closed' && fixedInVersion(m))
    .sort((a, b) => b.number - a.number)[0];
  if (fixed) {
    const fixedVer = fixedInVersion(fixed);
    const cmp = compareVersions(version, fixedVer);
    if (cmp === 1) {
      await github.rest.issues.update({ ...repo, issue_number: fixed.number, state: 'open', state_reason: 'reopened' });
      await github.rest.issues.addLabels({ ...repo, issue_number: fixed.number, labels: ['regression'] });
      await github.rest.issues.createComment({
        ...repo,
        issue_number: fixed.number,
        body: reportComment(issue, fields, `Regression: this crash came back in \`${neutralise(version)}\`, after the fix in \`${neutralise(fixedVer)}\` (report #${issue.number}).`),
      });
    } else {
      await github.rest.issues.createComment({ ...repo, issue_number: fixed.number, body: reportComment(issue, fields, `Report from a version without the fix: #${issue.number}`) });
    }
    await updateSummary(github, repo, fixed.number, fields, sig);
    const note =
      cmp === 1
        ? `Thank you. This crash was fixed in ${fixedVer} and has come back; #${fixed.number} is reopened with your report.`
        : cmp === null
          ? `Thank you. This crash is tracked in #${fixed.number}, fixed in ${fixedVer}. Your version could not be compared with that one.`
          : `Thank you. This crash is fixed in ${fixedVer}; updating the game should stop it. Your report was added to #${fixed.number}.`;
    await github.rest.issues.createComment({ ...repo, issue_number: issue.number, body: `${neutralise(note)}\n\nDuplicate of #${fixed.number}` });
    await github.rest.issues.addLabels({ ...repo, issue_number: issue.number, labels: ['duplicate'] });
    await closeAsDuplicate(github, repo, issue.number);
    return;
  }

  // First report of this signature: this issue is the canonical one.
  await updateSummary(github, repo, issue.number, null, sig);
  const closedEarlier = matches.filter((m) => m.state === 'closed');
  if (closedEarlier.length) {
    await github.rest.issues.createComment({
      ...repo,
      issue_number: issue.number,
      body: `Earlier closed report(s) with this signature, without a fixed-in version: ${closedEarlier.map((m) => `#${m.number}`).join(', ')}`,
    });
  }
}

async function handleHandFiledOpened({ github, context, core, form }) {
  const repo = context.repo;
  const issue = context.payload.issue;
  const fields = parseIssueForm(issue.body);

  if ((form || detectForm(issue.body)) === 'ps2-difference' && fields.category) {
    const slug = fields.category.toLowerCase().replace(/[^a-z0-9]+/g, '-').replace(/^-|-$/g, '').slice(0, 30);
    if (slug) await github.rest.issues.addLabels({ ...repo, issue_number: issue.number, labels: [`area:${slug}`] });
  }

  const words = titleKeywords(issue.title);
  if (!words.length) return;
  const q = `repo:${repo.owner}/${repo.repo} is:issue is:open in:title ${words.join(' OR ')}`;
  let items = [];
  try {
    items = (await github.rest.search.issuesAndPullRequests({ q, per_page: 10 })).data.items;
  } catch (e) {
    core.info(`Search failed: ${e.message}`);
    return;
  }
  const similar = items.filter((it) => it.number !== issue.number && !it.pull_request).slice(0, 5);
  if (!similar.length) return;
  const list = similar.map((it) => `- #${it.number} ${neutralise(it.title)}`).join('\n');
  await github.rest.issues.createComment({
    ...repo,
    issue_number: issue.number,
    body: `These open issues may be about the same problem:\n\n${list}\n\nIf one of them is, a comment there helps more than a new issue. This one stays open either way.`,
  });
}

// Entry point for issues.opened: enforce the forms first, then hand the issue to the action for its form.
// An issue closed here is never seen by the others, and the form found in the body (not its labels) decides.
async function handleIssueOpened({ github, context, core }) {
  const repo = context.repo;
  const issue = context.payload.issue;
  const form = detectForm(issue.body);
  if (!form) {
    if (TRUSTED_AUTHORS.includes(str(issue.author_association))) {
      core.info(`No form, but the author is ${issue.author_association}; left alone.`);
      return 'trusted';
    }
    await github.rest.issues.createComment({
      ...repo,
      issue_number: issue.number,
      body: `Thank you for the report. Issues here are opened from one of the report forms, so this one is closed. Please pick the form that fits: ${CHOOSE_URL}`,
    });
    await github.rest.issues.addLabels({ ...repo, issue_number: issue.number, labels: ['invalid-template'] });
    await github.rest.issues.update({ ...repo, issue_number: issue.number, state: 'closed', state_reason: 'not_planned' });
    return 'closed';
  }
  if (form === 'crash') await handleCrashOpened({ github, context, core });
  else await handleHandFiledOpened({ github, context, core, form });
  return form;
}

module.exports = {
  FIELD_LABELS,
  FORMS,
  detectForm,
  handleIssueOpened,
  cleanValue,
  parseIssueForm,
  parseKeyValues,
  parseSignature,
  signatureFromTitle,
  issueSignature,
  parseVersion,
  compareVersions,
  versionOf,
  gpuVendor,
  rendererName,
  hardwareFacts,
  emptySummary,
  addReport,
  readSummary,
  renderSummary,
  writeSummary,
  dominantLabels,
  reportComment,
  fixedInVersion,
  titleKeywords,
  handleCrashOpened,
  handleHandFiledOpened,
};
