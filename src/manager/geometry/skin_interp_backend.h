#pragma once
// Skinned vertex interpolation (PC setting frame_interpolation, no PS2 equivalent).
// A skinned draw is skinned once per tick, into world space (ModelRenderer::applyWorldPalette). Each tick
// copies its view's skinned vertices, keyed like the rigid draws (RigidInterp::keyOf: layout object, mesh
// resource); a draw keyed on the view's previous tick with the same vertex counts is drawn with its
// positions and normals lerped between the two. The palette is never blended. Host state only.
#include <bgfx/bgfx.h>
#include <SDL.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <unordered_map>
#include <vector>
#include "../asset/model_renderer.h"
#include "rigid_interp_backend.h"

namespace manager {

struct SkinInterp {
    using Cam = ::kernel::CameraInterp;

    struct Surface {
        std::vector<SkinnedVertex> v;  // empty: the draw did not draw this surface
        std::vector<float> env;        // RenderSurface::envSkin's 9 floats a vertex, or empty
    };
    struct Entry {
        int slot = -1;
        bool ambiguous = false;   // drawn from two skin slots in one tick
        bool incomplete = false;  // a surface whose slot kept no vertices
        std::vector<Surface> surf;
        std::int32_t pair = -1;
        std::uint32_t stamp = 0;  // the pairing it was noted for; an older entry is recycled
    };
    struct ViewKeys {
        bool valid = false;
        std::uint32_t tick = 0;
        std::unordered_map<std::uint64_t, Entry> map;
    };
    struct Pair {
        const Entry* a;
        const Entry* b;
    };

    ViewKeys views[Cam::kViews];
    // `held` keeps the previous keys the pairs point into until the next pairing. `next` keeps the
    // entries of an older pairing, so their vectors are reused.
    std::unordered_map<std::uint64_t, Entry> next, held;
    // Entries a key that followed a garbage move landed on (gcFollowInterp), kept while the pairs may point at them.
    std::vector<std::unordered_map<std::uint64_t, Entry>::node_type> displaced;
    std::uint32_t stamp = 1;
    std::vector<Pair> pairs;
    int view = 0;

    struct Counts {
        std::uint32_t keys = 0, still = 0, paired = 0, fresh = 0, noPrev = 0, ambiguous = 0, incomplete = 0,
                      mismatch = 0, jump = 0, vertices = 0;
        float maxMove = 0.0f;
    } counts;
    std::uint32_t blendedDraws = 0, noRoom = 0;  // AOM_DIAG_SKININTERP
    double noteMs = 0.0, blendMs = 0.0;

    void note(std::int32_t layoutObj, std::int32_t meshResource, size_t surface, int slot, const RenderSurface& rs) {
        const std::uint64_t t0 = SDL_GetPerformanceCounter();
        Entry& e = next[RigidInterp::keyOf(layoutObj, meshResource)];
        if (e.stamp != stamp) {
            e.stamp = stamp;
            e.slot = -1;
            e.ambiguous = e.incomplete = false;
            e.pair = -1;
            for (Surface& s : e.surf) {
                s.v.clear();
                s.env.clear();
            }
        }
        if (e.slot < 0)
            e.slot = slot;
        else if (e.slot != slot)
            e.ambiguous = true;
        if (e.ambiguous || e.incomplete)
            return;
        if (e.surf.size() <= surface)
            e.surf.resize(surface + 1);
        Surface& s = e.surf[surface];
        if (!s.v.empty())
            return;
        const size_t k = static_cast<size_t>(slot < 0 ? 0 : slot);
        if (k >= rs.skinTick.size() || rs.skinTick[k].empty() || rs.skinTick[k].size() != rs.srcVerts.size()) {
            e.incomplete = true;
            return;
        }
        s.v = rs.skinTick[k];
        if (rs.envMap && k < rs.envSkin.size())
            s.env = rs.envSkin[k];
        noteMs += static_cast<double>(SDL_GetPerformanceCounter() - t0) * 1000.0 /
                  static_cast<double>(SDL_GetPerformanceFrequency());
    }

