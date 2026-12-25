#pragma once
#if AOM_DEBUG_TOOLS  // whole file: host debug tools (CMake AOM_DEBUG_TOOLS)
// F1 Render > Eye glow tuning: live overrides of the eye_glow setting (manager/geometry/eye_glow_backend.h), and
// the colossus freeze. Freeze leaves every bossGroup object's sub-thread asleep (kernel::wakeHold), so its script,
// AI, motion and geometry stop where they are while the display list keeps drawing it; its letters are discarded
// each frame, as execObjectWithNonTaskSwitch's pause path does. The eye force writes a mode record's colours
// through texScaleClut after the colossus's thread (kernel::wakeAfter), so it wins over updateEyeWork.
#include <SDL.h>
#include <cstdint>
#include <cstring>
#include "debug_ui.h"
#include "../harness/eye_glow_values.h"
#include "../../manager/geometry/eye_glow_backend.h"
#include "../../gamecore/animation/scr_eye_sheet_struct.h"
#include "../../manager/sprite/tex_list_def_struct.h"

namespace aom::dbg::colossus_freeze {

namespace ev = ::aom::dbg::eyeglow_values;
using ::kernel::ps2mem::isMapped;
using ::kernel::ps2mem::ps2ptr;

constexpr int kMaxBosses = 16;

// The live bossGroup members, read off the group's node chain (no walk is opened: the hooks run between the
// scheduler's own walks).
inline int bossObjects(std::int32_t* out) {
    auto& mgr = ::kernel::getIsysManager();
    const std::int32_t key =
        static_cast<std::int32_t>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->bossGroup)));
    const auto it = mgr.groupKeyMap.find(key);
    if (it == mgr.groupKeyMap.end())
        return 0;
    int n = 0;
    for (std::uint16_t i = mgr.groups[it->second].firstLink; i != 0 && i < ::kernel::ISYS_MAX_NODES && n < kMaxBosses;
         i = mgr.nodes[i].nextLink)
        if (mgr.nodes[i].objDataPtr != 0 && mgr.nodes[i].deleteFlag == 0)
            out[n++] = mgr.nodes[i].objDataPtr;
    return n;
}

inline bool isBoss(std::int32_t obj) {
    std::int32_t b[kMaxBosses];
    const int n = bossObjects(b);
    for (int i = 0; i < n; ++i)
        if (b[i] == obj)
            return true;
    return false;
}

// A sheet reference as updateEyeWork resolves it: the record, or with `head` the sheet's data base.
inline std::uint32_t resolve(std::uint32_t ref, bool head = false) {
    if (ref < 0x100000u || !isMapped(ref, 4))
        return 0;
    const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
    if (tag.back() == 0 || !isMapped(ref - tag.back(), 4))
        return 0;
    const std::uint32_t base = *ps2ptr<std::uint32_t>(ref - tag.back());
    if (base == 0 || base == static_cast<std::uint32_t>(::gamecore::DldSysUndefSymbol) || !isMapped(base, 0x14))
        return 0;
    const ::kernel::SheetHeader* h = ps2ptr<::kernel::SheetHeader>(base);
    if (head)
        return h->dataAdrs;
    return h->dataAdrs + tag.index() * h->type->recordSize;
}

// One eye mode record and its first entry's colour.
struct Mode {
    std::uint32_t rec = 0;
    float rgba[4] = {};
};
struct Seen {
    std::int32_t obj = 0;
    Mode modes[32];
    int count = 0;
    int dark = -1, lit = -1, attack = -1;
};
inline Seen& seen() {
    static Seen s;
    return s;
}

// The mode records reachable from the eye work's goal and current ones through their transition lists.
inline void collectModes(std::int32_t obj, Seen& s) {
    s = Seen{};
    s.obj = obj;
    void* const o = reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(obj)));
    if (::gamecore::CheckSCRCharaAIWorkPtr(o) == 0)
        return;
    ::gamecore::SCRDataCtrlWork* const dw = ::gamecore::getSCRDataCtrlWork(o);
    const std::uint32_t ew = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(dw->eyeWork));
    if (!isMapped(ew, 8))
        return;
    const std::uint32_t finish =
        *ps2ptr<std::uint32_t>(::kernel::xff_import::resolveImport("SCRConditionDef_ORIENT_FINISH"));
    std::uint32_t queue[32] = {dw->eyeMode.addr, dw->eyeDef.addr};
    int qn = 2;
    for (int qi = 0; qi < qn && s.count < 32; ++qi) {
        const std::uint32_t rec = queue[qi];
        if (rec == 0 || !isMapped(rec, 8))
            continue;
        bool dup = false;
        for (int k = 0; k < s.count; ++k)
            dup = dup || s.modes[k].rec == rec;
        if (dup)
            continue;
        Mode& m = s.modes[s.count++];
        m.rec = rec;
        const std::uint32_t entry = resolve(rec);
        if (entry != 0 && resolve(entry, true) != 0 && isMapped(entry + 4u, 16))
            std::memcpy(m.rgba, ps2ptr<const ::gamecore::SCREyeStatus>(entry)->clutScale, 16);
        const std::uint32_t table = resolve(rec + 4u);
        for (std::uint32_t row = table, k = 0; row != 0 && k < 32; row += 12u, ++k) {
            const std::uint32_t cond = resolve(row);
            if (cond == finish || cond == 0)
                break;
            const std::uint32_t next = resolve(row + 4u);
            if (next != 0 && qn < 32)
                queue[qn++] = next;
        }
    }
    float bestLit = -1e9f, bestAttack = -1e9f;
    for (int k = 0; k < s.count; ++k) {
        const float* c = s.modes[k].rgba;
        if (c[0] + c[1] + c[2] < 0.05f) {
            if (s.dark < 0)
                s.dark = k;
        } else if (c[0] > c[2]) {
            if (c[0] - c[2] > bestAttack) {
                bestAttack = c[0] - c[2];
                s.attack = k;
            }
        } else if (c[2] - c[0] > bestLit) {
            bestLit = c[2] - c[0];
            s.lit = k;
        }
    }
}

