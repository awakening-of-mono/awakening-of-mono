"""The import's JSON report (tools/import_gltf.py --report) as the rows the add-on shows. No bpy here."""
import json


def load(path):
    with open(path, encoding="utf-8") as f:
        r = json.load(f)
    if r.get("tool") != "import_gltf":
        raise ValueError("%s is not an import report" % path)
    return r


def ok(r):
    """True when the import ran, wrote (or would write) its group and every verdict passed."""
    if r.get("exit") != 0 or r.get("error"):
        return False
    for k, v in (r.get("verdicts") or {}).items():
        if k in NOTES:
            continue
        if not v.startswith("PASS"):
            return False
    return True


# Verdict lines that are notes, not checks: the import writes its group whatever they say (the panel marks them).
NOTES = {"ROOT_HEIGHT": "every motion", "MISSING_SLOTS": "none", "SEAMS": "every loop closes"}


def summary_rows(r):
    """[(section, text, material name or None, is a problem)] for the report panel, in reading order."""
    rows = []
    if r.get("error"):
        rows.append(("Result", "Refused: %s" % r["error"], None, True))
        return rows
    rows.append(("Result", "%s%s" % ("Passed" if ok(r) else "FAILED (exit %s)" % r.get("exit"),
                                     ", checked only (nothing written)" if r.get("dry_run") else ""), None, not ok(r)))
    for k, v in (r.get("verdicts") or {}).items():
        bad = not v.startswith(NOTES.get(k, "PASS"))
        rows.append(("Verdicts", "%s: %s" % (k, v), None, bad))
    m = r.get("model")
    if m:
        rows.append(("Model", "%d triangles, %d vertices, %d of %d nodes from the model" % (
            m["triangles"], m["vertices"], m["mapped"], m["nodes"]), None, False))
    for mat in r.get("materials") or []:
        tris = sum(t["count"] for t in mat["triangles"])
        rows.append(("Materials", "%s: %s (%s), %s (%s), weak point %s (%s), %d triangles%s" % (
            mat["name"], mat["surface"], mat["surface_from"], "climbable" if mat["climb"] else "not climbable",
            mat["climb_from"], mat["weak_point"] or "none", mat["weak_point_from"], tris,
            ", game texture %s" % mat["game_texture"] if mat.get("game_texture") else ""), mat["name"], False))
        for t in mat["triangles"]:
            if t["by_node"]:
                rows.append(("Materials", "  %d of them set by map nodes: %s, %s, weak point %s" % (
                    t["count"], t["surface"], "climbable" if t["climb"] else "not climbable",
                    t["weak_point"] or "none"), mat["name"], False))
    led = r.get("ledges")
    if led is not None:
        rows.append(("Ledges", "%d ledge edges%s" % (led["edges"], (": " + ", ".join(
            "%s %d halves" % kv for kv in sorted(led["halves"].items()))) if led["halves"] else ""), None,
            led["edges"] == 0))
    root = r.get("root")
    if root:
        for mo in root["motions"]:
            rows.append(("Root heights", "%s (%s): the file %.2f..%.2f, the game %.2f..%.2f, largest %+.2f at pose %d"
                         % (mo["motion"], ", ".join(mo["slots"]), mo["file"][0], mo["file"][1], mo["game"][0],
                            mo["game"][1], mo["largest"], mo["pose"]), None,
                         any(o.startswith(mo["motion"] + " ") for o in root.get("off", []))))
    for t in r.get("textures") or []:
        rows.append(("Textures", "%s: %dx%d in %s slot %d as %s" % (
            t["image"], t["size"], t["size"], "a new" if t["new"] else "the template's", t["slot"], t["name"]),
            None, False))
    for t in r.get("game_textures") or []:
        rows.append(("Textures", "game texture %s (%dx%d %s) for %s: %s" % (
            t["name"], t["width"], t["height"], t["format"], ", ".join(t["users"]), t["needs"]), None, False))
    if r.get("texture_stages") is not None:
        st = r["texture_stages"]
        rows.append(("Textures", "colossus.spawn texture_stages = { %d }  (stages holding every game texture: %s)" % (
            st[0], ", ".join(map(str, st))) if st else "no one stage holds every game texture: use textures of one "
            "colossus", None, not st))
    return rows
