#!/usr/bin/env python3
"""Plants from the game's map chips set round a dug pond, as surfaces of the dug chip itself (dig_chip_pond.py --plants).

RECIPE (the mod carries only this; every vertex and texel comes from the player's own NICO.DAT when the mod is built):
{"sources": {NAME: {"chip": [x, z], "surface": S, "kind": "weed" | "leaf" | "bush", "layers": [0], "texture": T,
"shade": 1.0, "foot": [0, 0, 0], "whole": false, "sink": 0.07}}, "plants": [[NAME, CLUMP, X, Z, YAW, SCALE], ...], "clear": 0.3, "float": 0.03}

A clump is one connected piece of the source surface in the chip's near model, numbered by its lowest x, then lowest z.
It is turned YAW degrees and scaled about its foot, which goes to (X, Z). The surface record is the source chip's own
(two-sided cards, their blending, alpha test and shine), and so are the uvs and vertex colours, times `shade`,
each channel at least `foot`'s.
  weed  every corner on a card's lower edge goes into the bed under that corner; no other rises over `clear` under the
        water. With `whole` a card shows the whole texture, its stems at the foot: the game's cards show the upper half,
        cut straight through the leaves. The bed's mud (dig_chip_pond.py) is not laid over them.
  leaf  a flat card, `float` over the water's surface, each one a hair over the last so none flicker.
  bush  every corner follows the ground's height under itself, and the plant goes `sink` of its height into it, past
        the bare part of its texture's stalk.
`layers`: the detail models it stands in (0 near, 1 the middle ring; what stands on dry ground takes both). A texture the chip
does not already carry is given the name `texture` and imported by it: texture_files writes the game's own file under that
export name, for the mod's group to hold, so it is loaded wherever the chip is and never clashes with the game's.
"""
import collections
import math
import struct

import encode_mod_assets as E
import read_game_assets as G

WEED_SINK = 0.07
HAIR = 0.002


def _chip(disc, layer, x, z):
    """The chip's (nmo, {surface name: (record, its 288 bytes, texture name, the texture's 32-byte record)})."""
    x_ = G.chip_record(disc, layer, x, z)["xff"]
    c = E.Xff(x_)
    tex_off, _ = struct.unpack_from("<2I", c.rodata, c.entry + 0x40)
    srf_off, _ = struct.unpack_from("<2I", c.rodata, c.entry + 0x50)
    names, srf, _geos = G.nmo_tables(x_)
    return x_, {n: (i, bytes(c.rodata[srf_off + 288 * i:srf_off + 288 * i + 288]), names[t],
                    bytes(c.rodata[tex_off + 32 * t:tex_off + 32 * t + 32]))
                for i, (n, t) in enumerate(srf) if t >= 0}


def clumps(nmo, record):
    """The surface's connected pieces, [[triangle of three vertex dicts]], in the recipe's order."""
    tris = [list(st[j:j + 3]) for s, strips in E.decode_nmo_vif(nmo) if s == record for st in strips
            for j in range(len(st) - 2) if len({tuple(v["p"]) for v in st[j:j + 3]}) == 3]
    up = {}

    def root(k):
        while up.setdefault(k, k) != k:
            k = up[k]
        return k

    def key(v):
        return tuple(round(a, 2) for a in v["p"])
    for t in tris:
        for v in t[1:]:
            up[root(key(v))] = root(key(t[0]))
    out = collections.defaultdict(list)
    for t in tris:
        out[root(key(t[0]))].append(t)
    return sorted(out.values(), key=lambda c: tuple(min(v["p"][k] for t in c for v in t) for k in (0, 2)))


