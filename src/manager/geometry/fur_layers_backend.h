#pragma once
// fur_layers (PC): a colossus's fur is three copies of its skin, each moved further out along the normals, with one
// strand pattern in three textures whose alpha thins outward. Seen along the skin the three read as stacked sheets.
// Here each shell also draws thin sheets between it and the shell below: positions, colours and texels in between.
#include <array>
#include <map>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <unordered_map>
#include <vector>
#include <bgfx/bgfx.h>
#include "../asset/model_renderer.h"

namespace manager {

// A shell's texture and its partner's in one, where the colours of each lie on a line: r and b the places on the two
// lines, g and a the two alphas.
struct FurPack {
    bgfx::TextureHandle h = BGFX_INVALID_HANDLE;
    std::vector<uint8_t> clut[2];  // those it was made from, or seen last and not made
    bool genMips = false, tried = false;
    float u[16] = {};  // u_furPack: the shell's colour at 0, the way to that at 1, the partner's two
    FurPack() = default;
    FurPack(const FurPack&) = delete;
    FurPack& operator=(const FurPack&) = delete;
    ~FurPack() {
        if (bgfx::isValid(h))
            bgfx::destroy(h);
    }
};

// A weak point's mark under a fur: rows from the rest pose to its S, T and depth (u_furSigil in modelfur_main.sh).
struct FurSigil {
    size_t surface = 0;
    float row[12] = {}, centre[3] = {}, size = 0.0f;
};

// A shell's partner: the shell under it, or for the innermost one the shell over it.
struct FurShell {
    static constexpr size_t kNone = SIZE_MAX;
    static constexpr uint32_t kUnmatched = UINT32_MAX;
    static constexpr int kMaxSheets = 34;
    size_t partner = kNone;
    bool innermost = false;
    float gap = 0.0f;                    // median distance to the partner
    int level = 1;                       // 1: the innermost
    float texels[2] = {128.0f, 128.0f};  // the texture's size
    float rate = 1.0f;          // how many times along V the strand pattern goes in one of the texture (furRate)
    bool read = false;          // the texture was there to read
    std::vector<float> comb;    // per vertex which way along V the fur is combed there, -1 to 1
    std::vector<uint32_t> map;  // per vertex the partner's vertex, kUnmatched: none
    std::shared_ptr<FurPack> pack = std::make_shared<FurPack>();
    std::vector<FurSigil> sigils;
};

#if AOM_DEBUG_TOOLS
// The largest fur shell drawn in sheets and the sheets drawn (harness/fur_probe.h).
struct FurSeen {
    float lo[3] = {}, hi[3] = {};
    size_t vertices = 0;
    unsigned sheets = 0;
};
inline FurSeen& furSeen() {
    static FurSeen s;
    return s;
}
#endif

struct FurSheet {
    float u[16];  // u_fur, see fs_modelfur.sc
};

// Shells of one fur have equal texture coordinates vertex by vertex, in any strip order, and lie a small way apart.
// `out` takes surface a's vertices matched to b's; the gap is signed along a's normals. False: not two shells.
inline bool matchFurShells(const RenderSurface& a, const RenderSurface& b, FurShell& out) {
    // Retail's shells lie 0.011 (leo_A) to 0.23 (yamori_B) apart. Glow and
    // other surfaces lie 0.01 over their base, without a fur texture.
    constexpr float kMaxGap = 1.0f, kMinGap = 0.008f, kMaxMedian = 0.25f, kMinMatched = 0.9f;
    // Shells keep the skin's normals (median dot 0.995 and up); strand cards (minotaur_B_hige) lie as they like, 0.94.
    constexpr float kMinAlike = 0.98f;
    // The smallest shell has 44 vertices; scraps of 4 to 9 match each other by chance.
    constexpr size_t kMinVerts = 24;
    if (!a.furTexture || !b.furTexture)
        return false;
    auto key = [](const MeshVertex& v) {
        const auto q = [](float f) { return static_cast<uint32_t>(std::lround(f * 4096.0f)); };
        return (static_cast<uint64_t>(q(v.u)) << 32) | q(v.v);
    };
    if (a.srcVerts.size() < kMinVerts || b.srcVerts.size() < kMinVerts || a.lod != b.lod)
        return false;
    std::unordered_multimap<uint64_t, uint32_t> at;
    at.reserve(b.srcVerts.size());
    for (uint32_t i = 0; i < b.srcVerts.size(); ++i)
        at.emplace(key(b.srcVerts[i]), i);
    out.map.assign(a.srcVerts.size(), FurShell::kUnmatched);
    std::vector<float> gaps, alike;
    for (size_t i = 0; i < a.srcVerts.size(); ++i) {
        const MeshVertex& v = a.srcVerts[i];
        float best = kMaxGap * kMaxGap, along = 0.0f;
        const auto range = at.equal_range(key(v));
        for (auto it = range.first; it != range.second; ++it) {
            const MeshVertex& w = b.srcVerts[it->second];
            const float x = w.px - v.px, y = w.py - v.py, z = w.pz - v.pz, d2 = x * x + y * y + z * z;
            if (d2 < best) {
                best = d2;
                along = x * v.nx + y * v.ny + z * v.nz;
                out.map[i] = it->second;
            }
        }
        if (out.map[i] == FurShell::kUnmatched)
            continue;
        const MeshVertex& w = b.srcVerts[out.map[i]];
        alike.push_back(v.nx * w.nx + v.ny * w.ny + v.nz * w.nz);
        gaps.push_back(along < 0.0f ? -std::sqrt(best) : std::sqrt(best));
    }
    if (static_cast<float>(gaps.size()) < kMinMatched * static_cast<float>(a.srcVerts.size()))
        return false;
    const auto median = [](std::vector<float>& x) {
        std::nth_element(x.begin(), x.begin() + static_cast<std::ptrdiff_t>(x.size() / 2), x.end());
        return x[x.size() / 2];
    };
    out.gap = median(gaps);
    return median(alike) >= kMinAlike && std::fabs(out.gap) >= kMinGap && std::fabs(out.gap) <= kMaxMedian;
}

// The strands' strokes run along V. Which way the innermost shell's hairs lie over at each vertex: the shell over it,
// `b`, lies sideways of it as well as over it, and `comb` is that side in V, smoothly between the two ways where the
// offset is mostly along U.
inline void furComb(const RenderSurface& a, const RenderSurface& b, FurShell& m, float height) {
    // A choice, in texels of the offset: much less turns a hair about at once, much more leaves combed hairs standing.
    constexpr double kTurnTexels = 2.0;
    constexpr int kRounds = 4;
    struct Sum {
        double v = 0.0, area = 0.0;
    };
    const auto& s = a.srcVerts;
    std::vector<Sum> at(s.size());
    std::vector<int> hand(s.size(), 0);
    for (size_t i = 0; i + 2 < s.size(); ++i) {
        const MeshVertex &p = s[i], &q = s[i + 1], &r = s[i + 2];
        if (q.batchFirst || r.batchFirst)
            continue;
        const float e[3] = {q.px - p.px, q.py - p.py, q.pz - p.pz}, f[3] = {r.px - p.px, r.py - p.py, r.pz - p.pz};
        const float eu = q.u - p.u, ev = q.v - p.v, fu = r.u - p.u, fv = r.v - p.v, det = eu * fv - ev * fu;
        const float n[3] = {e[1] * f[2] - e[2] * f[1], e[2] * f[0] - e[0] * f[2], e[0] * f[1] - e[1] * f[0]};
        const float nn = n[0] * n[0] + n[1] * n[1] + n[2] * n[2];
        if (std::fabs(det) < 1e-7f || nn < 1e-18f)
            continue;
        const float ee = e[0] * e[0] + e[1] * e[1] + e[2] * e[2], ff = f[0] * f[0] + f[1] * f[1] + f[2] * f[2],
                    ef = e[0] * f[0] + e[1] * f[1] + e[2] * f[2], area = std::sqrt(nn);
        // A strip's winding turns with every triangle; the normals tell a mirrored one.
        const int side = (det > 0.0f) == (n[0] * p.nx + n[1] * p.ny + n[2] * p.nz > 0.0f) ? 1 : -1;
        for (size_t k = i; k < i + 3; ++k) {
            if (m.map[k] == FurShell::kUnmatched)
                continue;
            const MeshVertex &x = s[k], &y = b.srcVerts[m.map[k]];
            const float d[3] = {y.px - x.px, y.py - x.py, y.pz - x.pz};
            const float de = d[0] * e[0] + d[1] * e[1] + d[2] * e[2], df = d[0] * f[0] + d[1] * f[1] + d[2] * f[2];
            at[k].v += area * ((de * ff - df * ef) * ev + (df * ee - de * ef) * fv) / nn;
            at[k].area += area;
            hand[k] += side;
        }
    }
    // One value for the copies of a vertex, but not across a seam of mirrored texture coordinates.
    std::map<std::array<long, 6>, size_t> ids;
    std::vector<size_t> id(s.size());
    std::vector<Sum> all;
    for (size_t k = 0; k < s.size(); ++k) {
        const MeshVertex& v = s[k];
        const auto q = [](float x) { return std::lround(x * 4096.0f); };
        const std::array<long, 6> key{q(v.px), q(v.py), q(v.pz),
                                      q(v.u),  q(v.v),  hand[k] > 0 ? 1L : (hand[k] < 0 ? -1L : 0L)};
        id[k] = ids.emplace(key, all.size()).first->second;
        if (id[k] == all.size())
            all.emplace_back();
        all[id[k]].v += at[k].v;
        all[id[k]].area += at[k].area;
    }
    // Then smoothed over the triangles around: a turn within one of them shears the strands into dots.
    for (int round = 0; round < kRounds; ++round) {
        std::vector<Sum> next(all.size());
        for (size_t i = 0; i + 2 < s.size(); ++i) {
            if (s[i + 1].batchFirst || s[i + 2].batchFirst || id[i] == id[i + 1] || id[i + 1] == id[i + 2] ||
                id[i] == id[i + 2])
                continue;
            Sum t;
            for (size_t k = i; k < i + 3; ++k) {
                t.v += all[id[k]].v;
                t.area += all[id[k]].area;
            }
            for (size_t k = i; k < i + 3; ++k) {
                next[id[k]].v += t.v;
                next[id[k]].area += t.area;
            }
        }
        for (size_t k = 0; k < all.size(); ++k)
            if (next[k].area > 0.0)
                all[k] = {next[k].v / next[k].area, 1.0};
            else if (all[k].area > 0.0)
                all[k] = {all[k].v / all[k].area, 1.0};
    }
    m.comb.assign(s.size(), 0.0f);
    for (size_t k = 0; k < s.size(); ++k)
        if (const Sum& w = all[id[k]]; w.area > 0.0) {
            const double v = w.v / w.area * height;
            m.comb[k] = static_cast<float>(v / std::sqrt(v * v + kTurnTexels * kTurnTexels));
        }
}

// How many times along V the strand pattern goes in one of the texture. Twice makes fine hairs finer but chops long
// locks into dashes: only for a fur of small texels, part of which is combed against the rest, so its locks are short.
// Both limits are choices, between minotaur_A (0.0139, 0.18 of its skin) and poseidon_A (0.0149), buddha_A (0.05).
inline float furRate(const RenderSurface& a, const RenderSurface& b, const FurShell& m, float height, float& against) {
    constexpr float kFineTexel = 0.0145f, kAgainst = 0.1f;
    std::vector<std::pair<float, float>> sizes;  // of a texel along V, and the area
    float all = 0.0f, below = 0.0f, up = 0.0f, down = 0.0f;
    const auto& s = a.srcVerts;
    for (size_t i = 0; i + 2 < s.size(); ++i) {
        const MeshVertex &p = s[i], &q = s[i + 1], &r = s[i + 2];
        if (q.batchFirst || r.batchFirst)
            continue;
        const float e[3] = {q.px - p.px, q.py - p.py, q.pz - p.pz}, f[3] = {r.px - p.px, r.py - p.py, r.pz - p.pz};
        const float eu = q.u - p.u, ev = q.v - p.v, fu = r.u - p.u, fv = r.v - p.v, det = eu * fv - ev * fu;
        if (std::fabs(det) < 1e-7f)
            continue;
        const float n[3] = {e[1] * f[2] - e[2] * f[1], e[2] * f[0] - e[0] * f[2], e[0] * f[1] - e[1] * f[0]};
        const float d[3] = {(f[0] * eu - e[0] * fu) / det, (f[1] * eu - e[1] * fu) / det,
                            (f[2] * eu - e[2] * fu) / det};
        const float area = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
        sizes.emplace_back(std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]) / height, area);
        all += area;
        float side = 0.0f;
        for (size_t k = i; k < i + 3; ++k)
            if (m.map[k] != FurShell::kUnmatched) {
                const MeshVertex& o = b.srcVerts[m.map[k]];
                side += (o.px - s[k].px) * d[0] + (o.py - s[k].py) * d[1] + (o.pz - s[k].pz) * d[2];
            }
        (side > 0.0f ? up : down) += area;
    }
    against = all > 0.0f ? std::min(up, down) / all : 0.0f;
    std::sort(sizes.begin(), sizes.end());
    for (const auto& [size, area] : sizes)
        if ((below += area) >= 0.5f * all)
            return size < kFineTexel && against > kAgainst ? 2.0f : 1.0f;
    return 1.0f;
}

