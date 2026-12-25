"""Which triangles of a rim make one wall together, and which of the two is the lower half. No bpy here.

A .glb brings every wall in as two triangles, often with corners of their own (no shared vertices), so two triangles
are neighbours when they share an edge's positions, not its vertices. Positions are z up.
"""
import heapq
import math

TOP = 0.7  # the ledge rule's top (encode_mod_assets.ledge_edges): a face this level holds no rim's lower half
MAX_BEND = 45.0  # degrees between a wall's two halves; more is a corner between two walls


def _sub(a, b):
    return (a[0] - b[0], a[1] - b[1], a[2] - b[2])


def _angle(u, v):
    n = math.sqrt(sum(c * c for c in u) * sum(c * c for c in v))
    return math.degrees(math.acos(max(-1.0, min(1.0, sum(a * b for a, b in zip(u, v)) / n)))) if n else 0.0


def normal(poly):
    """The unit normal of a polygon's corners (Newell), (0, 0, 0) without an area."""
    n = [0.0, 0.0, 0.0]
    for a, b in zip(poly, poly[1:] + poly[:1]):
        for k in range(3):
            i, j = (k + 1) % 3, (k + 2) % 3
            n[k] += (a[i] - b[i]) * (a[j] + b[j])
    d = math.sqrt(sum(c * c for c in n))
    return tuple(c / d for c in n) if d else (0.0, 0.0, 0.0)


def _wall_score(t, e, u, f):
    """How far triangle t (edge e) and u (edge f, the same edge the other way) are from one flat rectangle, in
    degrees, or None when they make no wall: a corner between them, or no four-sided outline."""
    a, b, c, d = t[e], t[(e + 1) % 3], t[(e + 2) % 3], u[(f + 2) % 3]
    bend = _angle(normal(t), normal(u))
    at_a = _angle(_sub(c, a), _sub(b, a)) + _angle(_sub(d, a), _sub(b, a))
    at_b = _angle(_sub(c, b), _sub(a, b)) + _angle(_sub(d, b), _sub(a, b))
    if bend > MAX_BEND or max(at_a, at_b) > 179.0:
        return None
    corners = (at_a, at_b, _angle(_sub(a, c), _sub(b, c)), _angle(_sub(a, d), _sub(b, d)))
    return sum(abs(x - 90.0) for x in corners) + 2.0 * bend


def pair(tris, may_join, tol=1e-4):
    """tris: [[p, q, r]], z up, outward winding; may_join(i, j): whether the two can be one wall's halves (their
    materials); tol: how near two corners are the same. -> [(i, j)], each triangle in one pair at most. A triangle
    with one possible partner left goes first, so a strip of walls is not split off by one."""
    ids, cells = [], {}

    def corner(p):
        cell = tuple(int(math.floor(c / tol)) for c in p)
        for dx in (0, -1, 1):
            for dy in (0, -1, 1):
                for dz in (0, -1, 1):
                    for q, i in cells.get((cell[0] + dx, cell[1] + dy, cell[2] + dz), ()):
                        if max(abs(q[k] - p[k]) for k in range(3)) <= tol:
                            return i
        i = len(ids)
        ids.append(i)
        cells.setdefault(cell, []).append((p, i))
        return i
    edges = {}
    for t, tri in enumerate(tris):
        c = [corner(p) for p in tri]
        for e in range(3):
            if c[e] != c[(e + 1) % 3]:
                edges.setdefault((c[e], c[(e + 1) % 3]), []).append((t, e))
    scores = {}
    for (a, b), here in edges.items():
        if a > b:
            continue
        for t, e in here:
            for u, f in edges.get((b, a), ()):
                if t != u and may_join(t, u):
                    s = _wall_score(tris[t], e, tris[u], f)
                    if s is not None:
                        k = (min(t, u), max(t, u))
                        scores[k] = min(s, scores.get(k, s))
    mates = {}
    for i, j in scores:
        mates.setdefault(i, set()).add(j)
        mates.setdefault(j, set()).add(i)

    def rank(k):
        return min(len(mates[k[0]]), len(mates[k[1]])) > 1, scores[k], k
    heap = [rank(k) for k in scores]
    heapq.heapify(heap)
    out, done = [], set()
    while heap:
        r = heapq.heappop(heap)
        k = r[2]
        if done & set(k) or r != rank(k):
            continue  # taken, or ranked again since
        out.append(k)
        done |= set(k)
        for t in k:
            for m in mates[t] - done:
                mates[m].discard(t)
                for n in mates[m]:
                    heapq.heappush(heap, rank((min(m, n), max(m, n))))
    return out


def lower(halves):
    """halves: a wall's triangles. -> the index of its lower half, or None when the wall has no upper edge (it is
    level). The upper edge is the ledge, so the triangle that holds it is never the lower half, even on a slanting
    wall where its middle is the lower one."""
    def key(p):
        return tuple(round(c, 4) for c in p)
    own = {}
    for t, tri in enumerate(halves):
        for e in range(3):
            own[key(tri[e]), key(tri[(e + 1) % 3])] = (t, tri[e], tri[(e + 1) % 3])
    top = (0.05, None)
    for (a, b), (t, p, q) in own.items():
        if (b, a) in own:
            continue  # the diagonal
        n, d = normal(halves[t]), _sub(q, p)
        size = math.sqrt(sum(c * c for c in d))
        up = (d[0] * n[1] - d[1] * n[0]) / size if size else 0.0  # how far up the edge's outward side points
        top = max(top, (up, t), key=lambda x: x[0])
    if top[1] is None:
        return None
    rest = [t for t in range(len(halves)) if t != top[1]]
    return min(rest, key=lambda t: sum(p[2] for p in halves[t])) if rest else None
