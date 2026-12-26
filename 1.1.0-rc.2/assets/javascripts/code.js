// The landing page's code panel (awakening-of-mono-site, CodePanel.tsx): a bar over every code block
// of more than one line or with a title, its colour picker, and Lua names coloured by the landing's rules
// (lua.ts). The saved choice is applied before paint by overrides/main.html.
(function () {
  var PALETTE_KEY = "aom-code-palette";
  var THEME_KEY = "aom-code-theme";
  var PALETTES = [
    ["lavender", "Lavender and moss"],
    ["forbidden", "Forbidden Lands"],
    ["two", "Two players"],
    ["ember", "Ember"],
    ["quiet", "Quiet"]
  ];
  var LANGUAGES = {
    lua: "Lua", json: "JSON", python: "Python", ini: "INI", text: "Text", c: "C", cpp: "C++",
    sh: "Shell", bash: "Shell", shell: "Shell", console: "Shell", powershell: "PowerShell", yaml: "YAML"
  };
  var root = document.documentElement;

  function keep(key, value) {
    try {
      localStorage.setItem(key, value);
    } catch (e) {}
  }

  function palette() {
    return root.getAttribute("data-aom-code-palette") || "lavender";
  }

  function theme() {
    var saved = root.getAttribute("data-aom-code-theme");
    if (saved) return saved;
    return document.body.getAttribute("data-md-color-scheme") === "default" ? "light" : "dark";
  }

  function sync() {
    var p = palette(), light = String(theme() === "light");
    document.querySelectorAll(".aom-code-sw").forEach(function (b) {
      b.setAttribute("aria-pressed", String(b.getAttribute("data-palette") === p));
    });
    document.querySelectorAll(".aom-code-light").forEach(function (b) {
      b.setAttribute("aria-pressed", light);
    });
  }

  function template() {
    var bar = document.createElement("div");
    bar.className = "aom-code-bar";
    var html = '<span class="aom-code-title"></span><div class="aom-code-looks">';
    PALETTES.forEach(function (p) {
      html += '<button type="button" class="aom-code-sw" data-palette="' + p[0] + '" aria-pressed="false"' +
        ' aria-label="Code colours: ' + p[1] + '"><i></i></button>';
    });
    html += '<button type="button" class="aom-code-light" aria-pressed="false" aria-label="Light background">' +
      '<svg viewBox="0 0 20 20" width="18" height="18" aria-hidden="true" focusable="false">' +
      '<circle cx="10" cy="10" r="3.6"></circle><path d="M10 1.8v2.4M10 15.8v2.4M1.8 10h2.4M15.8 10h2.4M4.2 4.2l1.7 ' +
      '1.7M14.1 14.1l1.7 1.7M4.2 15.8l1.7-1.7M14.1 5.9l1.7-1.7"></path></svg></button></div>';
    bar.innerHTML = html;
    return bar;
  }

  // Pygments splits mod.on_tick into name, ".", name; the landing paints a dotted name, and a name called with
  // ( or {, as one function, and any other name as text.
  function isName(node) {
    return node && node.nodeType === 1 && /^(n|nv|nf|nb|nx|py)$/.test(node.className);
  }
  function isDot(node) {
    return node && node.nodeType === 1 && node.className === "p" && node.textContent === ".";
  }
  function colourLua(code) {
    var nodes = Array.prototype.slice.call(code.childNodes);
    for (var i = 0; i < nodes.length; i++) {
      if (!isName(nodes[i])) continue;
      var chain = [nodes[i]], j = i + 1;
      while (isDot(nodes[j]) && isName(nodes[j + 1])) {
        chain.push(nodes[j], nodes[j + 1]);
        j += 2;
      }
      var k = j;
      while (k < nodes.length && /^[ \t]+$/.test(nodes[k].textContent)) k++;
      var text = chain.map(function (n) { return n.textContent; }).join("");
      if (text.indexOf(".") >= 0 || (k < nodes.length && /^[({]/.test(nodes[k].textContent))) {
        var fn = document.createElement("span");
        fn.className = "nf";
        fn.textContent = text;
        code.insertBefore(fn, chain[0]);
        chain.forEach(function (n) { code.removeChild(n); });
      } else {
        chain[0].className = "n";
      }
      i = j - 1;
    }
  }

  // Material puts its copy button in the pre when it mounts the block, which may come after this script; the
  // button copies through its data-clipboard-target wherever it sits.
  function moveCopy(pre, looks) {
    function move() {
      var nav = pre.querySelector(":scope > .md-code__nav");
      var copy = nav && nav.querySelector('[data-md-type="copy"]');
      if (!copy) return false;
      copy.setAttribute("aria-label", copy.getAttribute("title"));
      looks.appendChild(copy);
      if (!nav.children.length) nav.remove();
      return true;
    }
    if (move()) return;
    var watch = new MutationObserver(function () {
      if (move()) watch.disconnect();
    });
    watch.observe(pre, { childList: true });
  }

  // Run now, before the first paint, and again on each page Material's instant navigation swaps in (document$
  // replays the first load too, so a block is marked once done).
  var bar = template();
  function decorate() {
    document.querySelectorAll(".md-typeset div.highlight:not([data-aom-code])").forEach(function (block) {
      block.setAttribute("data-aom-code", "");
      var code = block.querySelector("pre > code");
      if (!code) return;
      var lang = (/(?:^|\s)language-(\S+)/.exec(block.className) || [])[1] || "";
      if (lang === "lua") colourLua(code);
      var file = block.querySelector(".filename");
      if (!file && code.textContent.replace(/\n$/, "").indexOf("\n") < 0) return;
      var el = bar.cloneNode(true);
      el.firstChild.textContent = file ? file.textContent : LANGUAGES[lang] || lang;
      if (file) file.replaceWith(el);
      else block.insertBefore(el, block.firstChild);
      moveCopy(code.parentNode, el.lastChild);
    });
    sync();
  }
  decorate();
  document$.subscribe(decorate);

  document.addEventListener("click", function (e) {
    var b = e.target.closest && e.target.closest(".aom-code-sw, .aom-code-light");
    if (!b) return;
    if (b.classList.contains("aom-code-sw")) {
      root.setAttribute("data-aom-code-palette", b.getAttribute("data-palette"));
      keep(PALETTE_KEY, b.getAttribute("data-palette"));
    } else {
      var next = theme() === "light" ? "dark" : "light";
      root.setAttribute("data-aom-code-theme", next);
      keep(THEME_KEY, next);
    }
    sync();
  });
  new MutationObserver(sync).observe(document.body, { attributes: true, attributeFilter: ["data-md-color-scheme"] });
})();
