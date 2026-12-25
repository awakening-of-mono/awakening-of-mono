// A filter box above each long table (`<div class="aom-filter" markdown>` in the generated pages): rows whose text
// does not contain what is typed are hidden; a function's description (its hover tip) counts. Case is ignored.
// document$ is Material's: it fires on the first load and after each instant page change.
document$.subscribe(function () {
  document.querySelectorAll(".aom-filter").forEach(function (box) {
    var table = box.querySelector("table");
    if (!table) return;
    var rows = Array.prototype.slice.call(table.tBodies[0].rows);
    var text = rows.map(function (r) {
      var notes = Array.prototype.map.call(r.querySelectorAll(".aom-noted"), function (n) {
        return n.getAttribute("data-tip");
      });
      return (r.textContent + " " + notes.join(" ")).toLowerCase();
    });
    var input = document.createElement("input");
    input.type = "search";
    input.className = "aom-filter__input";
    input.placeholder = "Filter " + rows.length + " rows";
    input.setAttribute("aria-label", "Filter the table");
    var count = document.createElement("p");
    count.className = "aom-filter__count";
    box.insertBefore(count, box.firstChild);
    box.insertBefore(input, count);
    input.addEventListener("input", function () {
      var q = input.value.trim().toLowerCase();
      var shown = 0;
      for (var i = 0; i < rows.length; i++) {
        var on = !q || text[i].indexOf(q) >= 0;
        rows[i].hidden = !on;
        if (on) shown++;
      }
      count.textContent = q ? shown + " of " + rows.length + " rows" : "";
    });
  });
});