// The texture's size, once it is there: a model can be drawn before its first texture request.
inline void furRead(ModelRenderer& mr, size_t i, FurShell& shell) {
    NtoTexture tex;
    if (shell.read || shell.partner == FurShell::kNone || !mr.surfaceTexels(i, tex))
        return;
    shell.texels[0] = static_cast<float>(tex.width);
    shell.texels[1] = static_cast<float>(tex.height);
    shell.read = true;
}

// The marks are cut from the skin's triangles with a nearly flat projection as their S and T, so the plane fitted to one
// gives them for any point of the fur over it. The fit is best where the icon is, near its middle.
inline bool furSigilOf(const RenderSurface& s, FurSigil& out) {
    const auto dot = [](const float* a, const float* b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; };
    const auto cross = [](const float* a, const float* b, float* c) {
        for (int k = 0; k < 3; ++k)
            c[k] = a[(k + 1) % 3] * b[(k + 2) % 3] - a[(k + 2) % 3] * b[(k + 1) % 3];
    };
    if (s.srcVerts.size() < 3)
        return false;
    float n[3] = {}, t[2][3], *c = out.centre;
    for (const MeshVertex& v : s.srcVerts) {
        const float p[3] = {v.px, v.py, v.pz}, m[3] = {v.nx, v.ny, v.nz};
        for (int k = 0; k < 3; ++k) {
            c[k] += p[k] / static_cast<float>(s.srcVerts.size());
            n[k] += m[k];
        }
    }
    const float any[3] = {std::fabs(n[0]) < std::fabs(n[1]) ? 1.0f : 0.0f,
                          std::fabs(n[0]) < std::fabs(n[1]) ? 0.0f : 1.0f, 0.0f};
    cross(n, any, t[0]);
    cross(n, t[0], t[1]);
    for (float* a : {n, t[0], t[1]}) {
        const float l = std::sqrt(dot(a, a));
        if (l < 1e-6f)
            return false;
        for (int k = 0; k < 3; ++k)
            a[k] /= l;
    }
    double m[3][5] = {};
    float deep = 0.0f;
    for (const MeshVertex& v : s.srcVerts) {
        const float d[3] = {v.px - c[0], v.py - c[1], v.pz - c[2]};
        const double x[5] = {1.0, dot(d, t[0]), dot(d, t[1]), v.u, v.v};
        const double r2 = (v.u - 0.5) * (v.u - 0.5) + (v.v - 0.5) * (v.v - 0.5), w = 1.0 / (1.0 + 40.0 * r2 * r2);
        for (int i = 0; i < 3; ++i)
            for (int j = 0; j < 5; ++j)
                m[i][j] += w * x[i] * x[j];
        deep = std::max(deep, std::fabs(dot(d, n)));
        out.size = std::max({out.size, std::fabs(static_cast<float>(x[1])), std::fabs(static_cast<float>(x[2]))});
    }
    for (int i = 0; i < 3; ++i) {
        if (m[i][i] < 1e-9)
            return false;
        for (int r = 0; r < 3; ++r)
            for (int j = 4; r != i && j >= i; --j)
                m[r][j] -= m[i][j] * m[r][i] / m[i][i];
    }
    deep = 1.2f * deep + 0.3f * out.size;
    for (int k = 0; k < 3; ++k) {
        for (int j = 0; j < 2; ++j)
            out.row[j * 4 + k] = static_cast<float>(m[1][3 + j] / m[1][1] * t[0][k] + m[2][3 + j] / m[2][2] * t[1][k]);
        out.row[8 + k] = n[k] / deep;
    }
    for (int j = 0; j < 3; ++j)
        out.row[j * 4 + 3] = (j < 2 ? static_cast<float>(m[0][3 + j] / m[0][0]) : 0.0f) - dot(&out.row[j * 4], c);
    return true;
}

