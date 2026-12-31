#pragma once
#if AOM_DEBUG_TOOLS  // whole file: host debug tools (CMake AOM_DEBUG_TOOLS)
// The fur of any colossus on film, for a capture script. What it sets, with AOM_FREE_CAM on:
//   AOM_FUR_ALL=<prefix>                             pictures <prefix>_*.png
//   AOM_FUR_ALL_SLIDE=<f>|<frames>|<look,look..>|<rounds>|<view>[|<view>...]
//       at host frame f the game pauses; each view, in each look (an AOM_FUR_LAYERS value), slides for <frames> frames:
//       _s<view>_l<look>_<frame>.png. Then the looks take turns <rounds> times on the first view for the GPU time.
//   AOM_FUR_ALL_MOVE=<f>|<frames>|<every>|<view>     the game runs: every <every>th frame as _m_<frame>.png, with
//       AOM_FUR_LAYERS as set
//   AOM_FUR_ALL_STATE=<f>[,<f>...]                   the game's own call that bares the fur: the armour of Cenobia or
//       Celosia breaks, Kuromori falls as from a shot foot
//   AOM_FUR_ALL_LOG=<every>                          the colossus, its fur's box and the player, from frame 3400 on
// A view, axes: the colossus's right, up, forward (its heading at the clip's first frame):
//   <r|b|B>:<eye x:y:z>:<target x:y:z>:<step x:y:z>  from the colossus's position (r), its fur's box centre (b), or that
//       centre smoothed and with the axes turning along (B); the step is a frame's move
//   p<k>:<distance>:<tilt>:<turn>                    onto fur patch k of the [fur-all] log, off its normal by tilt degrees
//   s<k>:<distance>:<tilt>:<turn>:<glow>             the same onto weak-point mark k of the log, its glow held at <glow>
//   t:<x:y:z>:<distance>:<tilt>:<turn>               a walk that follows the fur nearest to that point from the box
//       centre. The skinned fur is only kept in a look other than 0, so AOM_FUR_ALL_PATH=<file> has the camera's way: it
//       is written if missing, and read by the runs of the other looks
#include <SDL.h>
#include <bgfx/bgfx.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#include "fur_probe.h"

namespace gamecore {
inline void SCRCerberusArmorBroken(int32_t obj);  // boss/cerberus.h
}
inline void SCRLeoArmorBroken(void* selfObj);             // boss/boss_control_thread.h
inline void SCRFuncYamoriBSendFallKey(uint64_t selfObj);  // boss/yamori.h