class Plants:
    def __init__(self, recipe, disc, pond, ground):
        """ground(x, z): the dug ground's height."""
        self.rec, self.pond, self.ground = recipe, pond, ground
        self.src = {}
        for name, s in recipe["sources"].items():
            nmo, table = _chip(disc, 0, *s["chip"])
            if s["surface"] not in table:
                raise ValueError("plants: chip %s has no surface %s" % (s["chip"], s["surface"]))
            rec, raw, tex, texrec = table[s["surface"]]
            self.src[name] = dict(s, raw=raw, tex=tex, texrec=texrec, clumps=clumps(nmo, rec))
        self.report = []

    def dims(self, disc, name):
        st = G.stage_textures(disc)[self.src[name]["tex"]]
        import export_game_textures as X
        return X.nto_info(st[0][1])[1:3]

    def place(self, i, plant):
        """i: the plant's number among its source's."""
        name, n, x, z, yaw, scale = plant
        s = self.src[name]
        tris = s["clumps"][n]
        kind, shade = s["kind"], s.get("shade", 1.0)
        vs = [v for t in tris for v in t]
        lo = min(vs, key=lambda v: v["p"][1])["p"]
        if kind == "leaf":
            lo = tuple(sum(v["p"][k] for v in vs) / len(vs) for k in range(3))
        a = math.radians(yaw)
        ca, sa = math.cos(a) * scale, math.sin(a) * scale
        foot = self.ground(x, z)
        sink = s["sink"] * scale * (max(v["p"][1] for v in vs) - lo[1]) if kind == "bush" else WEED_SINK
        least = s.get("foot", (0, 0, 0))
        vmax = max(v["uv"][1] for v in vs)
        tall = 1.0 / vmax if s.get("whole") else 1.0
        top = self.pond.surface - self.rec.get("clear", 0.3)
        out, ends = [], []
        for t in tris:
            q = []
            for v in t:
                dx, dy, dz = (v["p"][k] - lo[k] for k in range(3))
                px, pz = x + dx * ca + dz * sa, z - dx * sa + dz * ca
                if kind == "leaf":
                    py = self.pond.surface + self.rec.get("float", 0.03) + HAIR * i
                elif kind == "weed" and v["uv"][1] > vmax - 0.01:
                    py = self.ground(px, pz) - sink
                elif kind == "bush":
                    py = self.ground(px, pz) - sink + dy * scale
                else:
                    py = min(foot - sink + dy * scale, top)
                ends.append((px, py, pz))
                q.append(dict(p=(px, py, pz), uv=(v["uv"][0], v["uv"][1] * tall),
                              rgba=bytes(max(m, min(255, int(round(c * shade)))) for c, m in zip(v["rgba"], least)) + bytes(v["rgba"][3:])))
            out.append(q)
        self.report.append(dict(plant=plant, foot=round(foot, 3), top=round(max(p[1] for p in ends), 3),
                                depth=round(self.pond.surface - foot, 3)))
        return out

    def add(self, disc, layer, geoms, surface_src, textures, surfaces):
        """Appends the layer's plants to the dug model's geometries -> (surface_src, names, texture_add)."""
        self.report = []
        by = collections.OrderedDict()
        seen = collections.Counter()
        for p in self.rec["plants"]:
            if layer in self.src[p[0]].get("layers", [0]):
                by.setdefault(p[0], []).extend(self.place(seen[p[0]], p))
                seen[p[0]] += 1
        add = []
        for name, tris in by.items():
            s = self.src[name]
            if s["tex"] in textures:
                tex = textures.index(s["tex"])
            else:
                tex = len(textures) + len(add)
                add.append(dict(src=0, rec=s["texrec"], name=s["texture"], dims=self.dims(disc, name)))
            geoms.append(dict(surface=len(surface_src), strips=tris))
            surface_src.append(dict(src=0, raw=s["raw"], texture=tex))
            surfaces.append(s["surface"])
        return add

    def texture_files(self, disc, have):
        """{export name: the game's texture file under it} for the textures not in `have`."""
        out = {}
        used = {p[0] for p in self.rec["plants"]}
        for name, s in self.src.items():
            if name in used and s["tex"] not in have:
                nto = G.stage_textures(disc)[s["tex"]][0][1]
                out[s["texture"]] = E.rename_symbols(nto, {s["tex"]: s["texture"]})
        return out