// The marks under shell `i`. A mark is drawn twice, on the skin and over the fur: one entry for both.
inline std::vector<FurSigil> furSigils(const ModelRenderer& mr, size_t i) {
    std::vector<FurSigil> out;
    const RenderSurface& rs = mr.surface(i);
    const auto far2 = [](const float* a, float x, float y, float z) {
        return (a[0] - x) * (a[0] - x) + (a[1] - y) * (a[1] - y) + (a[2] - z) * (a[2] - z);
    };
    for (size_t j = 0; j < mr.surfaceCount(); ++j) {
        const RenderSurface& s = mr.surface(j);
        FurSigil m;
        m.surface = j;
        if (!s.sigil || s.lod != rs.lod || !furSigilOf(s, m))
            continue;
        const float reach = 2.5f * m.size;
        const bool near = std::any_of(rs.srcVerts.begin(), rs.srcVerts.end(), [&](const MeshVertex& v) {
            return far2(m.centre, v.px, v.py, v.pz) < reach * reach;
        });
        const bool had = std::any_of(out.begin(), out.end(), [&](const FurSigil& o) {
            return s.live == mr.surface(o.surface).live &&
                   far2(m.centre, o.centre[0], o.centre[1], o.centre[2]) < 0.25f * m.size * m.size;
        });
        if (near && !had)
            out.push_back(m);
    }
    return out;
}

