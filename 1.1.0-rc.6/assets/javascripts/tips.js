// The hover / focus tip of an element with data-tip, kept in the viewport and outside every table's clip.
(function () {
  var tip = null;
  function show(el) {
    if (!tip) {
      tip = document.createElement("div");
      tip.className = "aom-tip";
      tip.setAttribute("role", "tooltip");
      document.body.appendChild(tip);
    }
    tip.textContent = el.getAttribute("data-tip");
    var r = el.getBoundingClientRect();
    tip.style.left = "0px";
    tip.style.top = "0px";
    tip.classList.add("aom-tip--on");
    var w = tip.offsetWidth, h = tip.offsetHeight;
    var x = Math.min(Math.max(8, r.left + r.width / 2 - w / 2), window.innerWidth - w - 8);
    var y = r.top - h - 6;
    if (y < 8) y = r.bottom + 6;
    tip.style.left = x + "px";
    tip.style.top = y + "px";
  }
  function hide() {
    if (tip) tip.classList.remove("aom-tip--on");
  }
  function target(e) {
    return e.target.closest ? e.target.closest("[data-tip]") : null;
  }
  document.addEventListener("mouseover", function (e) { var t = target(e); if (t) show(t); });
  document.addEventListener("mouseout", function (e) { if (target(e)) hide(); });
  document.addEventListener("focusin", function (e) { var t = target(e); if (t) show(t); });
  document.addEventListener("focusout", hide);
  window.addEventListener("scroll", hide, true);
  // An instant page change removes the element under the tip without a mouseout.
  document$.subscribe(hide);
})();