// Every entry of mode `rec` (at most 5, as updateEyeWork walks them) scales its texture's CLUT to its target.
inline void applyMode(std::uint32_t rec) {
    std::uint32_t entry = resolve(rec);
    for (int n = 0; entry != 0 && n < 5; ++n, entry += 24u) {
        const std::uint32_t head = resolve(entry, true);
        if (head == 0 || !isMapped(head + 12u, 4) || !isMapped(entry + 4u, 16))
            break;
        const std::uint32_t tex = ps2ptr<const ::manager::TexListDef>(head)->texture;
        if (tex == 0)
            break;
        alignas(16) float q[4];
        std::memcpy(q, ps2ptr<const ::gamecore::SCREyeStatus>(entry)->clutScale, 16);
        ::texScaleClut(ps2ptr<std::uint8_t>(tex), q);
    }
}

struct Stats {
    std::uint32_t held = 0, forced = 0;
};
inline Stats& stats() {
    static Stats s;
    return s;
}

inline bool hold(std::int32_t obj) {
    if (!ev::freeze().on || !isBoss(obj))
        return false;
    ::kernel::isysLetterObjDiscardLetterAll(obj);
    if (stats().held++ % 600 == 0)
        SDL_Log("[colossus-freeze] holding obj=0x%08x (%u held wakes)", static_cast<unsigned>(obj), stats().held);
    return true;
}

inline void after(std::int32_t obj) {
    const ev::EyeForce f = ev::freeze().eyes;
    if (f == ev::EyeForce::Auto || !isBoss(obj))
        return;
    Seen& s = seen();
    collectModes(obj, s);
    const int k = f == ev::EyeForce::Dark ? s.dark : (f == ev::EyeForce::Lit ? s.lit : s.attack);
    if (k < 0)
        return;
    applyMode(s.modes[k].rec);
    if (stats().forced++ % 600 == 0)
        SDL_Log("[colossus-freeze] eyes %s: mode %d of %d (%.2f %.2f %.2f %.2f)",
                ev::kEyeForceNames[static_cast<int>(f)], k, s.count, s.modes[k].rgba[0], s.modes[k].rgba[1],
                s.modes[k].rgba[2], s.modes[k].rgba[3]);
}

inline bool install() {
    ::kernel::wakeHold = &hold;
    ::kernel::wakeAfter = &after;
    return true;
}
inline const bool kInstalled = install();

}  // namespace aom::dbg::colossus_freeze