inline const FurShell& furShellOf(ModelRenderer& mr, size_t i) {
    RenderSurface& rs = mr.surfaceMut(i);
    if (rs.fur) {
        furRead(mr, i, *rs.fur);
        return *rs.fur;
    }
    auto shell = std::make_shared<FurShell>();
    // The shells of one fur are consecutive surface records, innermost first.
    auto neighbour = [&](uint32_t record, bool under) {
        for (size_t j = 0; j < mr.surfaceCount(); ++j) {
            const RenderSurface& o = mr.surface(j);
            FurShell m;
            if (o.surfaceIndex != record || !ModelRenderer::furCandidate(o) || !matchFurShells(rs, o, m) ||
                (m.gap < 0.0f) != under)
                continue;
            m.partner = j;
            m.innermost = !under;
            if (under) {
                const FurShell& below = furShellOf(mr, j);
                m.level = 1 + below.level;
                m.rate = below.rate;
                m.comb.assign(m.map.size(), 0.0f);
                for (size_t k = 0; k < m.map.size(); ++k)
                    if (m.map[k] < below.comb.size())
                        m.comb[k] = below.comb[m.map[k]];
            }
            m.gap = std::fabs(m.gap);
            *shell = std::move(m);
            return true;
        }
        return false;
    };
    if (rs.surfaceIndex == 0 || !neighbour(rs.surfaceIndex - 1, true))
        neighbour(rs.surfaceIndex + 1, false);
    if (shell->partner != FurShell::kNone)
        shell->sigils = furSigils(mr, i);
    float against = 0.0f;
    if (shell->innermost) {
        furComb(rs, mr.surface(shell->partner), *shell, shell->texels[1]);
        shell->rate = furRate(rs, mr.surface(shell->partner), *shell, shell->texels[1], against);
    }
    furRead(mr, i, *shell);
#if AOM_DEBUG_TOOLS
    if (shell->partner != FurShell::kNone)
        SDL_Log("[fur-layers] record %u lod %d verts %zu: %s, gap %.3f level %d rate %.0f against %.2f of %.0fx%.0f",
                rs.surfaceIndex, rs.lod, rs.srcVerts.size(), shell->innermost ? "innermost" : "over a shell",
                shell->gap, shell->level, shell->rate, against, shell->texels[0], shell->texels[1]);
#endif
    rs.fur = shell;
    return *rs.fur;
}

