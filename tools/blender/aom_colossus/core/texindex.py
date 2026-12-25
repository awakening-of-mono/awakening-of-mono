"""The exported game textures' index (tools/export_game_textures.py's index.tsv). No bpy here."""
import os

COLUMNS = ("name", "width", "height", "format", "kind", "groups", "stages", "models")


_CACHE = {}  # index.tsv path -> (mtime, size, rows)


def read_index(folder):
    """[{name, width, height, format, kind, groups, stages, models, file}] from folder/index.tsv; file is the PNG's
    path when the exporter wrote it (an --index-only export has none). Read again only when index.tsv changes (the
    panels draw from it)."""
    path = os.path.join(folder, "index.tsv")
    st = os.stat(path)
    hit = _CACHE.get(path)
    if hit is not None and hit[:2] == (st.st_mtime_ns, st.st_size):
        return hit[2]
    rows = _read_index(folder, path)
    _CACHE[path] = (st.st_mtime_ns, st.st_size, rows)
    return rows


def _read_index(folder, path):
    pngs = set(os.listdir(folder))
    rows = []
    with open(path, encoding="utf-8") as f:
        head = f.readline().rstrip("\n").split("\t")
        if tuple(head[:len(COLUMNS)]) != COLUMNS:
            raise ValueError("%s: not an index.tsv of tools/export_game_textures.py" % path)
        for line in f:
            c = line.rstrip("\n").split("\t")
            if len(c) < len(COLUMNS):
                continue
            png = os.path.join(folder, c[0] + ".png")

            def ints(s):
                return [int(x) for x in s.split(",") if x.strip()]
            rows.append(dict(name=c[0], width=int(c[1]), height=int(c[2]), format=c[3], kind=c[4],
                             groups=ints(c[5]), stages=ints(c[6]), models=[x for x in c[7].split(",") if x],
                             file=png if c[0] + ".png" in pngs else None))
    return rows


def filter_rows(rows, text="", kind=""):
    t = text.lower().strip()
    return [r for r in rows if (not kind or r["kind"] == kind) and
            (not t or t in r["name"].lower() or any(t in m.lower() for m in r["models"]))]


def propose_stages(rows, names):
    """The texture_stages proposal for game textures `names`: (stages holding every one of them, [names not in the
    index], [names no stage holds])."""
    by = {r["name"]: r for r in rows}
    missing = [n for n in names if n not in by]
    common, none = None, []
    for n in names:
        if n not in by:
            continue
        st = set(by[n]["stages"])
        if not st:
            none.append(n)
            continue
        common = st if common is None else common & st
    return sorted(common or ()), missing, none