namespace manager {

inline void DebugUI::drawEyeGlow() {
    namespace cf = ::aom::dbg::colossus_freeze;
    namespace ev = ::aom::dbg::eyeglow_values;
    namespace eg = ::manager::eyeglow;
#if HAS_IMGUI
    if (!ImGuiDrv::shown(showEyeGlow))
        return;
    ImGuiDrv::SetNextWindowSize(ImVec2(460, 640), ImGuiCond_FirstUseEver);
    if (!ImGuiDrv::Begin("Eye glow tuning", &showEyeGlow)) {
        ImGuiDrv::End();
        return;
    }
    eg::Tune& t = eg::tune();
    static const char* const kVariants[] = {"setting (eye_glow)", "0 original",     "1 unlit", "2 soft halo", "3 bloom",
                                            "4 halo + bloom",     "5 pulsing bloom"};
    int pick = eg::debugVariant() + 1;
    if (ImGuiDrv::Combo("Variant", &pick, kVariants, 7))
        eg::debugVariant() = pick - 1;
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("setting: on draws variant 4, off variant 0 (Options > Graphics, eye_glow).");
    const int v = eg::variant();
    ImGui::SeparatorText("Eye surface (every variant)");
    ImGuiDrv::SliderFloat("Eye brightness", &t.eyeBrightness, 0.0f, 4.0f, "%.2f");
    ImGuiDrv::SliderFloat("Eye contrast", &t.eyeContrast, 0.5f, 3.0f, "%.2f");
    ImGui::SeparatorText("Glow");
    const bool anyGlow = eg::halo() || eg::bloom();
    ImGui::BeginDisabled(!anyGlow);
    ImGuiDrv::SliderFloat("Strength", &t.strength, 0.0f, 3.0f, "%.2f");
    ImGuiDrv::SliderFloat("Tint red", &t.tint[0], 0.0f, 2.0f, "%.2f");
    ImGuiDrv::SliderFloat("Tint green", &t.tint[1], 0.0f, 2.0f, "%.2f");
    ImGuiDrv::SliderFloat("Tint blue", &t.tint[2], 0.0f, 2.0f, "%.2f");
    ImGui::EndDisabled();
    if (v == 1)
        ImGui::TextDisabled("Unlit has no tunables: the eye shows its texel, unshaded.");
    ImGui::SeparatorText("Halo (variants 2, 4)");
    ImGui::BeginDisabled(!eg::halo());
    ImGuiDrv::SliderFloat("Halo size (eye radii)", &t.haloSize, 0.5f, 10.0f, "%.2f");
    ImGuiDrv::SliderFloat("Halo pull to camera (eye radii)", &t.haloPull, 0.0f, 20.0f, "%.2f");
    ImGuiDrv::SliderFloat("Halo strength", &t.haloStrength, 0.0f, 2.0f, "%.3f");
    ImGuiDrv::Checkbox("Halo depth test", &t.haloDepth);
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("On: the colossus's body hides the halo where it is in front. Off: always on top.");
    ImGui::EndDisabled();
    ImGui::SeparatorText("Bloom (variants 3, 4, 5)");
    ImGui::BeginDisabled(!eg::bloom());
    ImGuiDrv::SliderFloat("Bloom gain", &t.bloomGain, 0.0f, 16.0f, "%.2f");
    ImGuiDrv::SliderFloat("Bloom core (narrow blur share)", &t.bloomCore, 0.0f, 2.0f, "%.2f");
    ImGuiDrv::SliderFloat("Bloom width (wide blur step)", &t.bloomWidth, 0.5f, 10.0f, "%.2f");
    ImGui::EndDisabled();
    ImGui::SeparatorText("Pulse (variant 5)");
    ImGui::BeginDisabled(v != 5);
    ImGuiDrv::SliderFloat("Pulse period (frames)", &t.pulsePeriod, 10.0f, 600.0f, "%.0f");
    ImGuiDrv::SliderFloat("Pulse depth", &t.pulseDepth, 0.0f, 1.0f, "%.2f");
    ImGui::EndDisabled();
    ImGui::Separator();
    if (ImGuiDrv::Button("Reset to defaults")) {
        t = eg::Tune{};
        eg::debugVariant() = -1;
    }
    ImGui::SameLine();
    if (ImGuiDrv::Button("Copy values")) {
        const std::string l = ev::line();
        SDL_SetClipboardText(l.c_str());
        SDL_Log("[eye-glow] values: %s", l.c_str());
    }
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("Puts one line with every value on the clipboard and in the log.");

    ImGui::SeparatorText("Colossus");
    ev::Freeze& fz = ev::freeze();
    ImGuiDrv::Checkbox("Freeze colossus", &fz.on);
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("Stops the colossus's script, AI, motion and animation where they are; it keeps\n"
                          "drawing and its collision stays put. Off resumes it from the same frame.");
    int e = static_cast<int>(fz.eyes);
    static const char* const kEyes[] = {"auto (the game's)", "dark", "lit", "attack (orange)"};
    if (ImGuiDrv::Combo("Eyes", &e, kEyes, 4))
        fz.eyes = static_cast<ev::EyeForce>(e);
    std::int32_t b[cf::kMaxBosses];
    const int nb = cf::bossObjects(b);
    if (fz.eyes == ev::EyeForce::Auto && nb > 0)
        cf::collectModes(b[0], cf::seen());
    const cf::Seen& s = cf::seen();
    if (fz.eyes != ev::EyeForce::Auto) {
        const int k = fz.eyes == ev::EyeForce::Dark ? s.dark : (fz.eyes == ev::EyeForce::Lit ? s.lit : s.attack);
        if (k < 0)
            ImGui::TextDisabled("This colossus's eye modes have no such colour.");
    }
    ImGui::Text("Colossus objects: %d   held wakes: %u   eye writes: %u", nb, cf::stats().held, cf::stats().forced);
    for (int k = 0; k < s.count; ++k)
        ImGui::TextDisabled("eye mode %d: %.2f %.2f %.2f %.2f%s", k, s.modes[k].rgba[0], s.modes[k].rgba[1],
                            s.modes[k].rgba[2], s.modes[k].rgba[3],
                            k == s.dark ? "  (dark)" : (k == s.lit ? "  (lit)" : (k == s.attack ? "  (attack)" : "")));
    ImGuiDrv::End();
#endif
}

}  // namespace manager
#endif  // AOM_DEBUG_TOOLS
