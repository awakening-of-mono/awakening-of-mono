# Progress

<div class="pg" id="pg" markdown>
<p class="pg-headline" id="pg-title">How many times each ported function was rewritten</p>
<p class="pg-lede" id="pg-lede">Every commit that reached main, replayed function by function. A function counts as ported when its body first appears under a port banner, and has been working since its last behavioural change; refactors (re-struct, renames, hook lines, address names) are polish and show in the band under the chart. Comment edits, whitespace and moves between files never count. Choose below what counts as behavioural. (The tracking database told a different story: it marked 9,180 functions ported by 26 May, then audits brought that to 7,911.)</p>
<fieldset class="pg-kinds" id="pg-kinds"><legend>Counts as behavioural</legend></fieldset>
<div class="pg-now">
<div>
<div class="pg-when" id="pg-when">-</div>
<div class="pg-count"><span id="pg-cf">0</span> <small>working / <span id="pg-cp">0</span> ported</small></div>
<p class="pg-ms" id="pg-ms"></p>
</div>
<button class="pg-btn" id="pg-play" type="button" aria-pressed="false"><svg viewBox="0 0 24 24" aria-hidden="true"><path id="pg-pi" d="M8 5v14l11-7z"/></svg><span id="pg-pl">Play</span></button>
</div>
<div class="pg-panel">
<svg class="pg-ch" id="pg-main" role="img" aria-label="Cumulative functions first ported and working since their last behavioural change"></svg>
<svg class="pg-ch" id="pg-band" role="img" aria-label="Changes per week, behavioural and refactor"></svg>
<input class="pg-scrub" id="pg-scrub" type="range" min="0" max="1" step="any" value="1" aria-label="Date">
</div>
<ul class="pg-lg"><li><span class="pg-sw pg-sw--l" style="background:var(--pg-s1)"></span>First ported</li><li><span class="pg-sw pg-sw--l" style="background:var(--pg-s3)"></span>Working since: the last behavioural change</li><li><span class="pg-sw" style="background:var(--pg-s3)"></span>Behavioural changes per week</li><li><span class="pg-sw" style="background:var(--pg-s2)"></span>Refactor changes per week</li><li><span class="pg-sw pg-sw--era"></span>Retail era</li></ul>
<dl class="pg-figs" id="pg-figs"></dl>
<div class="pg-two" markdown>
<section markdown>

## Behavioural changes per function

<div class="pg-panel"><svg class="pg-ch" id="pg-hist" role="img" aria-label="Histogram of behavioural changes per function"></svg></div>
</section>
<section markdown>

## The 15 most reworked

<div class="pg-table"><table><thead><tr><th>Function</th><th>Module</th><th class="pg-n">Behavioural</th></tr></thead><tbody id="pg-top"></tbody></table></div>
</section>
</div>

## Look up a function

<div class="pg-look"><input class="pg-q" id="pg-q" type="search" placeholder="Type a function name" aria-label="Function name" autocomplete="off"></div>
<ul class="pg-hits" id="pg-hits"></ul>
<div class="pg-panel"><svg class="pg-ch" id="pg-one" role="img" aria-label="Changes to the chosen function over time"></svg></div>
<ul class="pg-lg" id="pg-arealg"></ul>
<p class="pg-fx" id="pg-fx"></p>
<p class="pg-note">Method: every commit on main's own line is diffed against main's previous state (at a merge that pulled main into a branch, main is the second parent), so a branch lands once, when it reached main. The changed files are split at their port banners; a function's body is hashed with comments and all whitespace stripped, and a change is a new hash. Identity follows the banner's module and address, the retail upgrade lines, the tracking database's names and aliases, and equal bodies across files (moves); two banners alive at the same time are always two functions. When a banner was added to code that was already there, the first port moves back to the commit that added the body. A change is a refactor when every token region it alters, once cast spellings, namespace qualifiers and parentheses are set aside, is a field read by offset turned into a named field, a retype, a mod hook line, an address literal turned into a name, a declaration or named constant, or a rename (the old name gone from the body and the new one new to it, at two or more sites of the commit, or recorded as a rename by the tracking database's names, aliases and addresses or the un_ removal list); a swap to another callee or data cell, and everything else, retail upgrades included, is behavioural. In a hand check of 40 random changes of each class, 1 refactor was really behavioural and 8 behavioural changes were refactors the rules miss, so working-since dates run late, not early. The commit's subject never decides; each change only takes the area of its commit. Data: <code>tools/extract_function_history.py</code>.</p>
</div>