    // Pairs the draws noted for this tick with the view's draws of the camera's previous key, then
    // keeps them as the view's draws.
    void pairTick(int v, std::uint32_t tick, std::uint32_t prevTick) {
        const std::uint64_t t0 = SDL_GetPerformanceCounter();
        counts = {};
        pairs.clear();
        displaced.clear();
        view = std::clamp(v, 0, Cam::kViews - 1);
        ViewKeys& vk = views[view];
        const bool havePrev = vk.valid && vk.tick == prevTick && prevTick != 0;
        const float cut2 = Cam::kCutMove * Cam::kCutMove;
        for (auto it = next.begin(); it != next.end();)
            it = it->second.stamp == stamp ? std::next(it) : next.erase(it);
        for (auto& [k, e] : next) {
            ++counts.keys;
            if (e.ambiguous) {
                ++counts.ambiguous;
                continue;
            }
            if (e.incomplete) {
                ++counts.incomplete;
                continue;
            }
            if (!havePrev) {
                ++counts.noPrev;
                continue;
            }
            const auto it = vk.map.find(k);
            if (it == vk.map.end()) {
                ++counts.fresh;
                continue;
            }
            const Entry& p = it->second;
            if (p.ambiguous || p.incomplete) {
                ++counts.ambiguous;
                continue;
            }
            // The same surfaces with the same vertex counts, or the draw is not blended.
            bool same = true, moved = false;
            float move2 = 0.0f;
            std::uint32_t verts = 0;
            static const Surface kNone;
            for (size_t i = 0; same && i < std::max(p.surf.size(), e.surf.size()); ++i) {
                const Surface& a = i < p.surf.size() ? p.surf[i] : kNone;
                const Surface& b = i < e.surf.size() ? e.surf[i] : kNone;
                if (a.v.size() != b.v.size() || a.env.size() != b.env.size()) {
                    same = false;
                    break;
                }
                for (size_t j = 0; j < b.v.size(); ++j) {
                    const float dx = b.v[j].px - a.v[j].px, dy = b.v[j].py - a.v[j].py, dz = b.v[j].pz - a.v[j].pz;
                    const float d2 = dx * dx + dy * dy + dz * dz;
                    move2 = std::max(move2, d2);
                    moved |= d2 != 0.0f || b.v[j].nx != a.v[j].nx || b.v[j].ny != a.v[j].ny || b.v[j].nz != a.v[j].nz;
                }
                verts += static_cast<std::uint32_t>(b.v.size());
            }
            if (!same) {
                ++counts.mismatch;
                continue;
            }
            if (!moved) {
                ++counts.still;
                continue;
            }
            if (!(move2 <= cut2)) {
                ++counts.jump;
                continue;
            }
            counts.maxMove = std::max(counts.maxMove, std::sqrt(move2));
            counts.vertices += verts;
            e.pair = static_cast<std::int32_t>(pairs.size());
            pairs.push_back({&p, &e});
            ++counts.paired;
        }
        // The pairs point into the old view keys (now `held`) and the new ones (now the view's);
        // swapping maps keeps their elements in place.
        held.swap(vk.map);
        vk.map.swap(next);
        vk.valid = true;
        vk.tick = tick;
        ++stamp;
        noteMs += static_cast<double>(SDL_GetPerformanceCounter() - t0) * 1000.0 /
                  static_cast<double>(SDL_GetPerformanceFrequency());
        // AOM_DIAG_SKININTERP: a line per tick.
        static const bool s_diag = std::getenv("AOM_DIAG_SKININTERP") != nullptr;
        if (s_diag)
            std::fprintf(stderr,
                         "[skin-interp] tick=%u view=%d keys=%u still=%u paired=%u fresh=%u noPrev=%u ambiguous=%u "
                         "incomplete=%u mismatch=%u jump=%u verts=%u maxMove=%.4f blendedDraws=%u noRoom=%u "
                         "noteMs=%.3f blendMs=%.3f\n",
                         tick, view, counts.keys, counts.still, counts.paired, counts.fresh, counts.noPrev,
                         counts.ambiguous, counts.incomplete, counts.mismatch, counts.jump, counts.vertices,
                         counts.maxMove, blendedDraws, noRoom, noteMs, blendMs);
        noteMs = 0.0;
        blendMs = 0.0;
    }

    std::int32_t pairOf(std::int32_t layoutObj, std::int32_t meshResource) const {
        if (pairs.empty())
            return -1;
        const auto& map = views[view].map;
        const auto it = map.find(RigidInterp::keyOf(layoutObj, meshResource));
        return it == map.end() ? -1 : it->second.pair;
    }

    // The blended vertices of one bgfx frame: a transient buffer is valid only in the frame it was
    // allocated in, so every submitLayered starts a new set.
    struct Out {
        ModelRenderer::SkinBlend sb;
        std::vector<std::uint8_t> pass2;
        std::vector<float> env;
        bool ok = false;
    };
    std::vector<Out> outs;
    size_t outUsed = 0;
    std::unordered_map<std::uint64_t, std::uint32_t> outIx;
    void beginFrame() {
        outUsed = 0;
        outIx.clear();
    }