// The order the model's surfaces are drawn in. The sheets leave no gaps in the depth, so a tuft drawn after them would
// end in a straight cut where it enters the outermost one. Its strands come before the shells too and go under sheet by
// sheet; at its own place it is drawn again over what is behind it by then, as far as the sheets let it.
inline const std::vector<FurDraw>& furOrderOf(ModelRenderer& mr) {
    if (mr.furOrder.empty()) {
        // Not furShellOf: it keeps what it finds, and the game may not have given the surfaces their textures yet.
        const auto shell = [&](size_t i) {
            const RenderSurface& rs = mr.surface(i);
            FurShell m;
            for (size_t j = i + 1; ModelRenderer::furCandidate(rs) && j < mr.surfaceCount(); ++j)
                if (const RenderSurface& o = mr.surface(j); o.surfaceIndex == rs.surfaceIndex + 1 && o.lod == rs.lod &&
                                                            ModelRenderer::furCandidate(o) && matchFurShells(rs, o, m))
                    return true;
            return false;
        };
        const auto tuft = [&](size_t i) { return mr.surface(i).tuft && ModelRenderer::furCandidate(mr.surface(i)); };
        bool under = false;
        for (uint32_t i = 0; i < mr.surfaceCount(); ++i) {
            if (!under && shell(i)) {
                under = true;
                for (uint32_t j = i + 1; j < mr.surfaceCount(); ++j)
                    if (tuft(j))
                        mr.furOrder.push_back({j, true});
            }
            mr.furOrder.push_back({i});
        }
    }
    return mr.furOrder;
}

