// A page opened from the navigation starts at its top; a link to a heading and Back keep their place.
(function () {
  var nav = performance.getEntriesByType && performance.getEntriesByType("navigation")[0];
  if (location.hash || (nav && nav.type === "back_forward")) return;
  if ("scrollRestoration" in history) history.scrollRestoration = "manual";
  window.scrollTo(0, 0);
  window.addEventListener("load", function () { window.scrollTo(0, 0); });
})();

// S, F and / open search. Material only focuses the search field, which stays hidden while the header's search
// is closed (aom.css), so the focus fails; open it first, in the capture phase, before Material's handler runs.
(function () {
  document.addEventListener("keydown", function (e) {
    if (e.ctrlKey || e.metaKey || e.altKey || e.isComposing) return;
    if (e.key !== "s" && e.key !== "f" && e.key !== "/") return;
    var t = e.target;
    if (t && (t.isContentEditable || /^(INPUT|TEXTAREA|SELECT)$/.test(t.tagName))) return;
    var toggle = document.getElementById("__search"), query = document.querySelector(".md-search__input");
    if (!toggle || !query || toggle.checked) return;
    toggle.checked = true;
    toggle.dispatchEvent(new Event("change", { bubbles: true }));
    e.preventDefault();
    query.focus();
    query.select();
    requestAnimationFrame(function () { if (document.activeElement !== query) { query.focus(); query.select(); } });
  }, true);
})();

// Back to top: shown whenever the page is scrolled down, whichever way it is moving (Material shows it only going up).
// Each instant page change brings a new button.
(function () {
  var btn = null;
  function update() { if (btn) btn.classList.toggle("aom-top--off", window.scrollY < 200); }
  function find() {
    btn = document.querySelector(".md-top");
    if (!btn) return;
    btn.setAttribute("data-tip", "Back to top");
    btn.setAttribute("aria-label", "Back to top");
    update();
  }
  window.addEventListener("scroll", update, { passive: true });
  find();
  document$.subscribe(find);
})();