namespace aom::dbg::fur_all_probe {

struct Vec {
    float x = 0.0f, y = 0.0f, z = 0.0f;
};
inline Vec operator+(Vec a, Vec b) {
    return {a.x + b.x, a.y + b.y, a.z + b.z};
}
inline Vec operator-(Vec a, Vec b) {
    return {a.x - b.x, a.y - b.y, a.z - b.z};
}
inline Vec operator*(Vec a, float s) {
    return {a.x * s, a.y * s, a.z * s};
}
inline float dot(Vec a, Vec b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}
inline Vec cross(Vec a, Vec b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
inline Vec unit(Vec a) {
    return a * (1.0f / std::max(std::sqrt(dot(a, a)), 1e-9f));
}

struct Axes {
    Vec right{1, 0, 0}, forward{0, 0, 1};
    Vec out(Vec v) const { return right * v.x + Vec{0, v.y, 0} + forward * v.z; }
    Vec in(Vec v) const { return {dot(v, right), v.y, dot(v, forward)}; }
};

struct Patch {
    Vec c, n;
    float area = 0.0f;
};

// The place and normal of one vertex of the fur, skinned.
struct Tracked {
    size_t surface = SIZE_MAX, vertex = 0;
};

struct View {
    char anchor = 'r';
    Vec e, t, d;
    int patch = -1, mark = -1;
    float dist = 0.0f, tilt = 0.0f, turn = 0.0f, glow = 0.0f;
};

inline std::uint32_t bossObj() {
    return player_cheats::groupObj(cell::gamecore::gcGlobalVar + offsetof(::gamecore::GcGlobalVar, bossGroup));
}

inline bool bossPlace(Vec& p, Axes& ax) {
    using ::kernel::ps2mem::ps2ptr;
    const std::uint32_t obj = bossObj();
    if (!player_cheats::position(obj, &p.x))
        return false;
    const std::uint32_t lc = static_cast<std::uint32_t>(
        reinterpret_cast<std::uintptr_t>(::manager::GetLayoutClass(ps2ptr<std::uint8_t>(obj))));
    const std::uint32_t qp = ps2ptr<::manager::LayoutClass>(lc)->quatPtr.addr;
    if (qp >= 0x10000u) {
        const float* q = ps2ptr<const float>(qp);
        const Vec f = {2.0f * (q[0] * q[2] + q[3] * q[1]), 0.0f, 1.0f - 2.0f * (q[0] * q[0] + q[1] * q[1])};
        ax.forward = unit(f);
        ax.right = {ax.forward.z, 0.0f, -ax.forward.x};
    }
    return true;
}

// The colossus's model: of those drawn with fur shells near it, the one with the most shell vertices.
inline ::manager::ModelRenderer* furModel(Vec at) {
    ::manager::ModelRenderer* best = nullptr;
    size_t most = 0;
    for (auto& [key, mr] : ::manager::getGsMeshBackend().cache) {
        size_t n = 0;
        for (size_t i = 0; i < mr.surfaceCount(); ++i) {
            const ::manager::RenderSurface& rs = mr.surface(i);
            if (!::manager::ModelRenderer::furCandidate(rs) || rs.skinBox.empty() || !rs.skinBox[0].ok)
                continue;
            const ::manager::DrawBox& b = rs.skinBox[0];
            const Vec c = {0.5f * (b.lo[0] + b.hi[0]), 0.5f * (b.lo[1] + b.hi[1]), 0.5f * (b.lo[2] + b.hi[2])};
            if (dot(c - at, c - at) < 150.0f * 150.0f &&
                ::manager::furShellOf(mr, i).partner != ::manager::FurShell::kNone)
                n += rs.srcVerts.size();
        }
        if (n > most) {
            most = n;
            best = &mr;
        }
    }
    return best;
}

inline bool furBox(const ::manager::ModelRenderer& mr, Vec& lo, Vec& hi) {
    bool any = false;
    for (size_t i = 0; i < mr.surfaceCount(); ++i) {
        const ::manager::RenderSurface& rs = mr.surface(i);
        if (!rs.fur || rs.fur->partner == ::manager::FurShell::kNone || rs.skinBox.empty() || !rs.skinBox[0].ok)
            continue;
        const ::manager::DrawBox& b = rs.skinBox[0];
        lo = any ? Vec{std::min(lo.x, b.lo[0]), std::min(lo.y, b.lo[1]), std::min(lo.z, b.lo[2])}
                 : Vec{b.lo[0], b.lo[1], b.lo[2]};
        hi = any ? Vec{std::max(hi.x, b.hi[0]), std::max(hi.y, b.hi[1]), std::max(hi.z, b.hi[2])}
                 : Vec{b.hi[0], b.hi[1], b.hi[2]};
        any = true;
    }
    return any;
}

// The largest areas of the second shell (the first if no second is matched) that face one way, by the skinned triangles whose vertices show.
inline std::vector<Patch> furPatches(const ::manager::ModelRenderer& mr) {
    struct Tri {
        Vec c, n;
        float area;
        bool used;
    };
    std::vector<Tri> tris;
    int level = 1;
    for (size_t i = 0; i < mr.surfaceCount(); ++i)
        if (const auto& fur = mr.surface(i).fur; fur && fur->level == 2 && fur->partner != ::manager::FurShell::kNone)
            level = 2;
    Vec lo, hi;
    if (!furBox(mr, lo, hi))
        return {};
    for (size_t i = 0; i < mr.surfaceCount(); ++i) {
        const ::manager::RenderSurface& rs = mr.surface(i);
        if (!rs.fur || rs.fur->level != level || rs.fur->partner == ::manager::FurShell::kNone || rs.furSkin.empty() ||
            rs.furSkin[0].size() != rs.srcVerts.size())
            continue;
        const auto& v = rs.furSkin[0];
        for (size_t k = 0; k + 2 < v.size(); ++k) {
            if (rs.srcVerts[k + 1].batchFirst || rs.srcVerts[k + 2].batchFirst || (v[k].rgba >> 24) < 64)
                continue;
            const Vec a = {v[k].px, v[k].py, v[k].pz}, b = {v[k + 1].px, v[k + 1].py, v[k + 1].pz},
                      c = {v[k + 2].px, v[k + 2].py, v[k + 2].pz}, x = cross(b - a, c - a);
            const float area = 0.5f * std::sqrt(dot(x, x));
            if (area > 1e-7f)
                tris.push_back({(a + b + c) * (1.0f / 3.0f), unit({v[k].nx, v[k].ny, v[k].nz}), area, false});
        }
    }
    const float r = 0.09f * std::sqrt(dot(hi - lo, hi - lo));
    std::vector<Patch> out;
    while (out.size() < 12) {
        float best = 0.0f;
        const Tri* seed = nullptr;
        const size_t stride = std::max<size_t>(1, tris.size() / 400);
        auto near = [&](const Tri& s, const Tri& t) {
            return !t.used && dot(t.c - s.c, t.c - s.c) < r * r && dot(t.n, s.n) > 0.7f;
        };
        for (size_t k = 0; k < tris.size(); k += stride) {
            float a = 0.0f;
            for (const Tri& t : tris)
                a += near(tris[k], t) ? t.area : 0.0f;
            if (!tris[k].used && a > best) {
                best = a;
                seed = &tris[k];
            }
        }
        if (!seed)
            break;
        const Tri s = *seed;
        Patch p;
        for (Tri& t : tris)
            if (near(s, t)) {
                p.c = p.c + t.c * t.area;
                p.n = p.n + t.n * t.area;
                p.area += t.area;
                t.used = true;
            }
        p.c = p.c * (1.0f / p.area);
        p.n = unit(p.n);
        out.push_back(p);
    }
    return out;
}

// The weak-point marks under the fur, each at the skinned vertex of the innermost shell nearest to its middle.
inline std::vector<Patch> furMarks(const ::manager::ModelRenderer& mr) {
    std::vector<Patch> out;
    for (size_t i = 0; i < mr.surfaceCount(); ++i) {
        const ::manager::RenderSurface& rs = mr.surface(i);
        if (!rs.fur || !rs.fur->innermost || rs.furSkin.empty() || rs.furSkin[0].size() != rs.srcVerts.size())
            continue;
        for (const ::manager::FurSigil& m : rs.fur->sigils) {
            size_t at = 0;
            float best = 1e30f;
            for (size_t k = 0; k < rs.srcVerts.size(); ++k) {
                const auto& v = rs.srcVerts[k];
                const Vec d = Vec{v.px, v.py, v.pz} - Vec{m.centre[0], m.centre[1], m.centre[2]};
                if (dot(d, d) < best) {
                    best = dot(d, d);
                    at = k;
                }
            }
            const auto& v = rs.furSkin[0][at];
            out.push_back({{v.px, v.py, v.pz}, unit({v.nx, v.ny, v.nz}), 0.0f});
            SDL_Log("[fur-all] mark %zu: surface %zu record %u, %.2f across, a vertex %.2f from its middle",
                    out.size() - 1, m.surface, mr.surface(m.surface).surfaceIndex, 2.0f * m.size, std::sqrt(best));
        }
    }
    return out;
}

// Written to the CLUTs on show: with the game paused its own scaling does not reach them.
inline void setGlow(const ::manager::ModelRenderer& mr, float glow) {
    using ::kernel::ps2mem::ps2ptr;
    for (size_t i = 0; i < mr.surfaceCount(); ++i)
        for (const std::uint32_t nto : {mr.surface(i).nto, mr.surface(i).nto2}) {
            const std::uint32_t rec = mr.surface(i).sigil ? ::manager::ntolive::record(nto) : 0u;
            if (rec == 0 || ::manager::ntolive::clut(nto, 64) == nullptr)
                continue;
            const std::uint8_t* const own = ps2ptr<std::uint8_t>(nto + ps2ptr<::manager::NtoHeader>(nto)->clutOffset);
            std::uint8_t* const shown = ps2ptr<std::uint8_t>(::manager::ntolive::rd32(rec + 0xC));
            for (int k = 3; k < 64; k += 4)
                shown[k] = static_cast<std::uint8_t>(std::min(static_cast<float>(own[k]) * glow, 255.0f));
        }
}

inline Tracked nearestFur(const ::manager::ModelRenderer& mr, Vec at) {
    Tracked out;
    float best = 1e30f;
    for (size_t i = 0; i < mr.surfaceCount(); ++i) {
        const ::manager::RenderSurface& rs = mr.surface(i);
        if (!rs.fur || rs.fur->partner == ::manager::FurShell::kNone || rs.furSkin.empty())
            continue;
        for (size_t k = 0; k < rs.furSkin[0].size(); ++k) {
            const Vec d = Vec{rs.furSkin[0][k].px, rs.furSkin[0][k].py, rs.furSkin[0][k].pz} - at;
            if (dot(d, d) < best) {
                best = dot(d, d);
                out = {i, k};
            }
        }
    }
    return out;
}

inline bool parseView(const char* s, View& v) {
    if (std::sscanf(s, "t:%f:%f:%f:%f:%f:%f", &v.t.x, &v.t.y, &v.t.z, &v.dist, &v.tilt, &v.turn) == 6) {
        v.anchor = 't';
        return true;
    }
    if (std::sscanf(s, "s%d:%f:%f:%f:%f", &v.mark, &v.dist, &v.tilt, &v.turn, &v.glow) == 5)
        return true;
    v.mark = -1;
    if (std::sscanf(s, "p%d:%f:%f:%f", &v.patch, &v.dist, &v.tilt, &v.turn) == 4)
        return true;
    v.patch = -1;
    return std::sscanf(s, "%c:%f:%f:%f:%f:%f:%f:%f:%f:%f", &v.anchor, &v.e.x, &v.e.y, &v.e.z, &v.t.x, &v.t.y, &v.t.z,
                       &v.d.x, &v.d.y, &v.d.z) == 10;
}

inline void bareFurEntry() {
    const std::uint32_t obj = bossObj();
    const std::int32_t boss = static_cast<std::int32_t>(::gamecore::bossStatGetActiveBoss());
    if (static_cast<std::uint32_t>(boss) == bossRecordOf("CERBERUS"))
        ::gamecore::SCRCerberusArmorBroken(static_cast<std::int32_t>(obj));
    else if (static_cast<std::uint32_t>(boss) == bossRecordOf("LEO"))
        ::SCRLeoArmorBroken(::kernel::ps2mem::ps2ptr<void>(obj));
    else if (static_cast<std::uint32_t>(boss) == bossRecordOf("YAMORI_B"))
        ::SCRFuncYamoriBSendFallKey(obj);
    SDL_Log("[fur-all] state call, colossus 0x%08x", obj);
}

inline void tick(std::uint64_t frameNo) {
    constexpr long kSettle = 20, kGpuSpan = 40, kGpuFrom = 15, kLead = 60;
    struct Clip {
        long at = -1, frames = 0, every = 1;
        int looks[8] = {}, nLooks = 0, rounds = 0;
        std::vector<View> views;
    };
    static const char* const prefix = std::getenv("AOM_FUR_ALL");
    if (prefix == nullptr)
        return;
    ::manager::ModelRenderer::finishAllSkins();
    static Clip slide, move;
    static long states[8] = {}, every = 0;
    static int nStates = 0;
    static int own = 0;
    static bool parsed = false;
    const long f = static_cast<long>(frameNo);
    if (!parsed) {
        parsed = true;
        own = ::kernel::platform::furLayers();
        auto views = [](const char* p, Clip& c) {
            for (; p != nullptr; p = std::strchr(p + 1, '|')) {
                View v;
                if (parseView(p + 1, v))
                    c.views.push_back(v);
                else
                    SDL_Log("[fur-all] not a view: %s", p + 1);
            }
        };
        if (const char* s = std::getenv("AOM_FUR_ALL_SLIDE")) {
            char looks[64] = {};
            if (std::sscanf(s, "%ld|%ld|%63[0-9,]|%d", &slide.at, &slide.frames, looks, &slide.rounds) == 4) {
                for (const char* p = looks; p != nullptr && slide.nLooks < 8; p = std::strchr(p, ',')) {
                    p += *p == ',' ? 1 : 0;
                    slide.looks[slide.nLooks++] = std::atoi(p);
                }
                const char* p = s;
                for (int k = 0; k < 4 && p; ++k)
                    p = std::strchr(k == 0 ? p : p + 1, '|');
                views(p, slide);
            }
        }
        if (const char* s = std::getenv("AOM_FUR_ALL_MOVE");
            s && std::sscanf(s, "%ld|%ld|%ld|", &move.at, &move.frames, &move.every) == 3)
            views(std::strchr(std::strchr(std::strchr(s, '|') + 1, '|') + 1, '|'), move);
        for (const char* s = std::getenv("AOM_FUR_ALL_STATE"); s != nullptr && nStates < 8; s = std::strchr(s, ',')) {
            s += *s == ',' ? 1 : 0;
            states[nStates++] = std::atol(s);
        }
        if (const char* s = std::getenv("AOM_FUR_ALL_LOG"))
            every = std::atol(s);
        if (slide.rounds > 0)
            bgfx::setDebug(BGFX_DEBUG_PROFILER);
    }
    if (f < 3400)
        return;
    player_cheats::invincible().on = true;
    player_cheats::cannotDie().on = true;
    Vec root;
    Axes ax;
    if (!bossPlace(root, ax))
        return;
    if (std::find(states, states + nStates, f) != states + nStates)
        ::gamecore::gcCreateScriptObj(reinterpret_cast<void*>(&bareFurEntry), nullptr,
                                      static_cast<int>(::kernel::rootPtn), 0x10000, 0, 8, nullptr);
    const bool near = (slide.at >= 0 && f >= slide.at - kLead) || (move.at >= 0 && f >= move.at - kLead);
    if (!near && (every <= 0 || f % every != 0))
        return;
    ::gamecore::cutsceneDirector().showShotGizmo = false;
    ::manager::ModelRenderer* const mr = furModel(root);
    Vec lo = root, hi = root;
    const bool boxed = mr != nullptr && furBox(*mr, lo, hi);
    const Vec box = (lo + hi) * 0.5f;
    if (every > 0 && f % every == 0) {
        Vec p;
        player_cheats::position(player_cheats::groupObj(player_cheats::kPlayerGroup), &p.x);
        SDL_Log("[fur-all] f %ld root (%.2f %.2f %.2f) forward (%.2f %.2f) fur %d (%.2f %.2f %.2f)..(%.2f %.2f %.2f) "
                "player (%.2f %.2f %.2f)",
                f, root.x, root.y, root.z, ax.forward.x, ax.forward.z, boxed ? 1 : 0, lo.x, lo.y, lo.z, hi.x, hi.y,
                hi.z, p.x, p.y, p.z);
    }

    static Vec heldRoot, heldBox;
    static Axes held;
    static std::vector<Patch> patches, marks;
    auto offNormal = [](const View& v, Vec n, Vec right) {
        const Vec side = std::fabs(n.y) > 0.9f ? right : unit(cross({0, 1, 0}, n)), up = cross(n, side);
        const float tilt = v.tilt * 0.0174533f, turn = v.turn * 0.0174533f;
        const Vec off = side * std::sin(turn) + up * std::cos(turn);
        return (n * std::cos(tilt) + off * std::sin(tilt)) * v.dist;
    };
    auto aim = [&](const View& v, Vec from, Axes a, float moved) {
        Vec eye, to;
        if (v.patch >= 0 || v.mark >= 0) {
            const std::vector<Patch>& all = v.mark >= 0 ? marks : patches;
            if (all.empty())
                return;
            const Patch& p = all[std::min<size_t>(static_cast<size_t>(std::max(v.patch, v.mark)), all.size() - 1)];
            to = p.c;
            eye = p.c + offNormal(v, p.n, a.right);
        } else {
            eye = from + a.out(v.e + v.d * moved);
            to = from + a.out(v.t + v.d * moved);
        }
        fur_probe::look(&eye.x, &to.x);
    };
    auto shoot = [&](const char* fmt, auto... n) {
        char name[64], path[600];
        std::snprintf(name, sizeof(name), fmt, n...);
        std::snprintf(path, sizeof(path), "%s_%s.png", prefix, name);
        requestFrameShot(path);
    };

    if (move.at >= 0 && !move.views.empty() && f >= move.at - kLead && f < move.at + move.frames) {
        const View& v = move.views[0];
        static Vec smooth;
        if (f < move.at - kLead / 2) {  // the box is from the last frame that drew the fur, so draw it first
            aim({'b', {0, 6, 40}, {}, {}}, root, ax, 0.0f);
            return;
        }
        if (f == move.at - kLead / 2) {
            smooth = box;
            held = ax;
        }
        if (v.anchor == 't') {
            struct Way {
                Vec eye, to;
            };
            static std::vector<Way> way;
            static bool read = false;
            static Tracked on;
            static Vec c, off;
            static const char* const file = std::getenv("AOM_FUR_ALL_PATH");
            const size_t k = static_cast<size_t>(f - (move.at - kLead / 2));
            if (k == 0) {
                if (std::FILE* in = file ? std::fopen(file, "r") : nullptr) {
                    for (Way w; std::fscanf(in, "%f %f %f %f %f %f", &w.eye.x, &w.eye.y, &w.eye.z, &w.to.x, &w.to.y,
                                            &w.to.z) == 6;)
                        way.push_back(w);
                    std::fclose(in);
                    read = true;
                } else if (mr != nullptr) {
                    on = nearestFur(*mr, box + ax.out(v.t));
                }
            }
            if (!read && mr != nullptr && on.surface < mr->surfaceCount() &&
                on.vertex < mr->surface(on.surface).furSkin[0].size()) {
                const auto& p = mr->surface(on.surface).furSkin[0][on.vertex];
                const Vec at = {p.px, p.py, p.pz}, o = offNormal(v, unit({p.nx, p.ny, p.nz}), held.right);
                c = k == 0 ? at : c + (at - c) * 0.3f;
                off = k == 0 ? o : off + (o - off) * 0.05f;
                way.push_back({c + off, c});
                if (std::FILE* out = file ? std::fopen(file, "a") : nullptr) {
                    std::fprintf(out, "%.5f %.5f %.5f %.5f %.5f %.5f\n", way.back().eye.x, way.back().eye.y,
                                 way.back().eye.z, c.x, c.y, c.z);
                    std::fclose(out);
                }
            }
            if (k < way.size())
                fur_probe::look(&way[k].eye.x, &way[k].to.x);
            else if (k == 0)
                SDL_Log("[fur-all] no fur to follow and no path in AOM_FUR_ALL_PATH");
        } else {
            smooth = smooth + (box - smooth) * 0.08f;
            if (v.anchor == 'B') {
                held.forward = unit(held.forward + (ax.forward - held.forward) * 0.05f);
                held.right = {held.forward.z, 0.0f, -held.forward.x};
            }
            aim(v, v.anchor == 'r' ? root : (v.anchor == 'b' ? box : smooth), held,
                static_cast<float>(std::max(f - move.at, 0L)));
        }
        if (f >= move.at && (f - move.at) % move.every == 0) {
            SDL_Log("[fur-all] move %ld clock %lld (%.4f %.4f %.4f) fur (%.4f %.4f %.4f)", f - move.at,
                    static_cast<long long>(::kernel::iosGetTCount()), root.x, root.y, root.z, box.x, box.y, box.z);
            shoot("m_%04ld", f - move.at);
        }
        return;
    }

    if (slide.at < 0 || slide.views.empty() || slide.nLooks == 0 || f < slide.at - kLead)
        return;
    const long s = f - slide.at;
    if (s < 0) {
        ::kernel::platform::furLayers() = 8;  // the shells' skinned vertices are only kept with the setting on
        aim({'b', {0, 6, 40}, {}, {}}, root, ax, 0.0f);
        return;
    }
    if (s == 0) {
        heldRoot = root;
        heldBox = box;
        held = ax;
        if (mr != nullptr) {
            patches = furPatches(*mr);
            marks = furMarks(*mr);
        }
        SDL_Log("[fur-all] slide: root (%.2f %.2f %.2f), fur box %.1f x %.1f x %.1f", root.x, root.y, root.z,
                hi.x - lo.x, hi.y - lo.y, hi.z - lo.z);
        for (size_t k = 0; k < patches.size(); ++k) {
            const Vec c = held.in(patches[k].c - heldBox), r = held.in(patches[k].c - root), n = held.in(patches[k].n);
            SDL_Log("[fur-all] patch %zu: b (%.2f %.2f %.2f) r (%.2f %.2f %.2f) normal (%.2f %.2f %.2f) area %.2f", k,
                    c.x, c.y, c.z, r.x, r.y, r.z, n.x, n.y, n.z, patches[k].area);
        }
    }
    const long block = kSettle + slide.frames, filmed = block * slide.nLooks * static_cast<long>(slide.views.size());
    const long gpu = s - filmed, gpuAll = kGpuSpan * slide.nLooks * slide.rounds;
    eyeglow_probe::holdWorld(gpu < gpuAll);
    if (gpu >= gpuAll) {
        ::kernel::platform::furLayers() = own;
        return;
    }
    if (gpu < 0) {
        const long v = s / (block * slide.nLooks), l = s / block % slide.nLooks, k = s % block - kSettle;
        const View& view = slide.views[static_cast<size_t>(v)];
        ::kernel::platform::furLayers() = slide.looks[l];
        aim(view, view.anchor == 'r' ? heldRoot : heldBox, held, static_cast<float>(std::max(k, 0L)));
        if (view.mark >= 0 && mr != nullptr)
            setGlow(*mr, view.glow);
        if (k >= 0)
            shoot("s%ld_l%ld_%04ld", v, slide.looks[l], k);
        return;
    }
    static float ms[kGpuSpan];
    static int n = 0;
    const long l = gpu / kGpuSpan % slide.nLooks, k = gpu % kGpuSpan;
    ::kernel::platform::furLayers() = slide.looks[l];
    aim(slide.views[0], slide.views[0].anchor == 'r' ? heldRoot : heldBox, held, 0.0f);
    n = k == 0 ? 0 : n;
    if (const bgfx::Stats* st = bgfx::getStats(); k >= kGpuFrom && st && st->gpuTimerFreq)
        ms[n++] = static_cast<float>(static_cast<double>(st->gpuTimeEnd - st->gpuTimeBegin) * 1000.0 /
                                     static_cast<double>(st->gpuTimerFreq));
    if (k == kGpuSpan - 1 && n > 0) {
        std::sort(ms, ms + n);
        SDL_Log("[fur-all] gpu look %d round %ld median %.3f least %.3f ms", slide.looks[l],
                gpu / (kGpuSpan * slide.nLooks), ms[n / 2], ms[0]);
    }
}

}  // namespace aom::dbg::fur_all_probe

#endif  // AOM_DEBUG_TOOLS