// The line nearest to a strand texture's colours, each texel by its alpha: `at` its start, `way` to its end.
// False: a colour that shows lies too far off it.
inline bool furColourLine(const std::vector<uint8_t>& rgba, size_t texels, float at[3], float way[3]) {
    // A choice, in levels of 255 times the texel's alpha: Pelagia's fur, the farthest off (4.5), moves by 9 at most.
    constexpr float kMostOff = 12.0f, kMeanOff = 5.0f;
    double sum[3] = {}, all = 0.0, c[3][3] = {}, v[3] = {1.0, 1.0, 1.0};
    for (size_t i = 0; i < texels; ++i) {
        all += rgba[i * 4 + 3];
        for (int k = 0; k < 3; ++k)
            sum[k] += static_cast<double>(rgba[i * 4 + k]) * rgba[i * 4 + 3];
    }
    if (all <= 0.0)
        return false;
    for (double& s : sum)
        s /= all;
    for (size_t i = 0; i < texels; ++i)
        for (int k = 0; k < 3; ++k)
            for (int j = 0; j < 3; ++j)
                c[k][j] += (rgba[i * 4 + k] - sum[k]) * (rgba[i * 4 + j] - sum[j]) * rgba[i * 4 + 3];
    for (int n = 0; n < 32; ++n) {
        double w[3], l = 0.0;
        for (int k = 0; k < 3; ++k) {
            w[k] = c[k][0] * v[0] + c[k][1] * v[1] + c[k][2] * v[2];
            l += w[k] * w[k];
        }
        if (l <= 0.0)
            break;
        for (int k = 0; k < 3; ++k)
            v[k] = w[k] / std::sqrt(l);
    }
    const double vv = v[0] * v[0] + v[1] * v[1] + v[2] * v[2];
    double lo = 1e9, hi = -1e9, off = 0.0;
    for (size_t i = 0; i < texels; ++i) {
        const double a = rgba[i * 4 + 3] / 255.0;
        double t = 0.0, most = 0.0;
        for (int k = 0; k < 3; ++k)
            t += (rgba[i * 4 + k] - sum[k]) * v[k] / vv;
        for (int k = 0; k < 3; ++k)
            most = std::max(most, std::fabs(rgba[i * 4 + k] - sum[k] - t * v[k]));
        off += most * a;
        if (most * a > kMostOff)
            return false;
        lo = std::min(lo, t);
        hi = std::max(hi, t);
    }
    if (off * 255.0 > kMeanOff * all)
        return false;
    for (int k = 0; k < 3; ++k) {
        at[k] = static_cast<float>((sum[k] + lo * v[k]) / 255.0);
        way[k] = static_cast<float>((hi - lo) * v[k] / 255.0);
    }
    return true;
}

