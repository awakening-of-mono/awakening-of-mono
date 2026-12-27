// The Progress page (progress.md): every ported function's life replayed from git, from
// assets/data/function_history.json.
(function () {
  "use strict";
  const script = document.currentScript;
  const DATA_URL = new URL("../data/function_history.json", script ? script.src : location.href.replace(/[^/]*$/, "assets/javascripts/"));
  const MS = [[0.831, "2d345083e", "First commit", "First commit"],
    [6.381, "73b4a05a1", "First game geometry on screen", "First geometry"],
    [25.908, "cff169bdf", "First pixels from the boot path", "First pixels"],
    [50.064, "1aade483a", "Opening cutscene plays to its end", "Opening plays"],
    [99.581, "36e055e11", "Title menu interactive", "Title menu"],
    [156.142, "6d0d2b4ce", "First colossus fight on main (Valus)", "Valus fight"],
    [166.613, "d7cd731b4", "Tag preview-final", "preview-final"],
    [166.626, "f30559f70", "Retail PAL is the only target", "Retail only"],
    [172.832, "22842de6b", "Last unported rows resolved", "Unported: 0"],
    [173.624, "18814c43d", "Tag v0.1.0: main on retail", "v0.1.0"],
    [178.654, "36da0ffc1", "Split-screen co-op first draws", "Split screen"],
    [187.306, "4a5bbc14e", "Mod support: Lua runtime", "Lua mods"],
    [190.133, "6a9989ded", "High refresh: units 1-8 landed", "High refresh"],
    [194.836, "ac5575bf7", "First Linux boot", "Linux"],
    [195.888, "0a650d191", "Photo mode step 1", "Photo mode"],
    [199.631, "382da023e", "Android APK renders the opening", "Android"]];
  const NS = "http://www.w3.org/2000/svg", $ = (id) => document.getElementById("pg-" + id);
  const nf = new Intl.NumberFormat("en-GB"), cf = new Intl.NumberFormat("en-US", { notation: "compact", maximumFractionDigits: 1 });
  const df = new Intl.DateTimeFormat("en-GB", { day: "numeric", month: "short", year: "numeric", timeZone: "UTC" });
  const mf = new Intl.DateTimeFormat("en-GB", { month: "short", timeZone: "UTC" });
  const reduce = matchMedia("(prefers-reduced-motion: reduce)");
  const DOT = ["--pg-s1", "--pg-s3", "--pg-s2", "--pg-mute", "--pg-mute", "--pg-mute", "--pg-mute", "--pg-s4"]; // by area: Porting, Retail, Re-struct, other..., Mods & Features
  let D = null, N = 1, DAY0 = 0, cur = 1, playing = false, raf = 0, timer = 0, startWall = 0, startT = 0, lastW = 0, dragging = false;
  let calc = null, geo = null, marks = [], pick = -1;
  let data = null, live = null; // the history's fetch, kept for the next visit; the page mounted now: its #pg and how to let it go
  const el = (tag, attrs, parent, text) => {
    const e = document.createElementNS(NS, tag);
    for (const k in attrs) e.setAttribute(k, attrs[k]);
    if (text != null) e.textContent = text;
    parent.append(e); return e;
  };
  const widthOf = (svg) => svg.getBoundingClientRect().width;
  const dateOf = (t) => new Date(DAY0 + Math.floor(t) * 864e5);
  const scale = (max, n) => {
    if (max <= 0) return [1, 1];
    const raw = max / n, p = 10 ** Math.floor(Math.log10(raw)), step = [1, 2, 2.5, 3, 4, 5, 6, 8, 10].find((m) => m * p >= raw) * p;
    return [Math.ceil(max / step - 1e-9) * step, step];
  };
  const toggles = () => [...document.querySelectorAll("#pg-kinds input")].map((i) => i.checked);

  function compute() {
    const on = toggles();
    const first = new Int32Array(N), fin = new Int32Array(N), per = [], weekB = new Int32Array(N / 7 + 1 | 0), weekR = new Int32Array(N / 7 + 1 | 0);
    let total = 0, after = 0, refac = 0;
    D.fns.forEach((f, idx) => {
      const ev = f[3], d0 = ev[0] >> 8;
      let last = d0, n = 0;
      for (let k = 1; k < ev.length; k++) {
        const e = ev[k], day = Math.min(N - 1, e >> 8);
        if (counts(e, on)) { n++; last = Math.max(last, day); weekB[day / 7 | 0]++; } else { refac++; weekR[day / 7 | 0]++; }
      }
      first[Math.min(N - 1, d0)]++; fin[Math.min(N - 1, last)]++;
      total += n; if (last + 0.5 > D.switch) after++;
      per.push([n, idx, last]);
    });
    for (let d = 1; d < N; d++) { first[d] += first[d - 1]; fin[d] += fin[d - 1]; }
    const sorted = per.map((p) => p[0]).sort((a, b) => a - b);
    return { first, fin, per, total, after, refac, weekB, weekR, median: sorted[sorted.length >> 1] || 0 };
  }
  // an event counts as behavioural: its area is on, a refactor only when its kind is on, a bulk sweep only when on
  function counts(e, on) {
    const kind = e & 15, area = (e >> 5) & 7, bulk = (e >> 4) & 1, A = D.areas.length;
    return on[area] && (kind === 1 || (kind >= 2 && on[A + kind - 2])) && (!bulk || on[A + 5]);
  }

  function headline() {
    const F = D.fns.length, avg = calc.total / F;
    $("title").textContent = `${nf.format(F)} ported functions changed behaviour ${avg.toFixed(1)} times on average; ${nf.format(F - calc.after)} have been working since before the retail switch`;
    const figs = [["Functions in src", nf.format(F)], ["Behavioural changes", nf.format(calc.total)], ["Average per function", avg.toFixed(1)],
      ["Median", nf.format(calc.median)], ["Working since before 20 Oct", nf.format(F - calc.after)], ["Refactor changes", nf.format(calc.refac)]];
    $("figs").textContent = "";
    for (const [k, v] of figs) { const d = document.createElement("div"), dt = document.createElement("dt"), dd = document.createElement("dd"); dt.textContent = k; dd.textContent = v; d.append(dt, dd); $("figs").append(d); }
    const top = [...calc.per].sort((a, b) => b[0] - a[0] || a[1] - b[1]).slice(0, 15);
    $("top").textContent = "";
    for (const [n, idx] of top) {
      const tr = document.createElement("tr"), f = D.fns[idx], go = () => { $("q").value = f[0]; search(); choose(idx, true); };
      [f[0], D.modules[f[1]], nf.format(n)].forEach((t, k) => { const td = document.createElement("td"); td.textContent = t; if (k === 2) td.className = "pg-n"; tr.append(td); });
      tr.style.cursor = "pointer"; tr.tabIndex = 0;
      tr.addEventListener("click", go);
      tr.addEventListener("keydown", (e) => { if (e.key === "Enter" || e.key === " ") { e.preventDefault(); go(); } });
      $("top").append(tr);
    }
  }

  function drawMain() {
    const svg = $("main"), w = widthOf(svg), narrow = w < 560, L = 50, R = 12, T = 40;
    const ph = Math.round(Math.max(220, Math.min(400, w * 0.42))), axisY = T + ph, lanes = narrow ? 3 : w < 900 ? 4 : 5;
    const h = axisY + 40 + (lanes - 1) * 18 + 8, PW = w - L - R, X = (t) => L + (t / N) * PW;
    const [top, step] = scale(calc.first[N - 1], 4), Y = (v) => T + ph - (v / top) * ph;
    geo = { X, L, PW, T, axisY, Y };
    svg.textContent = ""; svg.setAttribute("viewBox", `0 0 ${w} ${h}`); svg.setAttribute("height", h);
    const sw = X(D.switch), pd = Math.round(D.switch), rd = Math.round(N - D.switch);
    el("rect", { class: "era", x: sw, y: T, width: X(N) - sw, height: ph }, svg);
    el("rect", { class: "strip p", x: L, y: 4, width: sw - L, height: 22 }, svg);
    el("rect", { class: "strip r", x: sw, y: 4, width: X(N) - sw, height: 22 }, svg);
    el("text", { class: "eralb", x: sw - 8, y: 20, "text-anchor": "end" }, svg, narrow ? `Preview · ${pd} days` : `Preview build · ${pd} days`);
    el("text", { class: "eralb", x: sw + 8, y: 20 }, svg, X(N) - sw > 140 ? `Retail PAL · ${rd} days` : X(N) - sw > 100 ? `Retail · ${rd} days` : "Retail");
    for (let t = 0; t <= top + 1e-9; t += step) {
      const y = Y(t).toFixed(1);
      el("line", { class: t ? "gl" : "ax", x1: L, x2: w - R, y1: y, y2: y }, svg);
      el("text", { class: "tk", x: L - 8, y, dy: "0.32em", "text-anchor": "end" }, svg, cf.format(t));
    }
    const g = el("g", { "clip-path": "url(#pg-rv)" }, svg);
    const path = (arr) => { let d = ""; for (let i = 0; i < N; i++) d += (i ? "H" : "M") + X(i).toFixed(1) + (i ? "V" : " ") + Y(arr[i]).toFixed(1); return d + "H" + X(N).toFixed(1); };
    el("path", { d: path(calc.first) + `V${Y(0)}H${X(0)}Z`, style: "fill:var(--pg-s1);fill-opacity:.16" }, g);
    el("path", { d: path(calc.fin) + `V${Y(0)}H${X(0)}Z`, style: "fill:var(--pg-s3);fill-opacity:.22" }, g);
    el("path", { class: "ln", d: path(calc.first), style: "stroke:var(--pg-s1)" }, g);
    el("path", { class: "ln", d: path(calc.fin), style: "stroke:var(--pg-s3)" }, g);
    el("rect", { x: 0, y: 0, width: w, height: axisY + 1, id: "pg-rvr" }, el("clipPath", { id: "pg-rv" }, svg));
    el("line", { class: "swl", x1: sw, x2: sw, y1: 4, y2: axisY }, svg);
    const d0 = dateOf(0);
    for (let m = 1; ; m++) {
      const md = Date.UTC(d0.getUTCFullYear(), d0.getUTCMonth() + m, 1), t = (md - DAY0) / 864e5;
      if (t > N) break;
      if (narrow && m % 2) continue;
      el("line", { class: "ax", x1: X(t), x2: X(t), y1: axisY, y2: axisY + 4 }, svg);
      el("text", { class: "tk", x: X(t), y: axisY + 17, "text-anchor": "middle" }, svg, mf.format(new Date(md)));
    }
    placeMilestones(svg, narrow, lanes, axisY, w - R);
    el("line", { class: "cur", id: "pg-cl", y1: T, y2: axisY }, svg);
    scrubAlign();
  }

  function placeMilestones(svg, narrow, lanes, axisY, right) {
    const meas = document.createElement("canvas").getContext("2d"); meas.font = "13px 'Libertinus Sans', sans-serif";
    const occ = Array.from({ length: lanes }, () => []), back = el("g", {}, svg), front = el("g", {}, svg);
    marks = MS.map((m, i) => {
      const x = geo.X(m[0]), els = [];
      const mk = (tag, attrs, parent, cls = "m") => { const e = el(tag, attrs, parent); e.setAttribute("class", cls); els.push(e); return e; };
      el("title", {}, mk("path", { d: `M${x.toFixed(1)} ${axisY - 1}l-4 -7h8z` }, back), `${m[2]} (${m[1]})`);
      if (!(narrow && i % 2)) {
        const tw = meas.measureText(m[3]).width;
        const opts = [[x, x + 4 + tw, false], [x - 4 - tw, x, true]].filter(([a, b]) => a >= 0 && b <= right);
        place: for (let j = 0; j < lanes; j++) for (const [a, b, end] of opts) {
          if (occ[j].some(([p, q]) => a < q + 8 && b > p - 8)) continue;
          occ[j].push([a, b]);
          const y = axisY + 40 + j * 18; // a label masks the leaders that pass behind it
          mk("line", { x1: x, x2: x, y1: axisY + 1, y2: y + 3 }, back);
          mk("rect", { x: a - 2, y: y - 12, width: b - a + 4, height: 16 }, front, "lb");
          mk("text", { x: end ? x - 4 : x + 4, y, "text-anchor": end ? "end" : "start" }, front).textContent = m[3];
          break place;
        }
      }
      els.forEach((e) => e.addEventListener("click", () => { stop(); cur = m[0]; render(); }));
      return els;
    });
  }

  function drawBand() { // refactor work as its own layer: changes per week under the main chart
    const svg = $("band"), w = widthOf(svg), h = 96, T = 8, ph = 70, { X, L, PW } = geo;
    const weeks = calc.weekB.length, [top, step] = scale(Math.max(...Array.from(calc.weekB, (b, i) => b + calc.weekR[i])), 2);
    svg.textContent = ""; svg.setAttribute("viewBox", `0 0 ${w} ${h}`); svg.setAttribute("height", h);
    const Y = (v) => T + ph - (v / top) * ph, sw = X(D.switch);
    el("rect", { class: "era", x: sw, y: T, width: X(N) - sw, height: ph }, svg);
    for (let t = 0; t <= top + 1e-9; t += step) {
      el("line", { class: t ? "gl" : "ax", x1: L, x2: L + PW, y1: Y(t), y2: Y(t) }, svg);
      el("text", { class: "tk", x: L - 8, y: Y(t), dy: "0.32em", "text-anchor": "end" }, svg, cf.format(t));
    }
    el("line", { class: "swl", x1: sw, x2: sw, y1: T, y2: T + ph }, svg);
    const g = el("g", { "clip-path": "url(#pg-rvb)" }, svg), bw = Math.max(1, Math.min(24, X(7) - X(0) - 2));
    for (let i = 0; i < weeks; i++) {
      const x = X(i * 7) + (X(7) - X(0) - bw) / 2, b = calc.weekB[i], r = calc.weekR[i];
      if (b) el("rect", { x, y: Y(b), width: bw, height: Y(0) - Y(b), style: "fill:var(--pg-s3)" }, g);
      if (r) el("rect", { x, y: Y(b + r), width: bw, height: Math.max(0.5, Y(b) - Y(b + r) - 1), style: "fill:var(--pg-s2)" }, g);
    }
    el("rect", { x: 0, y: 0, width: w, height: h, id: "pg-rvbr" }, el("clipPath", { id: "pg-rvb" }, svg));
    el("line", { class: "cur", id: "pg-clb", y1: T, y2: T + ph }, svg);
    el("text", { class: "tk", x: L + 4, y: T + 12 }, svg, "changes per week");
  }

  function drawHist() {
    const svg = $("hist"), w = widthOf(svg), L = 44, R = 8, T = 10, ph = 170, h = T + ph + 30;
    const B = 16, bins = new Array(B + 1).fill(0); // 0..15 changes, then 16 and more
    calc.per.forEach(([n]) => bins[Math.min(B, n)]++);
    const [top, step] = scale(Math.max(...bins), 2), PW = w - L - R, bw = PW / (B + 1);
    svg.textContent = ""; svg.setAttribute("viewBox", `0 0 ${w} ${h}`); svg.setAttribute("height", h);
    const Y = (v) => T + ph - (v / top) * ph;
    for (let t = 0; t <= top + 1e-9; t += step) {
      el("line", { class: t ? "gl" : "ax", x1: L, x2: w - R, y1: Y(t), y2: Y(t) }, svg);
      el("text", { class: "tk", x: L - 8, y: Y(t), dy: "0.32em", "text-anchor": "end" }, svg, cf.format(t));
    }
    bins.forEach((n, k) => {
      const x = L + k * bw + Math.max(1, (bw - Math.min(24, bw - 2)) / 2), bwid = Math.min(24, bw - 2);
      const r = el("rect", { class: k ? "bar" : "bar z", x, y: Y(n), width: bwid, height: Math.max(0, Y(0) - Y(n)) }, svg);
      el("title", {}, r, `${k === B ? B + " or more" : k} behavioural changes: ${nf.format(n)} functions`);
      if (k % (w < 500 ? 3 : 2) === 0 || k === B) el("text", { class: "tk", x: x + bwid / 2, y: T + ph + 16, "text-anchor": "middle" }, svg, k === B ? `${B}+` : String(k));
    });
    el("text", { class: "tk", x: w - R, y: h - 1, "text-anchor": "end" }, svg, "behavioural changes per function");
  }

  function drawOne() {
    const svg = $("one"), w = widthOf(svg), L = 50, R = 12, h = 64, PW = w - L - R, X = (t) => L + (t / N) * PW;
    svg.textContent = ""; svg.setAttribute("viewBox", `0 0 ${w} ${h}`); svg.setAttribute("height", h);
    el("rect", { class: "era", x: X(D.switch), y: 6, width: X(N) - X(D.switch), height: 34 }, svg);
    el("line", { class: "swl", x1: X(D.switch), x2: X(D.switch), y1: 6, y2: 40 }, svg);
    el("line", { class: "ax", x1: L, x2: w - R, y1: 40, y2: 40 }, svg);
    const d0 = dateOf(0);
    for (let m = 1; ; m++) {
      const md = Date.UTC(d0.getUTCFullYear(), d0.getUTCMonth() + m, 1), t = (md - DAY0) / 864e5;
      if (t > N) break;
      if (w < 560 && m % 2) continue;
      el("text", { class: "tk", x: X(t), y: 58, "text-anchor": "middle" }, svg, mf.format(new Date(md)));
    }
    if (pick < 0) { $("fx").textContent = ""; return; }
    const f = D.fns[pick], on = toggles();
    let n = 0, r = 0;
    f[3].forEach((e, k) => { // behavioural dots filled, refactor dots hollow
      const kind = e & 15, area = (e >> 5) & 7, beh = k === 0 || counts(e, on), col = `var(${DOT[area]})`;
      if (k > 0) beh ? n++ : r++;
      const c = el("circle", { cx: X((e >> 8) + 0.5), cy: 23, r: k === 0 ? 6 : 4.5, style: beh ? `fill:${col};stroke:var(--pg-bg)` : `fill:var(--pg-bg);stroke:${col}`,
        "stroke-width": beh ? 2 : 1.75 }, svg);
      el("title", {}, c, `${df.format(dateOf(e >> 8))}: ${D.kinds[kind]}, ${D.areas[area]}${(e >> 4) & 1 ? ", bulk sweep" : ""}`);
    });
    const last = calc.per[pick][2];
    $("fx").textContent = `${f[0]} (${D.modules[f[1]]}, ${D.statuses[f[2]]}): first ported ${df.format(dateOf(f[3][0] >> 8))}, ${nf.format(n)} behavioural and ${nf.format(r)} refactor changes, working since ${df.format(dateOf(last))}.`;
  }

  function search() {
    const q = $("q").value.trim().toLowerCase();
    $("hits").textContent = "";
    if (q.length < 2) return;
    const res = [];
    for (let i = 0; i < D.fns.length && res.length < 12; i++) if (D.fns[i][0].toLowerCase().includes(q)) res.push(i);
    for (const i of res) {
      const li = document.createElement("li"), b = document.createElement("button");
      b.type = "button"; b.textContent = D.fns[i][0]; b.setAttribute("aria-pressed", String(i === pick));
      b.addEventListener("click", () => choose(i)); li.append(b); $("hits").append(li);
    }
  }
  function choose(i, reveal) {
    pick = i;
    [...$("hits").querySelectorAll("button")].forEach((b) => b.setAttribute("aria-pressed", String(b.textContent === D.fns[i][0])));
    drawOne();
    if (reveal) $("one").scrollIntoView({ block: "nearest", behavior: reduce.matches ? "auto" : "smooth" });
  }

  function render() {
    if (!geo) return;
    const i = Math.min(N - 1, Math.max(0, Math.floor(cur))), x = geo.X(cur), date = df.format(dateOf(i));
    $("rvr").setAttribute("width", Math.max(0, x)); $("cl").setAttribute("x1", x); $("cl").setAttribute("x2", x);
    $("rvbr").setAttribute("width", Math.max(0, x)); $("clb").setAttribute("x1", x); $("clb").setAttribute("x2", x);
    $("when").textContent = date + (cur < D.switch ? " · Preview build" : " · Retail build");
    $("cf").textContent = nf.format(calc.fin[i]); $("cp").textContent = nf.format(calc.first[i]);
    marks.forEach((els, k) => els.forEach((e) => e.classList.toggle("past", MS[k][0] <= cur)));
    const ms = MS.filter((m) => m[0] <= cur).pop();
    $("ms").textContent = ms ? `${ms[2]}, ${df.format(dateOf(ms[0]))} (${ms[1]})` : "";
    const sc = $("scrub"); sc.value = String(cur); sc.style.setProperty("--p", ((cur / N) * 100).toFixed(2) + "%");
    sc.setAttribute("aria-valuetext", `${date}: ${nf.format(calc.first[i])} ported, ${nf.format(calc.fin[i])} working`);
  }
  function scrubAlign() { const sc = $("scrub"); sc.max = String(N); sc.style.marginLeft = geo.L - 10 + "px"; sc.style.width = geo.PW + 20 + "px"; }
  function drawAll() { drawMain(); drawBand(); drawHist(); drawOne(); render(); }
  function setPlaying(on) {
    playing = on; $("play").setAttribute("aria-pressed", String(on)); $("pl").textContent = on ? "Pause" : "Play";
    $("pi").setAttribute("d", on ? "M6 5h4v14H6zM14 5h4v14h-4z" : "M8 5v14l11-7z");
  }
  function stop() { cancelAnimationFrame(raf); clearInterval(timer); setPlaying(false); }
  function tick(now) { cur = Math.min(N, startT + (Math.max(0, now - startWall) / 20000) * N); render(); if (cur >= N) stop(); else raf = requestAnimationFrame(tick); }

  function init(me) {
    N = Math.max(...D.fns.map((f) => Math.max(...f[3]) >> 8)) + 1; cur = N;
    playing = false; raf = timer = lastW = 0; dragging = false; calc = geo = null; marks = []; pick = -1;
    DAY0 = Date.UTC(...D.day0.split("-").map((v, i) => +v - (i === 1 ? 1 : 0)));
    D.areas.map((a) => a + " commits").concat(["Identifier renames", "Cast to field, retype", "Mod hook lines", "Address literals to names",
      "Cast spellings, qualifiers, declarations",
      `Changes in bulk sweeps (${D.bulk}+ functions in one commit)`]).forEach((a, k) => {
      const lab = document.createElement("label"), cb = document.createElement("input");
      lab.className = "pg-tg"; cb.type = "checkbox"; cb.checked = k < D.areas.length || k === D.areas.length + 5;
      lab.append(cb, document.createTextNode(a)); $("kinds").append(lab);
      cb.addEventListener("change", () => { calc = compute(); headline(); drawAll(); });
    });
    [["Porting", "--pg-s1"], ["Retail", "--pg-s3"], ["Re-struct", "--pg-s2"], ["Mods & Features", "--pg-s4"], ["Other areas", "--pg-mute"], ["hollow: a refactor", ""]].forEach(([n, c]) => {
      const li = document.createElement("li"), d = document.createElement("span"); d.className = "pg-dot";
      if (c) d.style.background = `var(${c})`; else d.style.border = "1.75px solid var(--pg-dim)";
      li.append(d, document.createTextNode(n)); $("arealg").append(li);
    });
    calc = compute(); headline(); drawAll();
    $("play").addEventListener("click", () => {
      if (playing) return stop();
      if (cur >= N) cur = 0;
      setPlaying(true);
      if (reduce.matches) timer = setInterval(() => { const nx = MS.find((m) => m[0] > cur); cur = nx ? nx[0] : N; render(); if (!nx) stop(); }, 1500);
      else { startWall = performance.now(); startT = cur; raf = requestAnimationFrame(tick); }
    });
    $("scrub").addEventListener("input", (e) => { stop(); cur = Number(e.target.value); render(); });
    const svg = $("main"), at = (e) => { const b = svg.getBoundingClientRect(), px = ((e.clientX - b.left) / b.width) * svg.viewBox.baseVal.width; cur = Math.max(0, Math.min(N, ((px - geo.L) / geo.PW) * N)); render(); };
    svg.addEventListener("pointerdown", (e) => { stop(); dragging = true; at(e); });
    svg.addEventListener("pointermove", (e) => { if (dragging || (e.pointerType === "mouse" && !playing)) at(e); });
    svg.addEventListener("pointercancel", () => { dragging = false; });
    const up = () => { dragging = false; };
    addEventListener("pointerup", up);
    $("q").addEventListener("input", search);
    // the redraw changes the page's height, so it waits a frame: inside the observer it would loop
    let pend = 0;
    lastW = widthOf($("main"));
    const ro = new ResizeObserver(() => {
      if (!pend) pend = requestAnimationFrame(() => { pend = 0; const w = widthOf($("main")); if (w !== lastW) { lastW = w; drawAll(); } });
    });
    ro.observe(me.root);
    if (document.fonts) document.fonts.ready.then(() => { if (live === me) drawAll(); });
    me.off = () => { cancelAnimationFrame(raf); clearInterval(timer); cancelAnimationFrame(pend); ro.disconnect(); removeEventListener("pointerup", up); };
  }

  // Material's document$ fires on the first load and after each instant page change: the chart starts when its page
  // arrives and lets go of its timers and observers when the page is swapped out.
  function start(root) {
    const me = live = { root, off: () => {} };
    if (!data) data = fetch(DATA_URL).then((r) => { if (!r.ok) throw new Error(r.status); return r.json(); });
    data.then((d) => { if (live === me) { D = d; init(me); } }, () => {
      data = null;
      if (live === me) $("lede").textContent = "The function history did not load." +
        (location.protocol === "file:" ? " It loads only when the site is served (mkdocs serve), not from a folder on disk." : "");
    });
  }
  document$.subscribe(() => {
    const root = document.getElementById("pg");
    if (live && live.root === root) return;
    if (live) { live.off(); live = null; }
    if (root) start(root);
  });
})();
