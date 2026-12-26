#pragma once
#if AOM_DEBUG_TOOLS
// Developer mode's colossus surface overlay (docs_site/docs/getting-started/developer-mode.md): every collision
// triangle of the live colossi, their own file and the alias files CharacterClass::collisionObjs holds (wall, weak),
// outlined in the colour of what its attribute word makes it, with a legend. Read-only host tool: the attribute
// fields are the ones DEBUG_disp_collision_attribute_info prints, the grip test is checkGeoCollisionStatus's, and a
// weak or trigger surface's index is the part row SCRGetBossWeakPointIndexFromColAttr would return for it.

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <vector>
#include <SDL.h>
#include "debug_ui.h"
#include "collision_viz.h"
#include "../../manager/geometry/geometry_pointer_struct.h"
#include "../../gamecore/boss/boss_chara_work_struct.h"
#include "../../manager/camera/camera_context_struct.h"
#include "../../gamecore/boss/coop_sigils_backend.h"
#include "../../kernel/platform/mod_lua_backend.h"
#include "../../kernel/render/gs_path1_backend.h"

namespace aom::dbg {
namespace surface_viz {

using ::kernel::ps2mem::ps2ptr;
namespace cs = ::gamecore::coop_sigils;

enum Kind { kWeak, kWeakIdle, kTrigger, kWall, kGrip, kSlip, kOther, kKindCount };
enum Colour { kByKind, kByMaterial, kByPart };

struct KindInfo {
    const char* name;
    const char* means;
    std::uint8_t r, g, b;
};
inline const KindInfo& kindInfo(int k) {
    static const KindInfo kInfo[kKindCount] = {
        {"weak point", "weak bits 54-55 set, live in this mode: the sword's light finds it", 255, 50, 50},
        {"weak point, idle",
         "a weak point not live now: hard-only (bit 56) in Normal or the reverse, or a closed mod point", 150, 90, 170},
        {"trigger", "ETC 27-31 (TRIG_1..5): a trigger the light can find", 255, 225, 40},
        {"push wall", "ACTION 25 or 26 (FALL_WALL, FLY_WALL): pushes the player off", 40, 200, 255},
        {"climbable", "SLIP clear and GRIP or BOSS set: the hands can hold it", 60, 220, 90},
        {"slippery", "SLIP set: the hands slide off", 120, 130, 160},
        {"other", "none of the above", 220, 220, 220},
    };
    return kInfo[k];
}

struct Spot {
    std::uint32_t obj = 0;
    int row = -1;           // the part row, -1 when the boss work has none for it
    int point = 0;          // a mod colossus's point, from 1
    std::uint64_t key = 0;  // weak or trigger bits
    bool trigger = false, hard = false, live = true;
    int tris = 0;
    float sum[3] = {0, 0, 0};
};

struct ObjLine {
    std::uint32_t obj = 0, owner = 0;
    int slot = -1;  // -1 the colossus itself, else its collisionObjs index
    int records = 0, tris = 0;
};

// The triangles of one colossus that share the colour mode's value: a kind, a material or a body part.
struct Group {
    std::uint32_t obj = 0;
    int value = 0, tris = 0;
    std::uint32_t colour = 0;
    float sum[3] = {0, 0, 0};
};

struct Stats {
    bool drawing = false;
    int colossi = 0, tris = 0, skipped = 0;
    int kind[kKindCount] = {};
    std::map<int, int> material, part;
    std::vector<Spot> spots;
    std::vector<ObjLine> objs;
    std::vector<Group> groups;
    std::map<std::uint64_t, std::size_t> groupAt;
};

struct State {
    int colour = kByKind;
    bool labels = true;
    bool was = false;
    std::string logged;  // the counts last logged
    bool logLabels = false;
    Stats st;
};
inline State& state() {
    static State s;
    return s;
}

inline const char* tableName(std::uint32_t table, std::uint32_t count, std::uint32_t idx) {
    if (idx >= count || !::kernel::ps2mem::isMapped(table + idx * 4u, 4))
        return nullptr;
    const std::uint32_t s = *ps2ptr<std::uint32_t>(table + idx * 4u);
    if (s == 0 || !::kernel::ps2mem::isMapped(s, 1))
        return nullptr;
    return ps2ptr<const char>(s);
}
inline const char* materialName(int v) {
    return tableName(cell::manager::collisionMaterialNames,
                     (cell::manager::collisionActionNames - cell::manager::collisionMaterialNames) / 4u,
                     static_cast<std::uint32_t>(v));
}
inline const char* actionName(int v) {
    return tableName(cell::manager::collisionActionNames,
                     (cell::manager::collisionCamPlaceNames - cell::manager::collisionActionNames) / 4u,
                     static_cast<std::uint32_t>(v));
}
inline const char* etcName(int v) {
    return tableName(cell::manager::collisionEtcNames,
                     (cell::manager::collisionDpNames - cell::manager::collisionEtcNames) / 4u,
                     static_cast<std::uint32_t>(v));
}
inline const char* partName(int v) {
    return tableName(cell::manager::collisionPartsNames,
                     (cell::manager::collisionMaterialNames - cell::manager::collisionPartsNames) / 4u,
                     static_cast<std::uint32_t>(v));
}

inline std::uint32_t valueColour(int v) {
    if (v == 0)
        return ::manager::debugColor(150, 150, 150);
    const float h = std::fmod(static_cast<float>(v) * 0.618034f, 1.0f) * 6.0f;
    const float x = 1.0f - std::fabs(std::fmod(h, 2.0f) - 1.0f);
    float rgb[3] = {0, 0, 0};
    const int sector = static_cast<int>(h);
    const int order[6][3] = {{0, 1, 2}, {1, 0, 2}, {2, 0, 1}, {2, 1, 0}, {1, 2, 0}, {0, 2, 1}};
    rgb[order[sector % 6][0]] = 1.0f;
    rgb[order[sector % 6][1]] = x;
    const auto c = [](float f) { return static_cast<std::uint8_t>(60.0f + f * 195.0f); };
    return ::manager::debugColor(c(rgb[0]), c(rgb[1]), c(rgb[2]));
}
inline std::uint32_t kindColour(int k) {
    const KindInfo& i = kindInfo(k);
    return ::manager::debugColor(i.r, i.g, i.b);
}

// The part row whose +0x28 equals `key`, as SCRGetBossWeakPointIndexFromColAttr finds it.
inline int partRow(std::uint32_t obj, std::uint64_t key) {
    if (key == 0)
        return -1;
    char* const o = ps2ptr<char>(obj);
    if (::gamecore::GetSCRCharaAIWorkPtr(o) == nullptr)
        return -1;
    const std::uint32_t work = static_cast<std::uint32_t>(::gamecore::SCRGetBossWork(o));
    if (work == 0 || !::kernel::ps2mem::isMapped(work, sizeof(::gamecore::BossWork)))
        return -1;
    const ::gamecore::BossWork* const bw = ps2ptr<const ::gamecore::BossWork>(work);
    const std::int32_t n = bw->partCount;
    const std::uint32_t defs = bw->partDefs.addr;
    if (n <= 0 || n > 256 || !::kernel::ps2mem::isMapped(defs, static_cast<std::size_t>(n) * 0x58u))
        return -1;
    for (std::int32_t i = 0; i < n; ++i)
        if (ps2ptr<const ::gamecore::BossPartsDamage>(defs)[i].weakAttr == key)
            return i;
    return -1;
}

// A mod colossus's point (numbered from 1, as colossus.weak_define numbers it) that owns attribute record `idx`,
// and whether it is open; 0 for none.
inline int modPoint(std::uint32_t owner, std::uint32_t idx, bool& open) {
#if AOM_MOD_HOOKS
    const ::gamecore::mod_colossus::Slot* const s = ::gamecore::mod_colossus::slotOfObj(owner);
    if (s != nullptr && s->attrTable != 0 && idx >= s->nAttr &&
        idx < s->nAttr + static_cast<std::uint32_t>(s->points)) {
        const int i = static_cast<int>(idx - s->nAttr);
        open = s->pt[i].cls != 0;
        return i + 1;  // Lua's numbering
    }
#else
    (void)owner;
    (void)idx;
#endif
    open = false;
    return 0;
}

struct Record {
    int kind = kOther, spot = -1;
};

inline void walkObject(Stats& st, std::uint32_t obj, std::uint32_t owner, int slot, bool hard, int& budget) {
    const std::uint32_t coll = cs::collInfoOf(obj);
    if (coll == 0 || !::kernel::ps2mem::isMapped(coll, sizeof(::manager::CollisionDbHeader)))
        return;
    const ::manager::CollisionDbHeader* const h = ps2ptr<const ::manager::CollisionDbHeader>(coll);
    const std::uint32_t nRec = cs::attrCount(coll);
    const std::uint32_t recs = h->attributes.addr;
    if (nRec == 0 || nRec > 4096 || recs == 0 || !::kernel::ps2mem::isMapped(recs, nRec * 16u))
        return;
    ObjLine line;
    line.obj = obj;
    line.owner = owner;
    line.slot = slot;
    line.records = static_cast<int>(nRec);

    // Each record is classified once; its triangles share it.
    std::vector<Record> rec(nRec);
    for (std::uint32_t r = 0; r < nRec; ++r) {
        const std::uint64_t a = *ps2ptr<std::uint64_t>(recs + r * 16u);
        const std::uint64_t weak = a & cs::kWeakMask;
        const std::uint64_t trig = a & cs::kTrigMask;
        const std::uint32_t etc =
            static_cast<std::uint32_t>((a & ::manager::kCollisionAttrEtcMask) >> ::manager::kCollisionAttrEtcShift);
        const std::uint32_t action = static_cast<std::uint32_t>((a & ::manager::kCollisionAttrActionMask) >>
                                                                ::manager::kCollisionAttrActionShift);
        bool open = false;
        const int point = obj == owner ? modPoint(owner, r, open) : 0;
        Record& out = rec[r];
        if (weak != 0 || etc >= 27 || point > 0) {
            Spot sp;
            sp.obj = owner;
            sp.trigger = weak == 0 && point == 0;
            sp.key = weak != 0 ? weak : trig;
            sp.hard = (a & cs::kHardBit) != 0;
            sp.point = point;
            sp.row = partRow(owner, sp.key);
            sp.live = (point == 0 || open) && sp.hard == hard;
            out.kind = sp.trigger ? kTrigger : (sp.live ? kWeak : kWeakIdle);
            int found = -1;
            for (std::size_t i = 0; i < st.spots.size(); ++i) {
                const Spot& o = st.spots[i];
                if (o.obj == sp.obj && o.key == sp.key && o.point == sp.point && o.hard == sp.hard &&
                    o.trigger == sp.trigger)
                    found = static_cast<int>(i);
            }
            if (found < 0) {
                st.spots.push_back(sp);
                found = static_cast<int>(st.spots.size()) - 1;
            }
            out.spot = found;
        } else if (action == 25 || action == 26) {
            out.kind = kWall;
        } else if ((a & 2) == 0 && (a & 5) != 0) {
            out.kind = kGrip;
        } else if ((a & 2) != 0) {
            out.kind = kSlip;
        }
    }

    const State& s = state();
    cs::forEachTri(coll, [&](const cs::Tri& t) {
        const std::uint32_t idx = t.attrIndex();
        if (idx >= nRec)
            return;
        if (budget <= 0) {
            ++st.skipped;
            return;
        }
        --budget;
        const std::uint64_t a = *ps2ptr<std::uint64_t>(recs + idx * 16u);
        const int material = static_cast<int>((a >> 10) & 0x1F);
        const int part = static_cast<int>((a >> 4) & 0x3F);
        const Record& r = rec[idx];
        const std::int32_t ent[2] = {static_cast<std::int32_t>(obj), static_cast<std::int32_t>(t.packed())};
        alignas(16) std::int32_t vp[4] = {};
        ::manager::hostCollisionTriangleCorners(ent, vp);
        float v[3][3];
        for (int e = 0; e < 3; ++e)
            std::memcpy(v[e], ps2ptr<float>(static_cast<std::uint32_t>(vp[e])), sizeof v[e]);
        const std::uint32_t c = s.colour == kByMaterial ? valueColour(material)
                                : s.colour == kByPart   ? valueColour(part)
                                                        : kindColour(r.kind);
        for (int e = 0; e < 3; ++e)
            ::manager::debugDraw().line(v[e], v[(e + 1) % 3], c);
        const int value = s.colour == kByMaterial ? material : s.colour == kByPart ? part : r.kind;
        const std::uint64_t gk = (static_cast<std::uint64_t>(owner) << 32) | static_cast<std::uint32_t>(value);
        const auto at = st.groupAt.find(gk);
        std::size_t gi = 0;
        if (at == st.groupAt.end()) {
            Group g;
            g.obj = owner;
            g.value = value;
            g.colour = c;
            gi = st.groups.size();
            st.groups.push_back(g);
            st.groupAt.emplace(gk, gi);
        } else {
            gi = at->second;
        }
        Group& g = st.groups[gi];
        ++g.tris;
        for (int k = 0; k < 3; ++k)
            g.sum[k] += (v[0][k] + v[1][k] + v[2][k]) / 3.0f;
        ++st.kind[r.kind];
        ++st.material[material];
        ++st.part[part];
        ++st.tris;
        ++line.tris;
        if (r.spot >= 0) {
            Spot& sp = st.spots[static_cast<std::size_t>(r.spot)];
            ++sp.tris;
            for (int k = 0; k < 3; ++k)
                sp.sum[k] += (v[0][k] + v[1][k] + v[2][k]) / 3.0f;
        }
    });
    st.objs.push_back(line);
}

inline const char* slotName(int slot) {
    static const char* const kNames[] = {"own", "alias 0", "alias 1", "alias 2", "alias 3"};
    return kNames[slot + 1];
}

inline void logStats(const Stats& st) {
    char buf[1024];
    int n =
        std::snprintf(buf, sizeof buf, "[surface-viz] colossi=%d tris=%d skipped=%d", st.colossi, st.tris, st.skipped);
    for (int k = 0; k < kKindCount && n > 0 && n < static_cast<int>(sizeof buf); ++k)
        n += std::snprintf(buf + n, sizeof buf - static_cast<std::size_t>(n), " %s=%d", kindInfo(k).name, st.kind[k]);
    SDL_Log("%s", buf);
    for (const ObjLine& o : st.objs)
        SDL_Log("[surface-viz]   colossus 0x%08x %s obj 0x%08x: %d attribute records, %d triangles", o.owner,
                slotName(o.slot), o.obj, o.records, o.tris);
    for (const Spot& sp : st.spots) {
        if (sp.tris == 0)
            continue;
        const float d = 1.0f / static_cast<float>(sp.tris);
        SDL_Log("[surface-viz]   %s row %d point %d key 0x%016llx%s%s: %d triangles at (%.1f, %.1f, %.1f)",
                sp.trigger ? "trigger" : "weak", sp.row, sp.point, static_cast<unsigned long long>(sp.key),
                sp.hard ? " hard-only" : "", sp.trigger ? "" : (sp.live ? " live" : " idle"), sp.tris,
                static_cast<double>(sp.sum[0] * d), static_cast<double>(sp.sum[1] * d),
                static_cast<double>(sp.sum[2] * d));
    }
    std::string mats;
    for (const auto& m : st.material) {
        const char* nm = materialName(m.first);
        mats += " " + std::string(nm ? nm : std::to_string(m.first)) + "=" + std::to_string(m.second);
    }
    SDL_Log("[surface-viz]   material:%s", mats.c_str());
}

}  // namespace surface_viz

// Once a frame from frameOverlays, into the DebugDraw line layer.
inline void surfaceVizFrame() {
    namespace sv = surface_viz;
    sv::State& s = sv::state();
    const bool on = ::kernel::platform::modsSurfaceOverlay() && ::kernel::platform::modsDeveloperMode();
    if (on != s.was) {
        SDL_Log("[surface-viz] %s", on ? "on" : "off");
        const auto nm = [](const char* n) { return n ? n : "?"; };
        if (on)
            SDL_Log("[surface-viz] the game's names: ACTION 25 %s, 26 %s; ETC 27..31 %s %s %s %s %s",
                    nm(sv::actionName(25)), nm(sv::actionName(26)), nm(sv::etcName(27)), nm(sv::etcName(28)),
                    nm(sv::etcName(29)), nm(sv::etcName(30)), nm(sv::etcName(31)));
        s.was = on;
        s.logged.clear();
    }
    s.st = sv::Stats{};
    if (!on)
        return;
    s.st.drawing = true;
    const bool hard = ::gamecore::getGameHardMode() != 0;
    std::int32_t boss[16];
    const int n = ::kernel::isysGroupCollect(
        static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->bossGroup)), boss, 16);
    int budget = 10000;  // 3 lines each; DebugDraw holds 32768 lines a frame
    for (int i = 0; i < n; ++i) {
        const std::uint32_t obj = static_cast<std::uint32_t>(boss[i]);
        if (obj == 0)
            continue;
        ++s.st.colossi;
        sv::walkObject(s.st, obj, obj, -1, hard, budget);
        ::manager::CharacterClass* const cc = ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<std::uint8_t>(obj));
        if (cc == nullptr)
            continue;
        for (int k = 0; k < 4; ++k) {
            const std::uint32_t alias = static_cast<std::uint32_t>(cc->collisionObjs[k]);
            if (alias != 0 && alias != obj)
                sv::walkObject(s.st, alias, obj, k, hard, budget);
        }
    }
    std::string counts =
        std::to_string(s.colour) + ":" + std::to_string(s.st.colossi) + "/" + std::to_string(s.st.skipped);
    for (int k = 0; k < sv::kKindCount; ++k)
        counts += "/" + std::to_string(s.st.kind[k]);
    if (counts != s.logged) {
        s.logged = counts;
        s.logLabels = true;
        sv::logStats(s.st);
    }
}

}  // namespace aom::dbg