// The pack of shell `i`, made once its two CLUTs are the same in two draws running. Null: two fetches.
inline const FurPack* furPackOf(ModelRenderer& mr, size_t i, const FurShell& shell) {
    FurPack& p = *shell.pack;
    const std::vector<uint8_t>*own = mr.shownClut(i), *other = mr.shownClut(shell.partner);
    const RenderSurface &a = mr.surface(i), &b = mr.surface(shell.partner);
    if (own == nullptr || other == nullptr || a.gsTex1 != b.gsTex1 || a.gsClamp != b.gsClamp)
        return nullptr;
    const bool genMips = texenh::genMipsOn();
    if (*own != p.clut[0] || *other != p.clut[1] || genMips != p.genMips) {
        p.clut[0] = *own;
        p.clut[1] = *other;
        p.genMips = genMips;
        p.tried = false;
        if (bgfx::isValid(p.h))
            bgfx::destroy(p.h);
        p.h = BGFX_INVALID_HANDLE;
        return nullptr;
    }
    if (p.tried)
        return bgfx::isValid(p.h) ? &p : nullptr;
    p.tried = true;
    NtoTexture tex[2];
    if (!mr.surfaceTexels(i, tex[0]) || !mr.surfaceTexels(shell.partner, tex[1]) || tex[0].width != tex[1].width ||
        tex[0].height != tex[1].height || !tex[0].alphaHi.empty() || !tex[1].alphaHi.empty())
        return nullptr;
    const size_t texels = static_cast<size_t>(tex[0].width) * tex[0].height;
    const std::vector<uint8_t> chain[2] = {ModelRenderer::ntoTextureChain(tex[0]),
                                           ModelRenderer::ntoTextureChain(tex[1])};
    if (chain[0].size() != chain[1].size() || chain[0].size() < texels * 4)
        return nullptr;
    if (!furColourLine(tex[0].rgba, texels, p.u, p.u + 4) || !furColourLine(tex[1].rgba, texels, p.u + 8, p.u + 12))
        return nullptr;
    const bgfx::Memory* mem = bgfx::alloc(static_cast<uint32_t>(chain[0].size()));
    for (int s = 0; s < 2; ++s) {
        const float *at = p.u + s * 8, *way = at + 4;
        const float ww = std::max(way[0] * way[0] + way[1] * way[1] + way[2] * way[2], 1e-12f);
        for (size_t t = 0; t < chain[s].size(); t += 4) {
            float x = 0.0f;
            for (int k = 0; k < 3; ++k)
                x += (static_cast<float>(chain[s][t + k]) / 255.0f - at[k]) * way[k] / ww;
            mem->data[t + s * 2] = static_cast<uint8_t>(std::lround(std::clamp(x, 0.0f, 1.0f) * 255.0f));
            mem->data[t + s * 2 + 1] = chain[s][t + 3];
        }
    }
    p.u[3] = 1.0f;
    p.h = bgfx::createTexture2D(static_cast<uint16_t>(tex[0].width), static_cast<uint16_t>(tex[0].height),
                                ModelRenderer::chainHasMips(tex[0], chain[0].size()), 1, bgfx::TextureFormat::RGBA8,
                                BGFX_SAMPLER_NONE, mem);
    return bgfx::isValid(p.h) ? &p : nullptr;
}

