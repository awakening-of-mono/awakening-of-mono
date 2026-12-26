// The larger view of every content picture (contributing/docs.md, "Pictures"): a button on the picture opens it in a
// dialog as large as the window and the picture's own pixels allow. The panels of one figure form a group: previous and
// next, the arrow keys or a swipe change the picture in its place, so that two can be compared by flipping.
// The buttons are made here, so without JavaScript there are none.
(function () {
  if (!window.HTMLDialogElement) return;
  var open = null;

  // The page's one-key shortcuts (search, next, previous) rest while the dialog is open.
  function hush(e) {
    if (e.key.length === 1 && e.key !== " ") e.stopPropagation();
  }

  function make(tag, name, parent) {
    var e = document.createElement(tag);
    e.className = name;
    if (parent) parent.appendChild(e);
    return e;
  }

  function button(name, label, parent) {
    var b = make("button", "aom-zoom__button " + name, parent);
    b.type = "button";
    b.title = label;
    b.setAttribute("aria-label", label);
    return b;
  }

  // A copy of a panel's title or sentence, without anchors, which must stay unique in the page.
  function words(from, name, parent) {
    var e = make("div", name, parent);
    if (from) e.innerHTML = from.innerHTML;
    e.querySelectorAll("[id]").forEach(function (x) { x.removeAttribute("id"); });
    return e;
  }

  // The drawings that belong to a picture: those after it, up to the next picture.
  function drawings(picture) {
    var found = [];
    for (var e = picture.nextElementSibling; e && e.tagName !== "IMG"; e = e.nextElementSibling) {
      if (e.tagName === "svg") found.push(e);
    }
    return found;
  }

  function show(items, start) {
    var figure = items[start].figure, group = items.length > 1, now = start, ready = [];
    var dialog = make("dialog", "aom-zoomed md-typeset" + (group ? " aom-zoomed--group" : ""), document.body);
    dialog.setAttribute("aria-label", "Larger picture");
    var bar = make("div", "aom-zoomed__bar", dialog), previous, next, titles, notes;
    if (group) {
      var nav = make("div", "aom-zoomed__nav", bar);
      previous = button("aom-zoom__previous", "Previous picture", nav);
      titles = make("div", "aom-zoomed__titles", nav);
      titles.setAttribute("aria-live", "polite");
      titles.setAttribute("aria-atomic", "true");
      next = button("aom-zoom__next", "Next picture", nav);
      previous.addEventListener("click", function () { go(now - 1); });
      next.addEventListener("click", function () { go(now + 1); });
    }
    button("aom-zoom__close", "Close", bar).addEventListener("click", end);
    var stage = make("div", "aom-zoomed__stage", dialog);
    var labelled = figure && figure.matches(".aom-shot");
    var view = make("div", labelled ? figure.className : "aom-panels", stage);
    if (figure) view.style.cssText = figure.style.cssText;
    view.classList.add("aom-zoomed__view");
    var sheets = make("div", "aom-zoomed__sheets", view);
    var list = labelled && figure.querySelector("ul");
    if (list) view.appendChild(list.cloneNode(true));

    // All titles and sentences stand in one place, so the longest sets the size and the picture never moves.
    if (group) {
      items.forEach(function (item) {
        item.title = make("div", "aom-zoomed__title", titles);
        var title = words(item.panel.firstElementChild, "", item.title);
        title.querySelectorAll("a").forEach(function (a) { a.replaceWith.apply(a, a.childNodes); });
        if (item.panel.parentNode.tagName === "OL") title.prepend(item.number + ". ");
        var text = item.number + " of " + items[items.length - 1].number;
        if (item.of > 1) text += ", picture " + item.part + " of " + item.of;
        make("div", "aom-zoomed__count", item.title).textContent = text;
      });
      if (items.some(function (item) { return item.note; })) {
        notes = make("div", "aom-zoomed__notes", dialog);
        items.forEach(function (item) { item.text = words(item.note, "aom-zoomed__note", notes); });
      }
    }

    // One pixel of the file is at most one of the page, or one and a half of a fine screen's: more would look blurred.
    function limit(pixels) {
      var fine = window.devicePixelRatio || 1;
      var width = pixels * Math.max(1, Math.min(fine, 1.5)) / fine;
      view.style.setProperty("--limit", Math.max(width, items[start].width) + "px");
    }

    // data-zoom, on the picture or around it, is the width of a sharper file: x-large.webp beside x.webp. All pictures of
    // a figure have the same, so the size is right before the file is there.
    var sharper = items[start].picture.closest("[data-zoom]");

    function sheet(i) {
      if (ready[i]) return ready[i];
      var item = items[i], e = ready[i] = make("div", "aom-zoomed__sheet", sheets);
      var picture = e.appendChild(item.picture.cloneNode(true));
      drawings(item.picture).forEach(function (svg) { e.appendChild(svg.cloneNode(true)); });
      if (picture.tagName !== "IMG") return e;
      picture.removeAttribute("loading");
      picture.draggable = false;
      e.loaded = picture.decode().catch(function () {}).then(function () {
        if (i === start && picture.naturalWidth) {
          if (!view.style.getPropertyValue("--ratio")) {
            view.style.setProperty("--ratio", picture.naturalWidth + " / " + picture.naturalHeight);
          }
          if (!sharper) limit(picture.naturalWidth);
        }
      });
      if (sharper) {
        var file = new Image();
        file.src = item.picture.src.replace(/\.\w+$/, "-large$&");
        file.decode().then(function () { picture.src = file.src; }).catch(function () {
          if (i === start) limit(picture.naturalWidth);
        });
      }
      return e;
    }

    function go(to) {
      if (!items[to]) return;
      now = to;
      var e = sheet(to);
      Promise.resolve(e.loaded).then(function () {
        if (now !== to) return;
        ready.forEach(function (x) { x.classList.toggle("aom-zoomed--now", x === e); });
        if (items[to - 1]) sheet(to - 1);
        if (items[to + 1]) sheet(to + 1);
        if (sheets.scrollWidth > sheets.clientWidth || sheets.scrollHeight > sheets.clientHeight) sheets.tabIndex = 0;
        // Moved about in a small window, a picture starts in its middle, a map or a drawing at its left.
        if (labelled && !view.matches(".aom-diagram") && !view.style.getPropertyValue("--map")) {
          sheets.scrollLeft = (sheets.scrollWidth - sheets.clientWidth) / 2;
        }
      });
      if (!group) return;
      items.forEach(function (item, i) {
        item.title.classList.toggle("aom-zoomed--now", i === to);
        if (notes) item.text.classList.toggle("aom-zoomed--now", i === to);
      });
      var focused = document.activeElement;
      if (notes) notes.style.visibility = items[to].note ? "" : "hidden";
      previous.disabled = to === 0;
      next.disabled = to === items.length - 1;
      if (focused === previous && previous.disabled) next.focus();
      if (focused === next && next.disabled) previous.focus();
    }

    function arrows(e) {
      if (e.altKey || e.ctrlKey || e.metaKey || e.shiftKey) return;
      if (e.key !== "ArrowLeft" && e.key !== "ArrowRight") return;
      e.preventDefault();
      go(now + (e.key === "ArrowRight" ? 1 : -1));
    }

    if (group) {
      var from = null;
      window.addEventListener("keydown", arrows);
      stage.addEventListener("touchstart", function (e) {
        var pinched = window.visualViewport && window.visualViewport.scale > 1.05;
        from = e.touches.length === 1 && !pinched ? e.touches[0] : null;
      }, { passive: true });
      stage.addEventListener("touchend", function (e) {
        if (!from) return;
        var x = e.changedTouches[0].clientX - from.clientX, y = e.changedTouches[0].clientY - from.clientY;
        from = null;
        if (Math.abs(x) < 40 || Math.abs(x) < 1.5 * Math.abs(y)) return;
        e.preventDefault();
        go(now + (x < 0 ? 1 : -1));
      });
    }
    dialog.addEventListener("click", function (e) {
      if (e.target.closest("a") || !e.target.closest(".aom-zoomed__sheet, .aom-zoomed__nav, .aom-zoomed__notes, li, button")) {
        end();
      }
    });
    // At once, not in the dialog's own close event: that one may come after the next picture has been opened.
    function end() {
      if (open !== end) return;
      open = null;
      dialog.close();
      window.removeEventListener("keydown", hush, true);
      window.removeEventListener("keydown", arrows);
      dialog.remove();
      if (items[now].opener.isConnected) items[now].opener.focus({ preventScroll: now === start });
    }
    dialog.addEventListener("cancel", function (e) { e.preventDefault(); end(); });
    dialog.addEventListener("close", end);
    window.addEventListener("keydown", hush, true);
    open = end;
    var root = document.documentElement;
    root.style.setProperty("--aom-scrollbar", window.innerWidth - root.clientWidth + "px");
    items[start].width = items[start].picture.getBoundingClientRect().width;
    if (sharper) limit(+sharper.dataset.zoom);
    dialog.showModal();
    go(start);
  }

  function add(items) {
    items.forEach(function (item, i) {
      item.opener = button("aom-zoom__open", "Enlarge the picture");
      item.picture.after(item.opener);
      item.opener.addEventListener("click", function () { show(items, i); });
    });
  }

  // document$ is Material's: it fires on the first load and after each instant page change.
  document$.subscribe(function () {
    if (open) open();
    if (document.querySelector(".aom-zoom__open")) return;
    document.querySelectorAll("figure.aom-shot").forEach(function (figure) {
      var picture = figure.querySelector("img, svg[role='img']");
      if (picture) add([{ figure: figure, picture: picture }]);
    });
    document.querySelectorAll("figure.aom-panels").forEach(function (figure) {
      var items = [];
      figure.querySelectorAll("li").forEach(function (panel, n) {
        var pictures = panel.querySelectorAll("img");
        pictures.forEach(function (picture, part) {
          items.push({ figure: figure, panel: panel, picture: picture, note: panel.children[2],
            number: n + 1, part: part + 1, of: pictures.length });
        });
      });
      add(items);
    });
    // Any other picture with a paragraph of its own; one inside running text or a link is no content picture.
    document.querySelectorAll(".md-content .md-typeset p > img:only-child").forEach(function (picture) {
      if (picture.closest("figure") || picture.parentNode.textContent.trim()) return;
      picture.parentNode.classList.add("aom-zoom__alone");
      add([{ picture: picture }]);
    });
  });
})();