    // Surface `surface` of pair `pair` at alpha `t`, for ModelRenderer::skinBlend; nullptr draws the tick.
    const ModelRenderer::SkinBlend* blend(std::int32_t pair, size_t surface, const ModelRenderer& mr, int slot,
                                          float t) {
        if (pair < 0 || !(t < 1.0f) || static_cast<size_t>(pair) >= pairs.size())
            return nullptr;
        const std::uint64_t key = (static_cast<std::uint64_t>(static_cast<std::uint32_t>(pair)) << 32) | surface;
        if (const auto it = outIx.find(key); it != outIx.end())
            return outs[it->second].ok ? &outs[it->second].sb : nullptr;
        const std::uint64_t t0 = SDL_GetPerformanceCounter();
        if (outs.size() <= outUsed)
            outs.resize(outUsed + 1);
        outIx.emplace(key, static_cast<std::uint32_t>(outUsed));
        Out& o = outs[outUsed++];
        o.ok = false;
        o.sb.box.ok = false;
        const Pair& p = pairs[static_cast<size_t>(pair)];
        if (surface >= p.b->surf.size() || surface >= p.a->surf.size())
            return nullptr;
        const Surface &a = p.a->surf[surface], &b = p.b->surf[surface];
        const uint32_t n = static_cast<uint32_t>(b.v.size());
        if (n == 0 || a.v.size() != n || surface >= mr.surfaceCount())
            return nullptr;
        const bgfx::VertexLayout& layout = mr.vertexLayout();
        if (layout.getStride() != sizeof(SkinnedVertex))
            return nullptr;
        if (bgfx::getAvailTransientVertexBuffer(n, layout) < n) {
            ++noRoom;
            return nullptr;
        }
        bgfx::allocTransientVertexBuffer(&o.sb.tvb, n, layout);
        SkinnedVertex* out = reinterpret_cast<SkinnedVertex*>(o.sb.tvb.data);
        DrawBox& box = o.sb.box;
        for (uint32_t j = 0; j < n; ++j) {
            const SkinnedVertex &va = a.v[j], &vb = b.v[j];
            SkinnedVertex& w = out[j];
            w = vb;
            w.px = va.px + (vb.px - va.px) * t;
            w.py = va.py + (vb.py - va.py) * t;
            w.pz = va.pz + (vb.pz - va.pz) * t;
            const float p[3] = {w.px, w.py, w.pz};
            for (int c = 0; c < 3; ++c) {
                if (j == 0 || p[c] < box.lo[c])
                    box.lo[c] = p[c];
                if (j == 0 || p[c] > box.hi[c])
                    box.hi[c] = p[c];
            }
            // The lit shader takes the normal unnormalised (VU1's blend), so the lerp keeps the lengths'
            // lerp: a plain lerp would darken a vertex that turns between the ticks.
            const float nx = va.nx + (vb.nx - va.nx) * t, ny = va.ny + (vb.ny - va.ny) * t,
                        nz = va.nz + (vb.nz - va.nz) * t;
            const float la = std::sqrt(va.nx * va.nx + va.ny * va.ny + va.nz * va.nz);
            const float lb = std::sqrt(vb.nx * vb.nx + vb.ny * vb.ny + vb.nz * vb.nz);
            const float l = std::sqrt(nx * nx + ny * ny + nz * nz);
            const float k = l > 1.0e-6f ? (la + (lb - la) * t) / l : 1.0f;
            w.nx = nx * k;
            w.ny = ny * k;
            w.nz = nz * k;
        }
        // Pass 2: the slot's first-pass vertices with the second ST set, the positions and normals blended.
        o.sb.pass2 = nullptr;
        const RenderSurface& rs = mr.surface(surface);
        const size_t k = static_cast<size_t>(slot < 0 ? 0 : slot);
        if (k < rs.pass2Skin.size() && rs.pass2Skin[k].size() == static_cast<size_t>(n) * sizeof(SkinnedVertex)) {
            o.pass2 = rs.pass2Skin[k];
            SkinnedVertex* q = reinterpret_cast<SkinnedVertex*>(o.pass2.data());
            for (uint32_t j = 0; j < n; ++j) {
                q[j].px = out[j].px;
                q[j].py = out[j].py;
                q[j].pz = out[j].pz;
                q[j].nx = out[j].nx;
                q[j].ny = out[j].ny;
                q[j].nz = out[j].nz;
            }
            o.sb.pass2 = &o.pass2;
        }
        o.sb.env = nullptr;
        if (!b.env.empty() && a.env.size() == b.env.size()) {
            o.env.resize(b.env.size());
            for (size_t j = 0; j < b.env.size(); ++j)
                o.env[j] = a.env[j] + (b.env[j] - a.env[j]) * t;
            for (size_t j = 0; j + 9 <= o.env.size(); j += 9)
                for (int c = 0; c < 3; ++c) {
                    box.lo[c] = std::min(box.lo[c], o.env[j + c]);
                    box.hi[c] = std::max(box.hi[c], o.env[j + c]);
                }
            o.sb.env = &o.env;
        }
        box.ok = true;
        o.sb.surface = surface;
        o.sb.slot = static_cast<int>(k);
        o.ok = true;
        ++blendedDraws;
        blendMs += static_cast<double>(SDL_GetPerformanceCounter() - t0) * 1000.0 /
                   static_cast<double>(SDL_GetPerformanceFrequency());
        return &o.sb;
    }
};

// Points a renderer's submits at a blended surface for one draw.
struct SkinBlendScope {
    ModelRenderer& mr;
    SkinBlendScope(ModelRenderer& m, const ModelRenderer::SkinBlend* sb) : mr(m) { mr.skinBlend = sb; }
    ~SkinBlendScope() { mr.skinBlend = nullptr; }
    SkinBlendScope(const SkinBlendScope&) = delete;
    SkinBlendScope& operator=(const SkinBlendScope&) = delete;
};

}  // namespace manager
