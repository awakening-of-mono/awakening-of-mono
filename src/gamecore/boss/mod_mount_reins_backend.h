#pragma once
// Mods: the reins of a mount of another skeleton lie on its body.
// The game holds Agro's reins out of her chest and neck with two frames sized for her (transformArrayPointsZClip);
// on another body the strap from the bit to the rider's hand is laid on that body's own model as it is drawn this
// frame: its model's vertices (LOD 0 of its display model) skinned by the matrices it is drawn with (nodeMatrices8).
// Its skin is the model less its fur (the layered open sheets drawn over the skin), its open loops closed. In or out of
// the skin is the side of the nearest skin point's pseudonormal (the face's normal, or at an edge or a corner the
// faces' meeting there, angle-weighted).
// Included by mod_mount_backend.h; no ported body changes.
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <unordered_map>
#include <vector>
#include "../../manager/asset/nmo_loader.h"

namespace gamecore {
namespace mod_colossus {

struct MountBody {
    std::vector<float> rest;           // model units, 3 a vertex
    std::vector<std::uint8_t> joints;  // 4 a vertex
    std::vector<float> weights;        // 4 a vertex
    std::vector<std::uint32_t> tris;   // 3 a triangle, the skin's
    std::vector<std::uint32_t> weld;   // a vertex's place among the vertices at one rest position
    std::vector<std::uint32_t> edges;  // 3 a triangle: its edges AB, BC, CA among the skin's edges
    int welded = 0, edgeCount = 0, sheets = 0, sheetTris = 0;
    std::vector<std::vector<std::uint32_t>> capMembers;  // each closed loop's vertices; its centre follows them
    // the part of her skin about the strap (picked at its first lay): the triangles, and the vertices skinned a tick
    std::vector<std::uint8_t> triOn;
    std::vector<std::uint32_t> skinVerts;
    bool region = false;
    // this tick
    std::vector<float> world;                // 3 a vertex
    std::vector<float> faceN, vertN, edgeN;  // pseudonormals: 3 a triangle, a welded vertex, an edge
    std::vector<float> box;                  // each triangle's bounds: 6 a triangle
    std::uint32_t skinned = ~0u;             // the tick they are of
    // the triangles about the strap, by cell: grid 0 the lay's (one a tick for both reins, close about them), grid 1
    // the trace's, grid 2 a cold lay's (wider)
    struct Grid {
        float lo[3] = {0, 0, 0}, hi[3] = {0, 0, 0}, cell = 0.1f;
        int n[3] = {0, 0, 0};
        std::uint32_t tick = ~0u;
        std::vector<std::uint32_t> cellStart, cellItems;
    } grid[3];
    std::vector<std::uint32_t> stamp;
    std::uint32_t query = 0;
};
inline MountBody& mountBody() {
    static MountBody b;
    return b;
}
constexpr float kBodyCell = 0.07f;  // world units: the grid's cells, at least
// The strap's last lay, per chain, in the mount's root frame (its warm start the next tick).
struct ReinLay {
    float pts[16][3];
    std::uint32_t tick = 0;
    bool valid = false;
};
inline ReinLay* reinLays() {
    static ReinLay l[4];
    return l;
}
// AOM_MOUNT_SEAT_TRACE: what the last lay of each chain did.
struct ReinLayStat {
    int lifted = 0, queries = 0;
    bool cold = false;
    float length = 0.0f, us = 0.0f;
};
inline ReinLayStat* reinLayStats() {
    static ReinLayStat s[4];
    return s;
}

inline std::uint32_t bodyFind(std::vector<std::uint32_t>& p, std::uint32_t x) {
    while (p[x] != x)
        x = p[x] = p[p[x]];
    return x;
}

// The mount's model as it is drawn: its layout's display model (DispModelClass +0x00, the mesh resource at +0x20, an
// XFF holding the NMO or the NMO header itself), LOD 0, every vertex with its joints and weights; then its skin.
// Returns the skin's triangles.
inline int mountBodyLoad(std::uint32_t obj) {
    MountBody& b = mountBody();
    b = MountBody();
    for (int c = 0; c < 4; ++c)
        reinLays()[c].valid = false;
    const ::manager::LayoutClass* const lc = lcOf(obj);
    if (lc == nullptr || lc->dispBlock.addr == 0)
        return 0;
    const std::uint32_t wrapper = static_cast<std::uint32_t>(lc->dispBlock->model.addr);
    if (wrapper == 0 || !::kernel::ps2mem::isMapped(wrapper + 0x20u, 4))
        return 0;
    const std::uint32_t res = rd(wrapper + 0x20u);
    if (res < 0x100000u || !::kernel::ps2mem::isMapped(res, 0x70))
        return 0;
    const std::uint8_t* const p = ps2ptr<const std::uint8_t>(res);
    ::manager::NmoModel model;
    const bool ok = (p[0] == 'x' && p[1] == 'f' && p[2] == 'f') ? ::manager::loadNmoRelocated(p, model)
                    : (p[0] == 'N' && p[1] == 'M' && p[2] == 'O' && p[3] == 0)
                        ? ::manager::loadNmoRelocatedHeader(p, model)
                        : false;
    if (!ok)
        return 0;
    std::vector<std::uint32_t> all;
    for (const ::manager::MeshSurface& s : model.surfaces) {
        if (s.lod != 0)
            continue;
        const std::uint32_t base = static_cast<std::uint32_t>(b.rest.size() / 3);
        for (const ::manager::MeshVertex& v : s.vertices) {
            b.rest.insert(b.rest.end(), {v.px, v.py, v.pz});
            float sum = 0.0f;
            for (int k = 0; k < 4; ++k)
                sum += v.weights[k] > 0.0f ? v.weights[k] : 0.0f;
            for (int k = 0; k < 4; ++k) {
                b.joints.push_back(v.joints[k]);
                b.weights.push_back(sum > 0.0f && v.weights[k] > 0.0f ? v.weights[k] / sum : 0.0f);
            }
        }
        for (std::size_t i = 0; i + 2 < s.indices.size(); i += 3) {
            const std::uint32_t t[3] = {base + s.indices[i], base + s.indices[i + 1], base + s.indices[i + 2]};
            if (t[0] != t[1] && t[1] != t[2] && t[0] != t[2])
                all.insert(all.end(), {t[0], t[1], t[2]});
        }
    }
    const std::size_t nv = b.rest.size() / 3, nt = all.size() / 3;
    // The vertices at one rest position (strips repeat them) are one.
    std::unordered_map<std::uint64_t, std::uint32_t> at;
    b.weld.resize(nv);
    for (std::size_t i = 0; i < nv; ++i) {
        std::uint64_t k = 0;
        for (int c = 0; c < 3; ++c)
            k = k * 2097152u + static_cast<std::uint64_t>(std::llround(b.rest[i * 3 + c] * 1e4) + 1048576);
        b.weld[i] = at.emplace(k, static_cast<std::uint32_t>(at.size())).first->second;
    }
    b.welded = static_cast<int>(at.size());
    // Its parts (triangles joined by an edge) and their open edges (used by one triangle).
    std::vector<std::uint32_t> parent(static_cast<std::size_t>(b.welded));
    for (std::size_t i = 0; i < parent.size(); ++i)
        parent[i] = static_cast<std::uint32_t>(i);
    std::unordered_map<std::uint64_t, std::uint32_t> uses;
    const auto edgeKey = [](std::uint32_t a, std::uint32_t c) {
        return a < c ? (static_cast<std::uint64_t>(a) << 32) | c : (static_cast<std::uint64_t>(c) << 32) | a;
    };
    for (std::size_t t = 0; t < nt; ++t)
        for (int k = 0; k < 3; ++k) {
            const std::uint32_t a = b.weld[all[t * 3 + static_cast<std::size_t>(k)]];
            const std::uint32_t c = b.weld[all[t * 3 + static_cast<std::size_t>((k + 1) % 3)]];
            ++uses[edgeKey(a, c)];
            const std::uint32_t ra = bodyFind(parent, a), rc = bodyFind(parent, c);
            if (ra != rc)
                parent[ra] = rc;
        }
    std::unordered_map<std::uint32_t, std::pair<int, int>> part;  // root -> (triangles, open edges)
    for (std::size_t t = 0; t < nt; ++t) {
        auto& pr = part[bodyFind(parent, b.weld[all[t * 3]])];
        ++pr.first;
        for (int k = 0; k < 3; ++k)
            pr.second += uses[edgeKey(b.weld[all[t * 3 + static_cast<std::size_t>(k)]],
                                      b.weld[all[t * 3 + static_cast<std::size_t>((k + 1) % 3)]])] == 1;
    }
    // The fur: parts open along a quarter of their triangles or more (sheets drawn in layers over the skin), left out.
    // The rest is the skin; each of its open loops (where a leg or the tail sits in it, the front of the muzzle) is
    // closed by a fan from a point at the loop's middle.
    std::vector<std::uint32_t> skinTris;
    for (std::size_t t = 0; t < nt; ++t) {
        const auto& pr = part[bodyFind(parent, b.weld[all[t * 3]])];
        if (pr.second * 4 >= pr.first) {
            ++b.sheetTris;
            continue;
        }
        skinTris.insert(skinTris.end(), {all[t * 3], all[t * 3 + 1], all[t * 3 + 2]});
    }
    for (const auto& kv : part)
        b.sheets += kv.second.second * 4 >= kv.second.first;
    std::unordered_map<std::uint64_t, int> skinUses;
    for (std::size_t i = 0; i < skinTris.size(); i += 3)
        for (int k = 0; k < 3; ++k)
            ++skinUses[edgeKey(b.weld[skinTris[i + static_cast<std::size_t>(k)]],
                               b.weld[skinTris[i + static_cast<std::size_t>((k + 1) % 3)]])];
    std::unordered_map<std::uint32_t, std::uint32_t> rep;  // a welded vertex's first vertex
    std::unordered_map<std::uint32_t, std::vector<std::uint32_t>> next;
    for (std::size_t i = 0; i < skinTris.size(); i += 3)
        for (int k = 0; k < 3; ++k) {
            const std::uint32_t va = skinTris[i + static_cast<std::size_t>(k)];
            const std::uint32_t vb = skinTris[i + static_cast<std::size_t>((k + 1) % 3)];
            rep.emplace(b.weld[va], va), rep.emplace(b.weld[vb], vb);
            if (skinUses[edgeKey(b.weld[va], b.weld[vb])] == 1)
                next[b.weld[va]].push_back(b.weld[vb]);
        }
    std::unordered_map<std::uint64_t, bool> walked;
    for (const auto& kv : next)
        for (const std::uint32_t first : kv.second) {
            const std::uint64_t k0 = (static_cast<std::uint64_t>(kv.first) << 32) | first;
            if (walked[k0])
                continue;
            walked[k0] = true;
            std::vector<std::uint32_t> loop = {kv.first};
            std::uint32_t x = first;
            while (x != kv.first && loop.size() < 512) {
                loop.push_back(x);
                std::uint32_t y = ~0u;
                for (const std::uint32_t c : next[x])
                    if (!walked[(static_cast<std::uint64_t>(x) << 32) | c]) {
                        y = c;
                        break;
                    }
                if (y == ~0u)
                    break;
                walked[(static_cast<std::uint64_t>(x) << 32) | y] = true;
                x = y;
            }
            if (x != kv.first || loop.size() < 3)
                continue;
            const std::uint32_t centre = static_cast<std::uint32_t>(nv + b.capMembers.size());
            std::vector<std::uint32_t> members;
            for (const std::uint32_t w : loop)
                members.push_back(rep[w]);
            b.capMembers.push_back(members);
            for (std::size_t k = 0; k < loop.size(); ++k)  // the open edge a->b is its triangle's: the cap runs b->a
                skinTris.insert(skinTris.end(), {rep[loop[(k + 1) % loop.size()]], rep[loop[k]], centre});
        }
    for (std::size_t c = 0; c < b.capMembers.size(); ++c)
        b.weld.push_back(static_cast<std::uint32_t>(b.welded + static_cast<int>(c)));
    b.welded += static_cast<int>(b.capMembers.size());
    std::unordered_map<std::uint64_t, std::uint32_t> edgeId;
    for (std::size_t i = 0; i < skinTris.size(); i += 3)
        for (int k = 0; k < 3; ++k) {
            b.tris.push_back(skinTris[i + static_cast<std::size_t>(k)]);
            const std::uint64_t e = edgeKey(b.weld[skinTris[i + static_cast<std::size_t>(k)]],
                                            b.weld[skinTris[i + static_cast<std::size_t>((k + 1) % 3)]]);
            b.edges.push_back(edgeId.emplace(e, static_cast<std::uint32_t>(edgeId.size())).first->second);
        }
    b.edgeCount = static_cast<int>(edgeId.size());
    b.world.assign(b.rest.size() + b.capMembers.size() * 3, 0.0f);
    b.faceN.assign(b.tris.size(), 0.0f);
    b.box.assign(b.tris.size() * 2, 0.0f);
    b.vertN.assign(static_cast<std::size_t>(b.welded) * 3, 0.0f);
    b.edgeN.assign(static_cast<std::size_t>(b.edgeCount) * 3, 0.0f);
    b.stamp.assign(b.tris.size() / 3, 0u);
    return static_cast<int>(b.tris.size() / 3);
}

// Her skin where she is drawn this tick: each vertex the weighted sum of its joints' skin matrices (nodeMatrices8,
// rows x, y, z, translation) applied to it, as her model is drawn; then its pseudonormals.
inline bool mountBodySkin(std::uint32_t obj) {
    MountBody& b = mountBody();
    const std::uint32_t tick = ::kernel::pad_backend_detail::tickCount();
    if (b.skinned == tick)
        return true;
    const ::manager::LayoutClass* const lc = lcOf(obj);
    if (b.tris.empty() || lc == nullptr || lc->nodeMatrices8.addr == 0)
        return false;
    const ::kernel::Mat4* const mats = lc->nodeMatrices8.get();
    const int nodes = lc->nbNodes;
    const std::size_t n = b.rest.size() / 3;
    const std::size_t count = b.region ? b.skinVerts.size() : n;
    for (std::size_t vi = 0; vi < count; ++vi) {
        const std::size_t i = b.region ? b.skinVerts[vi] : vi;
        const float x = b.rest[i * 3], y = b.rest[i * 3 + 1], z = b.rest[i * 3 + 2];
        float o[3] = {0, 0, 0};
        for (int k = 0; k < 4; ++k) {
            const float w = b.weights[i * 4 + static_cast<std::size_t>(k)];
            const int j = b.joints[i * 4 + static_cast<std::size_t>(k)];
            if (w <= 0.0f || j >= nodes)
                continue;
            const auto& m = mats[j].m;
            for (int c = 0; c < 3; ++c)
                o[c] += w * (x * m[0][c] + y * m[1][c] + z * m[2][c] + m[3][c]);
        }
        std::memcpy(&b.world[i * 3], o, sizeof o);
    }
    for (std::size_t c = 0; c < b.capMembers.size(); ++c) {
        float o[3] = {0, 0, 0};
        for (const std::uint32_t v : b.capMembers[c])
            for (int k = 0; k < 3; ++k)
                o[k] += b.world[v * 3 + static_cast<std::size_t>(k)];
        for (float& x : o)
            x /= static_cast<float>(b.capMembers[c].size());
        std::memcpy(&b.world[(n + c) * 3], o, sizeof o);
    }
    std::fill(b.vertN.begin(), b.vertN.end(), 0.0f);
    std::fill(b.edgeN.begin(), b.edgeN.end(), 0.0f);
    const std::size_t nt = b.tris.size() / 3;
    for (std::size_t t = 0; t < nt; ++t) {
        if (b.region && !b.triOn[t])
            continue;
        const float* P[3] = {&b.world[b.tris[t * 3] * 3], &b.world[b.tris[t * 3 + 1] * 3],
                             &b.world[b.tris[t * 3 + 2] * 3]};
        const float e1[3] = {P[1][0] - P[0][0], P[1][1] - P[0][1], P[1][2] - P[0][2]};
        const float e2[3] = {P[2][0] - P[0][0], P[2][1] - P[0][1], P[2][2] - P[0][2]};
        float nn[3] = {e1[1] * e2[2] - e1[2] * e2[1], e1[2] * e2[0] - e1[0] * e2[2], e1[0] * e2[1] - e1[1] * e2[0]};
        const float l = std::sqrt(nn[0] * nn[0] + nn[1] * nn[1] + nn[2] * nn[2]);
        for (float& v : nn)
            v = l > 0.0f ? v / l : 0.0f;
        std::memcpy(&b.faceN[t * 3], nn, sizeof nn);
        for (int c = 0; c < 3; ++c) {
            b.box[t * 6 + static_cast<std::size_t>(c)] = std::fmin(P[0][c], std::fmin(P[1][c], P[2][c]));
            b.box[t * 6 + 3 + static_cast<std::size_t>(c)] = std::fmax(P[0][c], std::fmax(P[1][c], P[2][c]));
        }
        for (int k = 0; k < 3; ++k) {
            const float* a = P[k];
            const float* c = P[(k + 1) % 3];
            const float* d = P[(k + 2) % 3];
            const float u[3] = {c[0] - a[0], c[1] - a[1], c[2] - a[2]}, v[3] = {d[0] - a[0], d[1] - a[1], d[2] - a[2]};
            const float lu = std::sqrt(u[0] * u[0] + u[1] * u[1] + u[2] * u[2]);
            const float lv = std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
            const float cs = lu > 0.0f && lv > 0.0f ? (u[0] * v[0] + u[1] * v[1] + u[2] * v[2]) / (lu * lv) : 1.0f;
            const float ang = std::acos(std::fmin(std::fmax(cs, -1.0f), 1.0f));
            float* vn = &b.vertN[b.weld[b.tris[t * 3 + static_cast<std::size_t>(k)]] * 3];
            float* en = &b.edgeN[b.edges[t * 3 + static_cast<std::size_t>(k)] * 3];
            for (int c2 = 0; c2 < 3; ++c2)
                vn[c2] += ang * nn[c2], en[c2] += nn[c2];
        }
    }
    b.skinned = tick;
    return true;
}

// The part of her skin the strap can lie on, picked once (her skin skinned whole): the triangles with a corner within
// `reach` of the segment a..b (the bit to the rider's hand); from then on only they are skinned and searched.
inline void mountBodyRegion(const float a[3], const float b2[3], float reach) {
    MountBody& b = mountBody();
    const std::size_t nt = b.tris.size() / 3, nv = b.rest.size() / 3;
    b.triOn.assign(nt, 0u);
    std::vector<std::uint8_t> vOn(nv, 0u);
    const float ab[3] = {b2[0] - a[0], b2[1] - a[1], b2[2] - a[2]};
    const float ab2 = std::fmax(ab[0] * ab[0] + ab[1] * ab[1] + ab[2] * ab[2], 1e-9f);
    const auto near = [&](const float* p) {
        const float t = std::fmin(
            std::fmax(((p[0] - a[0]) * ab[0] + (p[1] - a[1]) * ab[1] + (p[2] - a[2]) * ab[2]) / ab2, 0.0f), 1.0f);
        const float d[3] = {p[0] - a[0] - ab[0] * t, p[1] - a[1] - ab[1] * t, p[2] - a[2] - ab[2] * t};
        return d[0] * d[0] + d[1] * d[1] + d[2] * d[2] <= reach * reach;
    };
    for (std::size_t t = 0; t < nt; ++t) {
        for (int k = 0; k < 3; ++k)
            if (near(&b.world[b.tris[t * 3 + static_cast<std::size_t>(k)] * 3]))
                b.triOn[t] = 1;
        if (!b.triOn[t])
            continue;
        for (int k = 0; k < 3; ++k) {
            const std::uint32_t v = b.tris[t * 3 + static_cast<std::size_t>(k)];
            if (v < nv)
                vOn[v] = 1;
            else
                for (const std::uint32_t m : b.capMembers[v - nv])
                    vOn[m] = 1;
        }
    }
    b.skinVerts.clear();
    for (std::size_t i = 0; i < nv; ++i)
        if (vOn[i])
            b.skinVerts.push_back(static_cast<std::uint32_t>(i));
    b.region = true;
}

// Her skin's triangles that reach into the box lo..hi, by cell (grid g).
inline void mountBodyGrid(int g, const float lo[3], const float hi[3]) {
    MountBody& b = mountBody();
    MountBody::Grid& G = b.grid[g];
    float span = 0.0f;
    for (int c = 0; c < 3; ++c)
        span = std::fmax(span, hi[c] - lo[c]);
    G.cell = std::fmax(kBodyCell, span / 48.0f);
    for (int c = 0; c < 3; ++c) {
        G.lo[c] = lo[c], G.hi[c] = hi[c];
        G.n[c] = std::max(1, static_cast<int>(std::ceil((hi[c] - lo[c]) / G.cell)));
    }
    G.tick = ::kernel::pad_backend_detail::tickCount();
    const std::size_t cells = static_cast<std::size_t>(G.n[0]) * G.n[1] * G.n[2];
    G.cellStart.assign(cells + 1, 0u);
    const std::size_t nt = b.tris.size() / 3;
    const auto range = [&](std::size_t t, int r0[3], int r1[3]) {
        for (int c = 0; c < 3; ++c) {
            float mn = 1e9f, mx = -1e9f;
            for (int k = 0; k < 3; ++k) {
                const float v = b.world[b.tris[t * 3 + static_cast<std::size_t>(k)] * 3 + static_cast<std::size_t>(c)];
                mn = std::fmin(mn, v), mx = std::fmax(mx, v);
            }
            r0[c] = static_cast<int>(std::floor((mn - G.lo[c]) / G.cell));
            r1[c] = static_cast<int>(std::floor((mx - G.lo[c]) / G.cell));
            if (r1[c] < 0 || r0[c] >= G.n[c])
                return false;
            r0[c] = std::max(r0[c], 0), r1[c] = std::min(r1[c], G.n[c] - 1);
        }
        return true;
    };
    int r0[3], r1[3];
    for (int pass = 0; pass < 2; ++pass) {
        std::vector<std::uint32_t> fill;
        if (pass == 1) {
            for (std::size_t i = 0; i < cells; ++i)
                G.cellStart[i + 1] += G.cellStart[i];
            G.cellItems.assign(G.cellStart[cells], 0u);
            fill.assign(G.cellStart.begin(), G.cellStart.end() - 1);
        }
        for (std::size_t t = 0; t < nt; ++t) {
            if ((b.region && !b.triOn[t]) || !range(t, r0, r1))
                continue;
            for (int z = r0[2]; z <= r1[2]; ++z)
                for (int y = r0[1]; y <= r1[1]; ++y)
                    for (int x = r0[0]; x <= r1[0]; ++x) {
                        const std::size_t cell = (static_cast<std::size_t>(z) * G.n[1] + y) * G.n[0] + x;
                        if (pass == 0)
                            ++G.cellStart[cell + 1];
                        else
                            G.cellItems[fill[cell]++] = static_cast<std::uint32_t>(t);
                    }
        }
    }
}

// p's signed distance to her skin (in the grid): + out of her, - in her; its nearest skin point and the pseudonormal
// there. Cells are searched outward from p's until no nearer skin can be left; nothing within maxR: +maxR.
inline float mountBodyNearest(int g, const float p[3], float maxR, float q[3], float nrm[3]) {
    MountBody& b = mountBody();
    const MountBody::Grid& G = b.grid[g];
    if (++b.query == 0) {
        std::fill(b.stamp.begin(), b.stamp.end(), 0u);
        b.query = 1;
    }
    int c0[3];
    for (int c = 0; c < 3; ++c)
        c0[c] = std::max(0, std::min(G.n[c] - 1, static_cast<int>(std::floor((p[c] - G.lo[c]) / G.cell))));
    float best = maxR * maxR;
    bool found = false;
    const int rings = static_cast<int>(std::ceil(maxR / G.cell)) + 1;
    for (int r = 0; r <= rings; ++r) {
        for (int z = c0[2] - r; z <= c0[2] + r; ++z)
            for (int y = c0[1] - r; y <= c0[1] + r; ++y)
                for (int x = c0[0] - r; x <= c0[0] + r; ++x) {
                    if (std::max(std::abs(x - c0[0]), std::max(std::abs(y - c0[1]), std::abs(z - c0[2]))) != r)
                        continue;
                    if (x < 0 || y < 0 || z < 0 || x >= G.n[0] || y >= G.n[1] || z >= G.n[2])
                        continue;
                    const std::size_t cell = (static_cast<std::size_t>(z) * G.n[1] + y) * G.n[0] + x;
                    for (std::uint32_t i = G.cellStart[cell]; i < G.cellStart[cell + 1]; ++i) {
                        const std::uint32_t t = G.cellItems[i];
                        if (b.stamp[t] == b.query)
                            continue;
                        b.stamp[t] = b.query;
                        // No nearer than its bounds: passed over when they are farther than the nearest yet.
                        float out2 = 0.0f;
                        for (int c = 0; c < 3; ++c) {
                            const float lo = b.box[t * 6 + static_cast<std::size_t>(c)] - p[c];
                            const float hi = p[c] - b.box[t * 6 + 3 + static_cast<std::size_t>(c)];
                            const float o = std::fmax(std::fmax(lo, hi), 0.0f);
                            out2 += o * o;
                        }
                        if (out2 >= best)
                            continue;
                        const float* A = &b.world[b.tris[t * 3] * 3];
                        const float* B = &b.world[b.tris[t * 3 + 1] * 3];
                        const float* C = &b.world[b.tris[t * 3 + 2] * 3];
                        const float ab[3] = {B[0] - A[0], B[1] - A[1], B[2] - A[2]};
                        const float ac[3] = {C[0] - A[0], C[1] - A[1], C[2] - A[2]};
                        const auto dot = [](const float* u, const float* v) {
                            return u[0] * v[0] + u[1] * v[1] + u[2] * v[2];
                        };
                        const float ap[3] = {p[0] - A[0], p[1] - A[1], p[2] - A[2]};
                        const float bp[3] = {p[0] - B[0], p[1] - B[1], p[2] - B[2]};
                        const float cp[3] = {p[0] - C[0], p[1] - C[1], p[2] - C[2]};
                        const float d1 = dot(ab, ap), d2 = dot(ac, ap), d3 = dot(ab, bp), d4 = dot(ac, bp);
                        const float d5 = dot(ab, cp), d6 = dot(ac, cp);
                        const float vc = d1 * d4 - d3 * d2, vb = d5 * d2 - d1 * d6, va = d3 * d6 - d5 * d4;
                        float x3[3];
                        int feat;  // 0..2 a corner, 3 AB, 4 BC, 5 CA, 6 the face
                        if (d1 <= 0.0f && d2 <= 0.0f) {
                            std::memcpy(x3, A, sizeof x3), feat = 0;
                        } else if (d3 >= 0.0f && d4 <= d3) {
                            std::memcpy(x3, B, sizeof x3), feat = 1;
                        } else if (d6 >= 0.0f && d5 <= d6) {
                            std::memcpy(x3, C, sizeof x3), feat = 2;
                        } else if (vc <= 0.0f && d1 >= 0.0f && d3 <= 0.0f) {
                            const float v = d1 / (d1 - d3);
                            for (int k = 0; k < 3; ++k)
                                x3[k] = A[k] + ab[k] * v;
                            feat = 3;
                        } else if (vb <= 0.0f && d2 >= 0.0f && d6 <= 0.0f) {
                            const float w = d2 / (d2 - d6);
                            for (int k = 0; k < 3; ++k)
                                x3[k] = A[k] + ac[k] * w;
                            feat = 5;
                        } else if (va <= 0.0f && (d4 - d3) >= 0.0f && (d5 - d6) >= 0.0f) {
                            const float w = (d4 - d3) / ((d4 - d3) + (d5 - d6));
                            for (int k = 0; k < 3; ++k)
                                x3[k] = B[k] + (C[k] - B[k]) * w;
                            feat = 4;
                        } else {
                            const float den = 1.0f / (va + vb + vc);
                            for (int k = 0; k < 3; ++k)
                                x3[k] = A[k] + ab[k] * (vb * den) + ac[k] * (vc * den);
                            feat = 6;
                        }
                        const float dd = (p[0] - x3[0]) * (p[0] - x3[0]) + (p[1] - x3[1]) * (p[1] - x3[1]) +
                                         (p[2] - x3[2]) * (p[2] - x3[2]);
                        if (dd >= best && found)
                            continue;
                        if (dd > maxR * maxR)
                            continue;
                        best = dd;
                        found = true;
                        std::memcpy(q, x3, sizeof x3);
                        const float* n = feat == 6 ? &b.faceN[t * 3]
                                         : feat < 3
                                             ? &b.vertN[b.weld[b.tris[t * 3 + static_cast<std::size_t>(feat)]] * 3]
                                             : &b.edgeN[b.edges[t * 3 + static_cast<std::size_t>(feat - 3)] * 3];
                        std::memcpy(nrm, n, 3 * sizeof(float));
                    }
                }
        if (found && std::sqrt(best) <= static_cast<float>(r) * G.cell)
            break;
    }
    if (!found)
        return maxR;
    const float nl = std::sqrt(nrm[0] * nrm[0] + nrm[1] * nrm[1] + nrm[2] * nrm[2]);
    for (int k = 0; k < 3; ++k)
        nrm[k] = nl > 0.0f ? nrm[k] / nl : 0.0f;
    const float d = std::sqrt(best);
    const float side = (p[0] - q[0]) * nrm[0] + (p[1] - q[1]) * nrm[1] + (p[2] - q[2]) * nrm[2];
    return side >= 0.0f ? d : -d;
}

// n points along the polyline q (m points) at even steps of its length.
inline void reinResample(float (*q)[3], int m, float (*out)[3], int n) {
    float cum[32];
    cum[0] = 0.0f;
    for (int i = 1; i < m; ++i)
        cum[i] = cum[i - 1] + dist3(q[i - 1], q[i]);
    int seg = 0;
    for (int k = 0; k < n; ++k) {
        const float d = cum[m - 1] * static_cast<float>(k) / static_cast<float>(n - 1);
        while (seg < m - 2 && cum[seg + 1] < d)
            ++seg;
        const float len = cum[seg + 1] - cum[seg];
        const float f = len > 0.0f ? std::fmin(std::fmax((d - cum[seg]) / len, 0.0f), 1.0f) : 0.0f;
        for (int c = 0; c < 3; ++c)
            out[k][c] = q[seg][c] + (q[seg + 1][c] - q[seg][c]) * f;
    }
}

// How far along u from o until the walk from o has left her skin, 0 when o is out of her: the ray's crossings with her
// skin (in the grid, to its edge), out of a face (along its normal) one shell fewer, into one one more. Her skin is
// closed, so the shells o is in are the outward crossings less the inward ones.
inline float mountBodyRayExit(int g, const float o[3], const float u[3]) {
    MountBody& b = mountBody();
    const MountBody::Grid& G = b.grid[g];
    if (++b.query == 0) {
        std::fill(b.stamp.begin(), b.stamp.end(), 0u);
        b.query = 1;
    }
    int cellAt[3], step[3];
    float tMax[3], tDelta[3];
    for (int c = 0; c < 3; ++c) {
        const float rel = (o[c] - G.lo[c]) / G.cell;
        if (rel < 0.0f || rel >= static_cast<float>(G.n[c]))
            return 0.0f;
        cellAt[c] = static_cast<int>(rel);
        step[c] = u[c] > 0.0f ? 1 : -1;
        const float edge = G.lo[c] + static_cast<float>(cellAt[c] + (u[c] > 0.0f ? 1 : 0)) * G.cell;
        tMax[c] = std::fabs(u[c]) > 1e-9f ? (edge - o[c]) / u[c] : 1e30f;
        tDelta[c] = std::fabs(u[c]) > 1e-9f ? G.cell / std::fabs(u[c]) : 1e30f;
    }
    float ts[64];
    int sg[64];
    int n = 0, net = 0;
    for (int guard = 0; guard < 1024; ++guard) {
        const std::size_t cell = (static_cast<std::size_t>(cellAt[2]) * G.n[1] + cellAt[1]) * G.n[0] + cellAt[0];
        for (std::uint32_t i = G.cellStart[cell]; i < G.cellStart[cell + 1]; ++i) {
            const std::uint32_t t = G.cellItems[i];
            if (b.stamp[t] == b.query)
                continue;
            b.stamp[t] = b.query;
            const float* A = &b.world[b.tris[t * 3] * 3];
            const float* B = &b.world[b.tris[t * 3 + 1] * 3];
            const float* C = &b.world[b.tris[t * 3 + 2] * 3];
            const float e1[3] = {B[0] - A[0], B[1] - A[1], B[2] - A[2]},
                        e2[3] = {C[0] - A[0], C[1] - A[1], C[2] - A[2]};
            const float h[3] = {u[1] * e2[2] - u[2] * e2[1], u[2] * e2[0] - u[0] * e2[2], u[0] * e2[1] - u[1] * e2[0]};
            const float a = e1[0] * h[0] + e1[1] * h[1] + e1[2] * h[2];
            if (std::fabs(a) < 1e-12f)
                continue;
            const float f = 1.0f / a;
            const float s[3] = {o[0] - A[0], o[1] - A[1], o[2] - A[2]};
            const float bu = f * (s[0] * h[0] + s[1] * h[1] + s[2] * h[2]);
            if (bu < 0.0f || bu > 1.0f)
                continue;
            const float q[3] = {s[1] * e1[2] - s[2] * e1[1], s[2] * e1[0] - s[0] * e1[2], s[0] * e1[1] - s[1] * e1[0]};
            const float bv = f * (u[0] * q[0] + u[1] * q[1] + u[2] * q[2]);
            if (bv < 0.0f || bu + bv > 1.0f)
                continue;
            const float tt = f * (e2[0] * q[0] + e2[1] * q[1] + e2[2] * q[2]);
            if (tt <= 1e-6f)
                continue;
            // a = e1 . (u x e2) = -u . (e1 x e2): the ray leaves the face when a < 0
            const int out = a < 0.0f ? 1 : -1;
            net += out;
            if (n < 64)
                ts[n] = tt, sg[n] = out, ++n;
        }
        const int k = tMax[0] < tMax[1] ? (tMax[0] < tMax[2] ? 0 : 2) : (tMax[1] < tMax[2] ? 1 : 2);
        cellAt[k] += step[k];
        if (cellAt[k] < 0 || cellAt[k] >= G.n[k])
            break;
        tMax[k] += tDelta[k];
    }
    if (net <= 0)
        return 0.0f;
    for (int i = 1; i < n; ++i)
        for (int j = i; j > 0 && ts[j - 1] > ts[j]; --j)
            std::swap(ts[j - 1], ts[j]), std::swap(sg[j - 1], sg[j]);
    int in = net;
    for (int i = 0; i < n; ++i) {
        in -= sg[i];
        if (in <= 0)
            return ts[i];
    }
    return n > 0 ? ts[n - 1] : 0.0f;
}

// The lay: the chain (n points, the bit at point 0 and the pin at point n-1, both kept) as long as a strap laid on
// her from one to the other. It starts from the lay of the tick before (warm), or (cold) from the straight line
// between its ends, each point in her moved along u (up and toward its own side) to where it leaves her. Each pass
// draws each point between the ends to the middle of its neighbours (the strap pulled shorter), spaces them evenly
// along their path, and puts each point within kReinLift of her skin back at that height over its nearest skin point;
// last, a piece whose points between its ends are under half that height is lifted at both ends by what its lowest
// point lacks (the bit and the pin stay). A warm lay can hold a path round the wrong side of a part of her (her muzzle
// as her head turns): every kReinColdEvery ticks a cold lay is made too, and the shorter of the two is kept.
constexpr float kReinLift = 0.03f;   // off her skin, world units (her fur reaches about 0.08)
constexpr float kReinSide = 0.5f;    // u = up + its side x kReinSide x her right
constexpr float kReinReach = 0.15f;  // how far from a point her skin is looked for (a farther point floats free)
constexpr float kReinGrid = 1.8f;    // a cold lay's grid about the strap's ends: a point's way out of her
constexpr float kReinRegion = 1.1f;  // her skin the strap can lie on: within this of the line from the bit to her seat
constexpr int kReinPasses = 3;
constexpr int kReinColdEvery = 8;
inline void reinLayPasses(float (*q)[3], int n, int g, ReinLayStat& st) {
    float tmp[16][3], s[3], nrm[3];
    for (int pass = 0; pass < kReinPasses; ++pass) {
        for (int i = 1; i < n - 1; ++i)
            for (int c = 0; c < 3; ++c)
                q[i][c] = 0.5f * (q[i - 1][c] + q[i + 1][c]);
        reinResample(q, n, tmp, n);
        std::memcpy(q[1], tmp[1], sizeof(float) * 3 * static_cast<std::size_t>(n - 2));
        for (int i = 1; i < n - 1; ++i) {
            const float d = mountBodyNearest(g, q[i], kReinReach, s, nrm);
            ++st.queries;
            if (d < kReinLift)
                for (int c = 0; c < 3; ++c)
                    q[i][c] = s[c] + nrm[c] * kReinLift;
        }
    }
    for (int pass = 0; pass < 3; ++pass) {
        bool moved = false;
        for (int i = 0; i < n - 1; ++i) {
            float low = kReinLift, lowN[3] = {0, 0, 0};
            for (const float f : {0.25f, 0.5f, 0.75f}) {
                float x[3];
                for (int c = 0; c < 3; ++c)
                    x[c] = q[i][c] + (q[i + 1][c] - q[i][c]) * f;
                const float d = mountBodyNearest(g, x, kReinReach, s, nrm);
                ++st.queries;
                if (d < low)
                    low = d, std::memcpy(lowN, nrm, sizeof lowN);
            }
            if (low >= 0.5f * kReinLift)
                continue;
            for (int c = 0; c < 3; ++c) {
                if (i > 0)
                    q[i][c] += lowN[c] * (kReinLift - low);
                if (i + 1 < n - 1)
                    q[i + 1][c] += lowN[c] * (kReinLift - low);
            }
            moved = true;
            ++st.lifted;
        }
        if (!moved)
            break;
    }
}
inline float reinLength(float (*q)[3], int n) {
    float l = 0.0f;
    for (int i = 1; i < n; ++i)
        l += dist3(q[i - 1], q[i]);
    return l;
}
// q holds the warm start (or anything, when !warm) with its ends set; `tryCold` also makes the cold lay.
inline void reinLay(float (*q)[3], int n, const float u[3], bool warm, bool tryCold, ReinLayStat& st) {
    st.lifted = st.queries = 0;
    st.cold = false;
    float cold[16][3];
    if (!warm || tryCold) {
        for (int i = 0; i < n; ++i)
            for (int c = 0; c < 3; ++c)
                cold[i][c] = q[0][c] + (q[n - 1][c] - q[0][c]) * static_cast<float>(i) / static_cast<float>(n - 1);
        for (int i = 1; i < n - 1; ++i) {
            const float t = mountBodyRayExit(2, cold[i], u);
            ++st.queries;
            if (t > 0.0f)
                for (int c = 0; c < 3; ++c)
                    cold[i][c] += u[c] * (t + kReinLift);
        }
        float lo[3] = {1e9f, 1e9f, 1e9f}, hi[3] = {-1e9f, -1e9f, -1e9f};
        for (int i = 0; i < n; ++i)
            for (int c = 0; c < 3; ++c)
                lo[c] = std::fmin(lo[c], cold[i][c] - kReinReach - 0.2f),
                hi[c] = std::fmax(hi[c], cold[i][c] + kReinReach + 0.2f);
        mountBodyGrid(2, lo, hi);
        reinLayPasses(cold, n, 2, st);
    }
    if (warm)
        reinLayPasses(q, n, 0, st);
    if (!warm || (tryCold && reinLength(cold, n) < 0.98f * reinLength(q, n))) {
        std::memcpy(q, cold, sizeof(float) * 3 * static_cast<std::size_t>(n));
        st.cold = true;
    }
    st.length = reinLength(q, n);
}

}  // namespace mod_colossus
}  // namespace gamecore