namespace manager {

inline void DebugUI::drawSurfaceViz() {
#if HAS_IMGUI
    namespace sv = ::aom::dbg::surface_viz;
    sv::State& s = sv::state();
    const sv::Stats& st = s.st;
    if (!st.drawing)
        return;

    // Projected through the camera context view 254 takes later this frame (runtime.h frameEnd);
    // GsPath1Backend::view0 still holds frameBegin's default camera here.
    const std::uint32_t ctx = ::manager::g_cameraContextArray[0];
    if (s.labels && ctx != 0 &&
        ::kernel::ps2mem::isMapped(ctx + static_cast<std::uint32_t>(offsetof(::manager::CameraContext, viewMatrix)),
                                   0x80u)) {
        float view[16], proj[16];
        std::memcpy(view, ::kernel::ps2mem::ps2ptr<const ::manager::CameraContext>(ctx)->viewMatrix, sizeof view);
        ::kernel::GsPath1Backend::hostProjOfClip(
            ::kernel::ps2mem::ps2ptr<const ::manager::CameraContext>(ctx)->clipMatrix, proj);
        std::uint16_t rx = 0, ry = 0, rw = 0, rh = 0;
        ::kernel::getGsVramBackend().presentRect(rx, ry, rw, rh);
        if (rw == 0 || rh == 0) {
            const float px = ::manager::imguiBgfxPixelsPerUnit();
            rw = static_cast<std::uint16_t>(ImGui::GetIO().DisplaySize.x * px);
            rh = static_cast<std::uint16_t>(ImGui::GetIO().DisplaySize.y * px);
        }
        ImDrawList* dl = ImGui::GetBackgroundDrawList();  // under the tool windows
        const bool logNow = s.logLabels;
        s.logLabels = false;
        std::vector<ImVec4> placed;
        const auto label = [&](const float* sum, int tris, std::uint32_t colour, const char* text) {
            if (tris == 0)
                return;
            const float w[4] = {sum[0] / tris, sum[1] / tris, sum[2] / tris, 1.0f};
            float e[4], c[4];
            for (int i = 0; i < 4; ++i)
                e[i] = view[i] * w[0] + view[4 + i] * w[1] + view[8 + i] * w[2] + view[12 + i] * w[3];
            for (int i = 0; i < 4; ++i)
                c[i] = proj[i] * e[0] + proj[4 + i] * e[1] + proj[8 + i] * e[2] + proj[12 + i] * e[3];
            const bool front = c[3] > 1e-4f;
            const float x = front ? static_cast<float>(rx) + (c[0] / c[3] * 0.5f + 0.5f) * static_cast<float>(rw) : 0;
            const float y = front ? static_cast<float>(ry) + (0.5f - c[1] / c[3] * 0.5f) * static_cast<float>(rh) : 0;
            if (logNow)
                SDL_Log("[surface-viz]   label \"%s\" world (%.1f, %.1f, %.1f) screen %s(%.0f, %.0f)", text,
                        static_cast<double>(w[0]), static_cast<double>(w[1]), static_cast<double>(w[2]),
                        front ? "" : "behind ", static_cast<double>(x), static_cast<double>(y));
            if (!front)
                return;
            const ImVec2 sz = ImGui::CalcTextSize(text);
            const float px = ::manager::imguiBgfxPixelsPerUnit();
            ImVec2 at(x / px - sz.x * 0.5f, y / px - sz.y * 0.5f);
            // Labels whose centroids coincide (a weak point and its hard-only twin) stack downwards.
            for (bool moved = true; moved;) {
                moved = false;
                for (const ImVec4& r : placed)
                    if (at.x < r.z && at.x + sz.x > r.x && at.y < r.w && at.y + sz.y > r.y) {
                        at.y = r.w;
                        moved = true;
                    }
            }
            placed.push_back(ImVec4(at.x, at.y, at.x + sz.x, at.y + sz.y));
            dl->AddText(ImVec2(at.x + 1, at.y + 1), IM_COL32(0, 0, 0, 220), text);
            dl->AddText(at, colour | 0xFF000000u, text);
        };
        char text[64];
        for (const sv::Group& g : st.groups) {
            if (s.colour == sv::kByKind) {
                if (g.value == sv::kWeak || g.value == sv::kWeakIdle || g.value == sv::kTrigger)
                    continue;  // each spot below is named on its own
                std::snprintf(text, sizeof text, "%s", sv::kindInfo(g.value).name);
            } else {
                const char* nm = s.colour == sv::kByMaterial ? sv::materialName(g.value) : sv::partName(g.value);
                std::snprintf(text, sizeof text, "%d %s", g.value, nm ? nm : "?");
            }
            label(g.sum, g.tris, g.colour, text);
        }
        if (s.colour == sv::kByKind) {
            for (const sv::Spot& sp : st.spots) {
                if (sp.point > 0)
                    std::snprintf(text, sizeof text, "point %d%s", sp.point, sp.live ? "" : " (closed)");
                else
                    std::snprintf(text, sizeof text, "%s %d%s", sp.trigger ? "trigger" : "weak", sp.row,
                                  sp.hard ? " (hard)" : "");
                label(sp.sum, sp.tris,
                      sv::kindColour(sp.trigger ? sv::kTrigger : (sp.live ? sv::kWeak : sv::kWeakIdle)), text);
            }
        }
    }

    ImGuiDrv::SetNextWindowSize(ImVec2(430, 460), ImGuiCond_FirstUseEver);
    bool open = true;
    if (ImGuiDrv::Begin("Colossus surfaces", &open)) {
        static const char* const kModes[] = {"What it does", "Material", "Body part"};
        ImGuiDrv::SetNextItemWidth(160.0f);
        ImGuiDrv::Combo("Colour by", &s.colour, kModes, 3);
        ImGui::SameLine();
        ImGuiDrv::Checkbox("Labels", &s.labels);
        ImGui::Text("%d colossi, %d triangles", st.colossi, st.tris);
        if (st.skipped > 0)
            ImGui::TextColored(ImVec4(1.0f, 0.6f, 0.4f, 1.0f), "%d triangles over the frame's budget not drawn",
                               st.skipped);
        ImGui::Separator();
        const auto swatch = [](std::uint32_t abgr) {
            ImGui::ColorButton("##c",
                               ImVec4(static_cast<float>(abgr & 0xFF) / 255.0f,
                                      static_cast<float>((abgr >> 8) & 0xFF) / 255.0f,
                                      static_cast<float>((abgr >> 16) & 0xFF) / 255.0f, 1.0f),
                               ImGuiColorEditFlags_NoTooltip, ImGuiDrv::px(14, 14));
            ImGui::SameLine();
        };
        int id = 0;
        if (s.colour == sv::kByKind) {
            for (int k = 0; k < sv::kKindCount; ++k) {
                ImGui::PushID(id++);
                swatch(sv::kindColour(k));
                ImGui::Text("%-18s %5d", sv::kindInfo(k).name, st.kind[k]);
                if (ImGui::IsItemHovered())
                    ImGui::SetTooltip("%s", sv::kindInfo(k).means);
                ImGui::PopID();
            }
        } else {
            const std::map<int, int>& m = s.colour == sv::kByMaterial ? st.material : st.part;
            for (const auto& v : m) {
                ImGui::PushID(id++);
                swatch(sv::valueColour(v.first));
                const char* nm = s.colour == sv::kByMaterial ? sv::materialName(v.first) : sv::partName(v.first);
                ImGui::Text("%2d %-18s %5d", v.first, nm ? nm : "?", v.second);
                ImGui::PopID();
            }
        }
        if (!st.spots.empty()) {
            ImGui::Separator();
            ImGui::TextUnformatted("Weak points and triggers");
            for (const sv::Spot& sp : st.spots) {
                if (sp.tris == 0)
                    continue;
                if (sp.point > 0)
                    ImGui::Text("point %d (part row %d): %s, %d triangles", sp.point, sp.row,
                                sp.live ? "open" : "closed", sp.tris);
                else
                    ImGui::Text("%s, part row %d%s: %s, %d triangles", sp.trigger ? "trigger" : "weak point", sp.row,
                                sp.hard ? ", hard only" : "", sp.trigger || sp.live ? "live" : "idle", sp.tris);
            }
        }
        ImGui::Separator();
        for (const sv::ObjLine& o : st.objs)
            ImGui::TextDisabled("0x%08x %s: %d records, %d triangles", o.owner, sv::slotName(o.slot), o.records,
                                o.tris);
    }
    ImGuiDrv::End();
    if (!open)
        ::kernel::platform::modsSetSurfaceOverlay(false);
#endif
}

}  // namespace manager
#endif  // AOM_DEBUG_TOOLS