// The sheets of a shell, inner first. A whole fur of three shells comes to `layers`.
inline int furSheets(const FurShell& shell, int layers, FurSheet* out) {
    const int between = std::max(1, (layers - 3) * 2 / 5), under = std::max(0, layers - 3 - 2 * between);
    const float edge = 3.0f / static_cast<float>(layers), step = 1.0f / static_cast<float>(between + 1);
    // A choice, not in the data: the shells tell the side a hair lies over to (comb), not how far. In texels, about one
    // of the strokes drawn in minotaur_A's texture (8.9 texels); past 11 the strands break into dots.
    constexpr float kLeanTexels = 8.0f, kSlabSamples = 12.0f;
    const float up = shell.innermost ? -1.0f / 3.0f : 1.0f / 3.0f;
    int n = 0;
    auto add = [&](float place, bool own) {
        const float u[16] = {place,
                             own ? 1.0f : 0.0f,
                             edge,
                             -0.35f,
                             1.0f + static_cast<float>(layers) / 8.0f,
                             shell.innermost ? step : -step,
                             kSlabSamples,
                             kLeanTexels * shell.rate / shell.texels[1],
                             static_cast<float>(shell.level) / 3.0f - up,
                             up,
                             shell.rate,
                             0.0f,
                             shell.texels[0],
                             shell.texels[1],
                             0.0f,
                             0.0f};
        std::copy(u, u + 16, out[n++].u);
    };
    if (shell.innermost)
        for (int k = under; k > 0; --k)
            add(1.0f + step * static_cast<float>(k), false);
    else
        for (int k = 1; k <= between; ++k)
            add(step * static_cast<float>(k), false);
    add(1.0f, true);
    return n;
}

// vs_modelfur's vertices: the shell's own, with the way to its partner's, the partner's colour, the comb and the rest
// pose.
inline bool furVertices(const FurShell& shell, const std::vector<MeshVertex>& rest, const SkinnedVertex* own,
                        const SkinnedVertex* other, bgfx::TransientVertexBuffer& tvb) {
    struct Vertex {
        SkinnedVertex v;
        float d[3];
        uint32_t rgba;
        float comb;
        float rest[3];
    };
    static const bgfx::VertexLayout s_layout = [] {
        bgfx::VertexLayout l;
        l.begin()
            .add(bgfx::Attrib::Position, 3, bgfx::AttribType::Float)
            .add(bgfx::Attrib::Normal, 3, bgfx::AttribType::Float)
            .add(bgfx::Attrib::TexCoord0, 2, bgfx::AttribType::Float)
            .add(bgfx::Attrib::Color0, 4, bgfx::AttribType::Uint8, true)
            .add(bgfx::Attrib::TexCoord1, 4, bgfx::AttribType::Float)
            .add(bgfx::Attrib::Color1, 4, bgfx::AttribType::Uint8, true)
            .add(bgfx::Attrib::TexCoord2, 1, bgfx::AttribType::Float)
            .add(bgfx::Attrib::TexCoord3, 3, bgfx::AttribType::Float)
            .end();
        return l;
    }();
    const uint32_t n = static_cast<uint32_t>(shell.map.size());
    if (bgfx::getAvailTransientVertexBuffer(n, s_layout) < n)
        return false;
    bgfx::allocTransientVertexBuffer(&tvb, n, s_layout);
    Vertex* out = reinterpret_cast<Vertex*>(tvb.data);
    const float toward = shell.innermost ? shell.gap : -shell.gap;
    for (uint32_t i = 0; i < n; ++i) {
        const SkinnedVertex& v = own[i];
        Vertex& w = out[i];
        w.v = v;
        w.comb = shell.comb[i];
        w.rest[0] = rest[i].px;
        w.rest[1] = rest[i].py;
        w.rest[2] = rest[i].pz;
        if (shell.map[i] != FurShell::kUnmatched) {
            const SkinnedVertex& o = other[shell.map[i]];
            w.d[0] = o.px - v.px;
            w.d[1] = o.py - v.py;
            w.d[2] = o.pz - v.pz;
            w.rgba = o.rgba;
        } else {
            const float l = std::sqrt(v.nx * v.nx + v.ny * v.ny + v.nz * v.nz), s = l > 1e-6f ? toward / l : 0.0f;
            w.d[0] = v.nx * s;
            w.d[1] = v.ny * s;
            w.d[2] = v.nz * s;
            w.rgba = v.rgba;
        }
    }
    return true;
}

}  // namespace manager
