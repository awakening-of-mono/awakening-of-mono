#pragma once
// The horse's walls round a mod water body,
// in main.cpp's unity build, included at the end of mod_water_backend.h. The game keeps Agro out of its lakes and ponds with
// walls of the word ETC_HORSE_ONLY_STOP standing in the ground's collision along each water's edge: of the 2,701 such
// wall triangles over the retail ground's water, 1,960 stand where the ground meets the surface, the small pond beside
// Beach Episode's among them. Her slide collision stops at them; the player's, the camera's and the arrows' judges skip
// them. A mod body gets the same: once the ground under it answers, the ground is sampled over its area, the line
// where it meets the surface inside the area traced, and a static collision of upright walls along that line, in the
// game's own form (one compact group under a BSP tree) and word, placed and filed in the collision lists of the ground
// under it. Taken away with the body, or when its ground goes; traced again when another ground comes to lie under it.
// No ported body changes.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace gamecore {
namespace mod_water {

namespace ma = ::gamecore::mod_arena;
namespace mt = ::gamecore::mod_terrain;

// ETC 4, ETC_HORSE_ONLY_STOP, every other field 0: the word of 2,437 of the game's 2,701 horse walls over water.
inline constexpr std::uint64_t kHorseWallWord = 0x200000000ull;
// The walls rise this far over the surface (the game's: 10 or more over 90 % of those over water) and reach this far
// under the lower of the surface and the ground at each end.
inline constexpr float kHorseWallTop = 10.0f, kHorseWallFoot = 1.5f;
inline constexpr int kHorseWallMaxTris = 8000;

struct HorseWall {
    std::uint32_t serial = 0;  // the body's
    std::uint32_t mem = 0, memSize = 0;
    std::uint32_t place = 0;  // placeLayout's rows
    std::uint32_t obj = 0;
    std::uint32_t ground = 0;  // mainGround when it was traced
    int nextTry = 0;
    int segments = 0;
    bool refusalLogged = false;
};
struct HorseWalls {
    std::vector<HorseWall> walls;
    std::vector<std::pair<std::uint32_t, std::uint32_t>> freeMem;  // (address, size)
    std::vector<std::uint32_t> freePlace;
    int tick = 0;
};
inline HorseWalls& hw() {
    static HorseWalls h;
    return h;
}
inline bool isHorseWall(std::uint32_t obj) {
    for (const HorseWall& w : hw().walls)
        if (w.obj == obj && obj != 0)
            return true;
    return false;
}

// The highest surface of the horse's collision list a ray from (x, from, z) straight down 1000 meets: characters and
// the host's walls left out. False with none.
inline bool groundUnder(float x, float from, float z, float& y, std::uint32_t* hitObj = nullptr) {
    bool found = false;
    std::int32_t last = 0;
    alignas(16) const float a[4] = {x, from, z, 1.0f};
    alignas(16) float b[4] = {x, from - 1000.0f, z, 1.0f};
    for (std::int32_t o = ::kernel::isysGroupForFirst(ma::coliList(2)); o != 0; o = ::kernel::isysGroupForNext(o)) {
        last = o;
        const std::uint32_t uo = static_cast<std::uint32_t>(o);
        if (::manager::GetCharacterClass(ps2ptr<std::uint8_t>(uo)) != nullptr || isHorseWall(uo))
            continue;
        alignas(16) std::uint8_t res[0x50] = {};
        if (::manager::ClipCollisionDirectCallBackOneObj(res, a, b, static_cast<unsigned long long>(uo), 0, 0, 0, 0) !=
            0) {
            float hy = 0;
            std::memcpy(&hy, res + 0x44, 4);
            if (!found || hy > y) {
                y = hy;
                if (hitObj != nullptr)
                    *hitObj = uo;
            }
            found = true;
        }
    }
    if (last != 0)
        ::kernel::isysGroupForExit(last);
    return found;
}

// ------------------------------------------------ the collision, as tools/encode_mod_assets.py's encode_clb_static

struct WallMesh {
    std::vector<std::array<float, 3>> verts;
    std::vector<std::array<int, 3>> tris;
};

inline float r32(double v) {
    return static_cast<float>(v);
}

// A leaf's count is one byte.
inline constexpr std::size_t kBspLeafMax = 255;
// An axis-aligned BSP over the triangles: a triangle goes into every leaf whose cell its box touches.
struct Bsp {
    struct Node {
        float plane;
        int axis, lo, hi;
        bool loLeaf, hiLeaf;
    };
    std::vector<Node> nodes;
    std::vector<std::vector<std::uint16_t>> leaves;
};
inline std::pair<bool, int> bspMake(Bsp& t, const std::vector<std::array<float, 6>>& box, std::vector<int> ids,
                                    std::array<float, 3> lo, std::array<float, 3> hi, int depth) {
    auto leaf = [&](const std::vector<int>& v) {
        std::vector<std::uint16_t> l(v.begin(), v.end());
        std::sort(l.begin(), l.end());
        t.leaves.push_back(std::move(l));
        return std::make_pair(true, static_cast<int>(t.leaves.size()) - 1);
    };
    if (ids.size() <= 16 || depth >= 24)
        return leaf(ids);
    std::array<int, 3> axes = {0, 1, 2};
    std::stable_sort(axes.begin(), axes.end(), [&](int p, int q) { return hi[p] - lo[p] > hi[q] - lo[q]; });
    int ax = -1;
    float pl = 0;
    std::vector<int> a, b;
    for (const int k : axes) {
        std::vector<float> cs;
        for (int i : ids)
            cs.push_back((box[i][k] + box[i][3 + k]) * 0.5f);
        std::nth_element(cs.begin(), cs.begin() + cs.size() / 2, cs.end());
        const float ext = hi[k] - lo[k];
        pl = std::min(std::max(cs[cs.size() / 2], lo[k] + ext * 0.05f), hi[k] - ext * 0.05f);
        a.clear();
        b.clear();
        for (int i : ids) {
            if (box[i][k] <= pl)
                a.push_back(i);
            if (box[i][3 + k] >= pl)
                b.push_back(i);
        }
        if (std::max(a.size(), b.size()) < ids.size() && ext > 1e-4f) {
            ax = k;
            break;
        }
        // upright walls all span a cell taller than it is wide: the next axis, once they are too many for a leaf
        if (ids.size() <= kBspLeafMax)
            break;
    }
    if (ax < 0)
        return leaf(ids);
    const int me = static_cast<int>(t.nodes.size());
    t.nodes.push_back({});
    std::array<float, 3> ahi = hi, blo = lo;
    ahi[ax] = pl;
    blo[ax] = pl;
    const auto l = bspMake(t, box, std::move(a), lo, ahi, depth + 1);
    const auto h = bspMake(t, box, std::move(b), blo, hi, depth + 1);
    t.nodes[me] = {pl, ax, l.second, h.second, l.first, h.first};
    return {false, me};
}

inline std::uint32_t alignUp(std::uint32_t v, std::uint32_t a) {
    return (v + a - 1) & ~(a - 1);
}
// The collision written at `base` (game memory, `capacity` bytes): a LayoutCollisionData whose +0x20 is the header.
// -> its address, 0 when it cannot be (`why`); `used` the bytes.
inline std::uint32_t encodeWall(const WallMesh& m, std::uint32_t base, std::uint32_t capacity, std::uint32_t& used,
                                std::string& why) {
    const std::size_t nv = m.verts.size(), nt = m.tris.size();
    float lo[3], hi[3];
    for (int k = 0; k < 3; ++k) {
        lo[k] = hi[k] = m.verts[0][k];
        for (const auto& v : m.verts) {
            lo[k] = std::min(lo[k], v[k]);
            hi[k] = std::max(hi[k], v[k]);
        }
    }
    float off[3], sc[3];
    for (int k = 0; k < 3; ++k) {
        off[k] = r32((static_cast<double>(lo[k]) + hi[k]) / 2);
        sc[k] = r32(std::max((static_cast<double>(hi[k]) - lo[k]) / 2, 1e-6) * 32768.0 / 32767.0);
    }
    const float sw = r32(2.0 * (static_cast<double>(sc[0]) + sc[1] + sc[2]));
    std::vector<std::array<std::int16_t, 3>> q(nv);
    std::vector<std::array<float, 3>> dec(nv);
    for (std::size_t i = 0; i < nv; ++i)
        for (int k = 0; k < 3; ++k) {
            const double r = std::round((m.verts[i][k] - off[k]) / sc[k] * 32768.0);
            q[i][k] = static_cast<std::int16_t>(std::max(-32767.0, std::min(32767.0, r)));
            dec[i][k] = r32(static_cast<double>(r32(q[i][k] / 32768.0 * sc[k])) + off[k]);
        }
    // neighbours across shared edges (edge e runs from corner e to e + 1)
    std::map<std::pair<int, int>, int> owner;
    for (std::size_t t = 0; t < nt; ++t)
        for (int e = 0; e < 3; ++e)
            owner.emplace(std::make_pair(m.tris[t][e], m.tris[t][(e + 1) % 3]), static_cast<int>(t));
    std::vector<std::array<float, 6>> box(nt);
    for (std::size_t t = 0; t < nt; ++t)
        for (int k = 0; k < 3; ++k) {
            box[t][k] = std::min({dec[m.tris[t][0]][k], dec[m.tris[t][1]][k], dec[m.tris[t][2]][k]});
            box[t][3 + k] = std::max({dec[m.tris[t][0]][k], dec[m.tris[t][1]][k], dec[m.tris[t][2]][k]});
        }
    Bsp tree;
    std::vector<int> all(nt);
    for (std::size_t t = 0; t < nt; ++t)
        all[t] = static_cast<int>(t);
    std::array<float, 3> blo{}, bhi{};
    for (int k = 0; k < 3; ++k) {
        blo[k] = lo[k];
        bhi[k] = hi[k];
    }
    auto root = bspMake(tree, box, all, blo, bhi, 0);
    if (root.first) {  // the walkers start at a node: one plane through the middle, the same surfaces both sides
        int ax = 0;
        for (int k = 1; k < 3; ++k)
            if (hi[k] - lo[k] > hi[ax] - lo[ax])
                ax = k;
        tree.leaves.push_back(tree.leaves[root.second]);
        tree.nodes.push_back({r32((static_cast<double>(lo[ax]) + hi[ax]) / 2), ax, root.second,
                              static_cast<int>(tree.leaves.size()) - 1, true, true});
        root = {false, static_cast<int>(tree.nodes.size()) - 1};
    }
    for (const auto& l : tree.leaves)
        if (l.size() > kBspLeafMax) {
            why = "a leaf of " + std::to_string(l.size()) + " triangles, at most " + std::to_string(kBspLeafMax);
            return 0;
        }
    std::size_t leafRefs = 0;
    for (const auto& l : tree.leaves)
        leafRefs += l.size();
    // the layout, as encode_clb_static's .rodata (absolute addresses here)
    std::uint32_t o = 0;
    const std::uint32_t lcd = o;
    o += 0x40;
    const std::uint32_t comp = o;
    o += 32;
    const std::uint32_t va = o;
    o += static_cast<std::uint32_t>(6 * nv);
    o = alignUp(o, 2);
    const std::uint32_t ba = o;
    o += static_cast<std::uint32_t>(8 * nt);
    o = alignUp(o, 4);
    const std::uint32_t sa = o;
    o += static_cast<std::uint32_t>(0x14 * nt);
    o = alignUp(o, 4);
    const std::uint32_t gt = o;
    o += 0x90;
    o = alignUp(o, 8);
    const std::uint32_t att = o;
    o += 16;
    const std::uint32_t ld = o;
    o += static_cast<std::uint32_t>(2 * leafRefs);
    o = alignUp(o, 4);
    const std::uint32_t lv = o;
    o += static_cast<std::uint32_t>(4 * tree.leaves.size());
    const std::uint32_t nd = o;
    o += static_cast<std::uint32_t>(8 * tree.nodes.size());
    const std::uint32_t tr = o;
    o += 32;
    o = alignUp(o, 16);
    const std::uint32_t hdr = o;
    o += 0x48;
    used = alignUp(o, 16);
    if (used > capacity) {
        why = std::to_string(used) + " bytes do not fit in " + std::to_string(capacity);
        return 0;
    }
    std::uint8_t* const p = ps2ptr<std::uint8_t>(base);
    std::memset(p, 0, used);
    auto w32 = [&](std::uint32_t at, std::uint32_t v) { std::memcpy(p + at, &v, 4); };
    auto wf = [&](std::uint32_t at, float v) { std::memcpy(p + at, &v, 4); };
    auto w16 = [&](std::uint32_t at, std::uint16_t v) { std::memcpy(p + at, &v, 2); };
    for (int k = 0; k < 3; ++k) {
        wf(comp + 4 * k, off[k]);
        wf(comp + 16 + 4 * k, sc[k]);
    }
    wf(comp + 28, sw);
    for (std::size_t i = 0; i < nv; ++i)
        std::memcpy(p + va + 6 * i, q[i].data(), 6);
    for (std::size_t t = 0; t < nt; ++t) {
        float cen[3], cd[3];
        std::int16_t cq[3];
        float r = 0;
        for (int k = 0; k < 3; ++k) {
            cen[k] = (dec[m.tris[t][0]][k] + dec[m.tris[t][1]][k] + dec[m.tris[t][2]][k]) / 3.0f;
            cq[k] = static_cast<std::int16_t>(
                std::max(-32767.0, std::min(32767.0, std::round((cen[k] - off[k]) / sc[k] * 32768.0))));
            cd[k] = r32(cq[k] / 32768.0 * sc[k]) + off[k];
        }
        for (int c = 0; c < 3; ++c) {
            const auto& v = dec[m.tris[t][c]];
            r = std::max(r, std::sqrt((v[0] - cd[0]) * (v[0] - cd[0]) + (v[1] - cd[1]) * (v[1] - cd[1]) +
                                      (v[2] - cd[2]) * (v[2] - cd[2])));
        }
        const double rq = std::min(65535.0, std::ceil(r / sw * 65536.0) + 2);
        std::memcpy(p + ba + 8 * t, cq, 6);
        w16(static_cast<std::uint32_t>(ba + 8 * t + 6), static_cast<std::uint16_t>(rq));
        const std::uint32_t s = static_cast<std::uint32_t>(sa + 0x14 * t);
        w16(s, 0);  // the attribute index: the one word
        for (int c = 0; c < 3; ++c)
            w16(s + 2 + 2 * c, static_cast<std::uint16_t>(m.tris[t][c]));
        for (int e = 0; e < 3; ++e) {
            const auto nb = owner.find(std::make_pair(m.tris[t][(e + 1) % 3], m.tris[t][e]));
            w16(s + 8 + 4 * e, nb == owner.end() ? 0x8000 : 0);
            w16(s + 10 + 4 * e, nb == owner.end() ? 0xFFFF : static_cast<std::uint16_t>(nb->second));
        }
    }
    float grad = 0;
    for (const auto& v : dec)
        grad = std::max(grad, std::sqrt((v[0] - off[0]) * (v[0] - off[0]) + (v[1] - off[1]) * (v[1] - off[1]) +
                                        (v[2] - off[2]) * (v[2] - off[2])));
    w32(gt + 0x00, static_cast<std::uint32_t>(nv));
    w32(gt + 0x04, base + va);
    p[gt + 0x08] = 1;  // compact
    p[gt + 0x09] = 1;  // short
    w32(gt + 0x0C, base + comp);
    w32(gt + 0x10, static_cast<std::uint32_t>(nt));
    w32(gt + 0x14, base + sa);
    w32(gt + 0x18, base + ba);
    wf(gt + 0x1C, grad);
    for (int k = 0; k < 3; ++k)
        wf(gt + 0x20 + 4 * k, off[k]);
    wf(gt + 0x2C, 1.0f);
    w32(gt + 0x54, base + gt);
    w32(gt + 0x58, base + sa);
    wf(gt + 0x6C, 1.0f);
    std::memcpy(p + att, &kHorseWallWord, 8);
    std::uint32_t first = 0;
    for (std::size_t i = 0; i < tree.leaves.size(); ++i) {
        const auto& l = tree.leaves[i];
        std::memcpy(p + ld + 2 * first, l.data(), 2 * l.size());
        w32(static_cast<std::uint32_t>(lv + 4 * i), static_cast<std::uint32_t>(l.size()) | (first << 8));
        first += static_cast<std::uint32_t>(l.size());
    }
    for (std::size_t i = 0; i < tree.nodes.size(); ++i) {
        const Bsp::Node& n = tree.nodes[i];
        wf(static_cast<std::uint32_t>(nd + 8 * i), n.plane);
        w32(static_cast<std::uint32_t>(nd + 8 * i + 4),
            static_cast<std::uint32_t>(n.axis) | static_cast<std::uint32_t>(n.lo) << 2 |
                static_cast<std::uint32_t>(n.loLeaf ? 1 : 0) << 16 | static_cast<std::uint32_t>(n.hi) << 17 |
                static_cast<std::uint32_t>(n.hiLeaf ? 1 : 0) << 31);
    }
    w32(tr + 0x0, base + ld);
    w32(tr + 0x4, base + lv);
    w32(tr + 0x8, base + nd);
    w32(tr + 0xC, static_cast<std::uint32_t>(root.second));
    const float hrad = std::sqrt(off[0] * off[0] + off[1] * off[1] + off[2] * off[2]) + grad;
    w32(hdr + 0x00, 5);
    w32(hdr + 0x04, 1);
    w32(hdr + 0x08, base + gt);
    w32(hdr + 0x14, base + att);
    w32(hdr + 0x18, base + att);
    w32(hdr + 0x1C, base + tr);
    wf(hdr + 0x2C, hrad);
    w32(hdr + 0x30, 1);
    w32(hdr + 0x34, base + att);
    w32(lcd + 0x20, base + hdr);
    return base + lcd;
}

// ------------------------------------------------ the line where the ground meets the surface

// The walls of body b: its area's bounding box (and a step round it) sampled for the ground on a grid, the depth
// (surface - ground, negative over dry ground, -1 outside the area) traced at 0 (marching squares), each crossing of
// the area's edge put on the edge. Each segment of the line is an upright quad facing the dry side.
inline bool traceWalls(const WaterBody& b, WallMesh& mesh, std::uint32_t& groundObj, int& segments, int& samples,
                       int& wet, float& step) {
    float cx = 0, cz = 0, sx = 0, sz = 0;
    ::kernel::platform::waterBodyBounds(b, cx, cz, sx, sz);
    step = std::min(4.0f, std::max(0.5f, std::max(sx, sz) / 40.0f));
    const float x0 = cx - sx * 0.5f - step, z0 = cz - sz * 0.5f - step;
    const int nx = static_cast<int>(std::ceil((sx + 2 * step) / step)) + 1;
    const int nz = static_cast<int>(std::ceil((sz + 2 * step) / step)) + 1;
    if (nx * nz > 40000)
        return false;
    std::vector<float> d(static_cast<std::size_t>(nx * nz), -1.0f), g(static_cast<std::size_t>(nx * nz), b.y);
    std::vector<std::uint8_t> in(static_cast<std::size_t>(nx * nz), 0);
    std::vector<std::uint32_t> on(static_cast<std::size_t>(nx * nz), 0);
    std::map<std::uint32_t, int> hits;
    samples = wet = 0;
    for (int j = 0; j < nz; ++j)
        for (int i = 0; i < nx; ++i) {
            const float x = x0 + i * step, z = z0 + j * step;
            const std::size_t k = static_cast<std::size_t>(j * nx + i);
            float y = 0;
            std::uint32_t o = 0;
            const bool hit = groundUnder(x, b.y + 3.0f, z, y, &o);
            if (hit) {
                g[k] = y;
                on[k] = o;
            }
            if (!::kernel::platform::waterBodyHolds(b, x, z))
                continue;
            in[k] = 1;
            ++samples;
            // no ground within 3 over the surface: dry, the ground higher than the ray's start
            d[k] = hit ? b.y - y : -3.0f;
            if (d[k] > 0) {
                ++wet;
                ++hits[o];
            }
        }
    groundObj = 0;
    int best = 0;
    for (const auto& h : hits)
        if (h.second > best) {
            best = h.second;
            groundObj = h.first;
        }
    // The body's own ground stands over the ray's start (a bank higher than 3 at the area's edge), and the ray met
    // something under all of it (the world's floor): dry, with no foot down there.
    float lowest = b.y;
    for (std::size_t k = 0; k < on.size(); ++k)
        if (on[k] == groundObj)
            lowest = std::min(lowest, g[k]);
    for (std::size_t k = 0; k < on.size(); ++k) {
        if (on[k] == 0 || on[k] == groundObj || g[k] >= lowest)
            continue;
        float y = 0;
        std::uint32_t o = 0;
        if (!groundUnder(x0 + static_cast<float>(k % nx) * step, b.y + 200.0f, z0 + static_cast<float>(k / nx) * step,
                         y, &o) ||
            o != groundObj || y <= b.y + 3.0f)
            continue;
        g[k] = y;
        if (d[k] > 0)
            --wet;
        if (in[k])
            d[k] = -3.0f;
    }
    if (wet == 0)
        return false;
    // a crossing on the grid edge from node a to node c, kept by the edge so neighbouring cells share it
    std::map<std::pair<std::size_t, std::size_t>, int> crossing;
    std::vector<std::array<float, 3>> pts;  // x, z, ground there
    auto cross = [&](std::size_t a, std::size_t c) {
        const auto key = std::make_pair(std::min(a, c), std::max(a, c));
        const auto it = crossing.find(key);
        if (it != crossing.end())
            return it->second;
        const float ax = x0 + static_cast<float>(a % nx) * step, az = z0 + static_cast<float>(a / nx) * step;
        const float bx = x0 + static_cast<float>(c % nx) * step, bz = z0 + static_cast<float>(c / nx) * step;
        float t = 0.5f;
        if (in[a] && in[c]) {
            t = d[a] / (d[a] - d[c]);
        } else {
            // the area's edge between them: bisect waterBodyHolds from the inside node
            const bool aIn = in[a] != 0;
            float lo = 0, hi = 1;
            for (int n = 0; n < 16; ++n) {
                const float m = (lo + hi) * 0.5f;
                const bool holds = ::kernel::platform::waterBodyHolds(b, ax + (bx - ax) * m, az + (bz - az) * m);
                if (holds == aIn)
                    lo = m;
                else
                    hi = m;
            }
            t = (lo + hi) * 0.5f;
        }
        t = std::min(1.0f, std::max(0.0f, t));
        pts.push_back({ax + (bx - ax) * t, az + (bz - az) * t, std::min(g[a], g[c])});
        const int id = static_cast<int>(pts.size()) - 1;
        crossing.emplace(key, id);
        return id;
    };
    std::vector<std::pair<int, int>> segs;
    std::vector<std::array<float, 2>> wetAt;  // a wet corner beside each segment
    for (int j = 0; j + 1 < nz; ++j)
        for (int i = 0; i + 1 < nx; ++i) {
            const std::size_t c[4] = {static_cast<std::size_t>(j * nx + i), static_cast<std::size_t>(j * nx + i + 1),
                                      static_cast<std::size_t>((j + 1) * nx + i + 1),
                                      static_cast<std::size_t>((j + 1) * nx + i)};
            int mask = 0;
            for (int k = 0; k < 4; ++k)
                if (d[c[k]] > 0)
                    mask |= 1 << k;
            if (mask == 0 || mask == 15)
                continue;
            // the cell's edges with a crossing, in order round it
            std::vector<int> e;
            for (int k = 0; k < 4; ++k)
                if (((mask >> k) & 1) != ((mask >> ((k + 1) % 4)) & 1))
                    e.push_back(cross(c[k], c[(k + 1) % 4]));
            int wk = 0;
            while (((mask >> wk) & 1) == 0)
                ++wk;
            const float wx = x0 + static_cast<float>(c[wk] % nx) * step,
                        wz = z0 + static_cast<float>(c[wk] / nx) * step;
            if (e.size() == 2) {
                segs.push_back({e[0], e[1]});
                wetAt.push_back({wx, wz});
            } else if (e.size() == 4) {
                // a saddle: two segments, each cutting off the corner between its two edges
                for (int s = 0; s < 2; ++s) {
                    int k = 2 * s + 1;
                    if (((mask >> k) & 1) == 0)
                        k = (k + 1) % 4;
                    segs.push_back({e[2 * s], e[2 * s + 1]});
                    wetAt.push_back(
                        {x0 + static_cast<float>(c[k] % nx) * step, z0 + static_cast<float>(c[k] / nx) * step});
                }
            }
        }
    segments = static_cast<int>(segs.size());
    if (segs.empty() || segs.size() * 2 > static_cast<std::size_t>(kHorseWallMaxTris))
        return false;
    // two vertices a point: its foot and its top
    mesh.verts.clear();
    mesh.tris.clear();
    for (const auto& p : pts) {
        mesh.verts.push_back({p[0], std::min(b.y, p[2]) - kHorseWallFoot, p[1]});
        mesh.verts.push_back({p[0], b.y + kHorseWallTop, p[1]});
    }
    for (std::size_t s = 0; s < segs.size(); ++s) {
        int a = segs[s].first, c = segs[s].second;
        if (a == c)
            continue;
        // the face's normal is (-dz, 0, dx) for a -> c: turned to the dry side
        const float dx = pts[c][0] - pts[a][0], dz = pts[c][1] - pts[a][1];
        const float mx = (pts[a][0] + pts[c][0]) * 0.5f, mz = (pts[a][1] + pts[c][1]) * 0.5f;
        if ((-dz) * (wetAt[s][0] - mx) + dx * (wetAt[s][1] - mz) > 0)
            std::swap(a, c);
        mesh.tris.push_back({2 * a, 2 * c, 2 * c + 1});
        mesh.tris.push_back({2 * a, 2 * c + 1, 2 * a + 1});
    }
    return !mesh.tris.empty();
}

// ------------------------------------------------ the object

inline void wallRelease(HorseWall& w) {
    if (w.obj != 0) {
        std::uint32_t joined = 0;
        mt::unplaceLayout(w.place, w.obj, joined);
    }
    if (w.mem != 0)
        hw().freeMem.push_back({w.mem, w.memSize});
    if (w.place != 0)
        hw().freePlace.push_back(w.place);
    w.mem = w.memSize = w.place = w.obj = 0;
}
inline std::uint32_t takeMem(std::uint32_t size, std::uint32_t& got) {
    auto& f = hw().freeMem;
    for (auto it = f.begin(); it != f.end(); ++it)
        if (it->second >= size) {
            const std::uint32_t a = it->first;
            got = it->second;
            f.erase(it);
            return a;
        }
    got = alignUp(size, 0x1000);
    return static_cast<std::uint32_t>(::kernel::ps2mem::createPartition(got, 0x40));
}

// The rows over the encoded collision: a ColObjDef (its lists `lists`) under a host SheetHeader, a LayoutObjDef with
// no model whose collision entry refers to it, placed at the world's origin unturned (the walls are world positions).
inline constexpr std::uint32_t kRows = 0x200;
inline bool buildWall(const WaterBody& b, HorseWall& w) {
    WallMesh mesh;
    std::uint32_t groundObj = 0;
    int segments = 0, samples = 0, wet = 0;
    float step = 0;
    if (!traceWalls(b, mesh, groundObj, segments, samples, wet, step))
        return false;
    // the collision lists of the ground the most wet samples stand on, and the horse's
    std::uint32_t lists = 1u << 2;
    for (int i = 0; i < 16; ++i)
        if (groundObj != 0 && ma::inList(groundObj, ma::coliList(i)))
            lists |= 1u << i;
    std::int16_t depth = 0;
    if (const ::manager::LayoutClass* const glc = mc::lcOf(groundObj))
        if (glc->collisionEntry.addr != 0)
            depth = ps2ptr<const ::manager::ColObjDef>(glc->collisionEntry.addr)->collisionDepth;
    const std::uint32_t need =
        kRows + static_cast<std::uint32_t>(0x200 + mesh.verts.size() * 6 + mesh.tris.size() * 0x40);
    std::uint32_t got = 0;
    const std::uint32_t mem = takeMem(need, got);
    if (mem == 0)
        return false;
    std::uint32_t used = 0;
    std::string why;
    const std::uint32_t lcd = encodeWall(mesh, mem + kRows, got - kRows, used, why);
    if (lcd == 0) {
        if (!w.refusalLogged)
            std::fprintf(stderr, "[water] %s/%s: NO horse walls, %d segments not encoded: %s\n", b.owner.c_str(),
                         b.name.c_str(), segments, why.c_str());
        w.refusalLogged = true;
        hw().freeMem.push_back({mem, got});
        return false;
    }
    std::memset(ps2ptr<std::uint8_t>(mem), 0, kRows);
    const std::uint32_t slot = mem, name = mem + 0x10, colSheet = mem + 0x40, colType = mem + 0x80, colRec = mem + 0xC0,
                        defSheet = mem + 0x120, defRow = mem + 0x160;
    std::snprintf(ps2ptr<char>(name), 0x30, "col/aom_water_horse_wall.clb");
    ps2ptr<::kernel::SheetType>(colType)->recordSize = sizeof(::manager::ColObjDef);
    ::kernel::SheetHeader* const cs = ps2ptr<::kernel::SheetHeader>(colSheet);
    cs->type.addr = colType;
    cs->count = 1;
    cs->dataAdrs = colRec;
    mc::wr(slot, colSheet);
    ::manager::ColObjDef* const cd = ps2ptr<::manager::ColObjDef>(colRec);
    cd->fileName = name;
    mc::wr(colRec + 8u, lcd);  // the loaded collision (LayoutObjSheetRec::resource)
    cd->collisionDepth = depth;
    for (int i = 0; i < 16; ++i)
        cd->groupEnable[i] = static_cast<std::int32_t>((lists >> i) & 1u);
    ::kernel::SheetHeader* const ds = ps2ptr<::kernel::SheetHeader>(defSheet);
    ds->type.addr = ma::symbolValue("_LayoutObjDef");
    ds->count = 1;
    ds->dataAdrs = defRow;
    ::manager::LayoutObjDef* const def = ps2ptr<::manager::LayoutObjDef>(defRow);
    def->name = name;
    def->collisionEntryRef = ma::backRef(defRow + offsetof(::manager::LayoutObjDef, collisionEntryRef), slot, 0);
    if (ds->type.addr == 0) {
        hw().freeMem.push_back({mem, got});
        std::fprintf(stderr, "[water] %s/%s: horse walls: no _LayoutObjDef type\n", b.owner.c_str(), b.name.c_str());
        return false;
    }
    const float origin[3] = {0, 0, 0};
    if (w.place == 0 && !hw().freePlace.empty()) {
        w.place = hw().freePlace.back();
        hw().freePlace.pop_back();
    }
    w.obj = mt::placeLayout(w.place, defSheet, 0, origin, 0.0f);
    w.mem = mem;
    w.memSize = got;
    w.segments = segments;
    const ::manager::LayoutClass* const lc = mc::lcOf(w.obj);
    std::fprintf(stderr,
                 "[water] %s/%s: horse walls along the water's edge: %d segments (grid %.2f, %d samples in the area, "
                 "%d wet), %zu triangles, %zu vertices, %u bytes; lists 0x%04x (the ground's, obj 0x%08x, and the "
                 "horse's); obj 0x%08x%s\n",
                 b.owner.c_str(), b.name.c_str(), segments, step, samples, wet, mesh.tris.size(), mesh.verts.size(),
                 used, lists, groundObj, w.obj,
                 w.obj == 0                                                           ? ": NOT PLACED"
                 : lc == nullptr || static_cast<std::int32_t>(lc->collisionWork) <= 0 ? ": no collision work"
                                                                                      : "");
    if (w.obj == 0) {
        wallRelease(w);
        return false;
    }
    return true;
}

// Each tick (the colossus host's events): a wall for each body, built once someone is near and its ground answers,
// dropped with the body or when its ground goes (streamed out), and built again when it is back.
inline bool groundAround(const WaterBody& b) {
    float cx = 0, cz = 0, sx = 0, sz = 0;
    ::kernel::platform::waterBodyBounds(b, cx, cz, sx, sz);
    const float at[5][2] = {{0, 0}, {-0.25f, -0.25f}, {0.25f, -0.25f}, {-0.25f, 0.25f}, {0.25f, 0.25f}};
    for (const auto& a : at) {
        float y = 0;
        if (groundUnder(cx + a[0] * sx, b.y + 200.0f, cz + a[1] * sz, y))
            return true;
    }
    return false;
}
// The object that answers under more than half of a 7 x 7 grid over the body's area, 0 when none does. The rays start
// where traceWalls' do.
inline std::uint32_t mainGround(const WaterBody& b) {
    float cx = 0, cz = 0, sx = 0, sz = 0;
    ::kernel::platform::waterBodyBounds(b, cx, cz, sx, sz);
    std::map<std::uint32_t, int> hits;
    int total = 0;
    for (int j = 0; j < 7; ++j)
        for (int i = 0; i < 7; ++i) {
            const float x = cx + sx * (static_cast<float>(i + 1) / 8.0f - 0.5f);
            const float z = cz + sz * (static_cast<float>(j + 1) / 8.0f - 0.5f);
            float y = 0;
            std::uint32_t o = 0;
            if (!::kernel::platform::waterBodyHolds(b, x, z) || !groundUnder(x, b.y + 3.0f, z, y, &o))
                continue;
            ++total;
            ++hits[o];
        }
    for (const auto& h : hits)
        if (h.second * 2 > total)
            return h.first;
    return 0;
}
inline bool someoneNear(const WaterBody& b) {
    float cx = 0, cz = 0, sx = 0, sz = 0;
    ::kernel::platform::waterBodyBounds(b, cx, cz, sx, sz);
    const float reach = 300.0f + 0.5f * std::max(sx, sz);
    for (const std::uint32_t o : {mc::playerObj(), ma::agroObj()}) {
        float p[3];
        if (o != 0 && mc::posOf(o, p) && (p[0] - cx) * (p[0] - cx) + (p[2] - cz) * (p[2] - cz) < reach * reach)
            return true;
    }
    return false;
}
inline void horseWallStep() {
    HorseWalls& h = hw();
    ++h.tick;
    if (h.walls.empty() && wat().bodies.empty())
        return;
    for (auto it = h.walls.begin(); it != h.walls.end();) {
        const std::uint32_t serial = it->serial;
        const bool alive = std::any_of(wat().bodies.begin(), wat().bodies.end(),
                                       [&](const WaterBody& b) { return b.serial == serial; });
        if (alive) {
            ++it;
            continue;
        }
        if (it->obj != 0)
            std::fprintf(stderr, "[water] the horse walls of body %u removed with it\n", serial);
        wallRelease(*it);
        it = h.walls.erase(it);
    }
    for (const WaterBody& b : wat().bodies) {
        auto w = std::find_if(h.walls.begin(), h.walls.end(), [&](const HorseWall& x) { return x.serial == b.serial; });
        if (w == h.walls.end()) {
            HorseWall n;
            n.serial = b.serial;
            n.nextTry = h.tick;
            h.walls.push_back(n);
            w = h.walls.end() - 1;
        }
        if (h.tick < w->nextTry)
            continue;
        w->nextTry = h.tick + 120;
        if (w->obj != 0) {
            if (!groundAround(b)) {
                std::fprintf(stderr, "[water] %s/%s: horse walls removed, the ground under the body went\n",
                             b.owner.c_str(), b.name.c_str());
                wallRelease(*w);
                continue;
            }
            // The world's floor answers before a dug chip's ground is in the horse's list: a wall traced on it runs
            // along the area's edge, not the water's.
            const std::uint32_t ground = someoneNear(b) ? mainGround(b) : 0;
            if (ground == 0 || ground == w->ground)
                continue;
            std::fprintf(stderr, "[water] %s/%s: horse walls traced again, the ground under the body is another\n",
                         b.owner.c_str(), b.name.c_str());
            wallRelease(*w);
        }
        if (someoneNear(b) && groundAround(b) && buildWall(b, *w))
            w->ground = mainGround(b);
    }
}

}  // namespace mod_water

namespace mod_colossus {
inline void waterStep() {
    ::gamecore::mod_water::horseWallStep();
}
}  // namespace mod_colossus
}  // namespace gamecore
