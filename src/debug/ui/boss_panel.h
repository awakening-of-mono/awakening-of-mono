#pragma once
#if AOM_DEBUG_TOOLS

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <SDL.h>
#include "debug_ui.h"
#include "../warp_boss_backend.h"
#include "../harness/grab_probe.h"
#include "../harness/post_kill_probe.h"
#include "../harness/coop_opt_probe.h"
#include "../../gamecore/boss/boss_status_struct.h"
#include "../../gamecore/boss/boss_chara_work_struct.h"
#include "../../gamecore/ui/achievements_backend.h"

namespace manager {
namespace boss_panel_detail {

inline std::uint32_t rd32(std::uint32_t a) {
    return ::kernel::xff_import::rd32(a);
}
inline float rdf(std::uint32_t a) {
    const std::uint32_t w = rd32(a);
    float f;
    std::memcpy(&f, &w, 4);
    return f;
}
inline bool plausible(std::uint32_t a) {
    return a >= 0x10000u && a < ::kernel::ps2mem::HOST_REGIONS_END;
}

constexpr std::uint32_t kGameflowState = cell::gamecore::gameflowState;  // st_gameflow's state cell, .bss+0xC70
constexpr std::uint32_t kGlowSlots = cell::gamecore::glowSlots;          // weak-point glow slots, .bss+0x6700, 8 x 0x78

struct Part {
    std::uint32_t attr = 0;
    std::uint64_t weakAttr = 0;
    float maxLife = 0, damage = 0, ratio = 0;
    std::uint32_t hit = 0;
};

struct State {
    std::uint32_t obj = 0, row = 0, work = 0;
    int32_t rowIndex = -1;
    int fan = 0;  // 1..16, the warp_boss_backend numbering
    long aliveFlag = -1, bootFlag = -1;
    std::uint32_t aliveIdx = 0, bootIdx = 0, area = 0, shrineStage = 0;
    float playerMaxHp = 0, playerMaxGrip = 0;
    float life = 0, maxLife = 0;
    std::uint32_t deathNext = 0, debugDead = 0;
    int32_t partCount = 0;
    std::uint32_t partDefs = 0, partStates = 0, partCountRaw = 0;
    Part parts[64];
    float pos[3] = {0, 0, 0};
    std::uint32_t motion = 0, motionWords[4] = {0, 0, 0, 0}, mode = 0;
    std::uint32_t gameflow = 0;
};

inline State read() {
    State s;
    s.gameflow = rd32(kGameflowState);
    s.row = static_cast<std::uint32_t>(::gamecore::bossStatGetActiveBoss());
    const std::uint32_t rows = ::aom::dbg::bossSheetRows();
    if (s.row && rows && s.row >= rows && (s.row - rows) % std::uint32_t{sizeof(::gamecore::BossStatus)} == 0) {
        s.rowIndex = static_cast<int32_t>((s.row - rows) / std::uint32_t{sizeof(::gamecore::BossStatus)});
        for (int n = 1; n <= 16; ++n)
            if (::aom::dbg::bossRowIndex(n) == s.rowIndex)
                s.fan = n;
    }
    if (plausible(s.row)) {
        const ::gamecore::BossStatus* const b = ::kernel::ps2mem::ps2ptr<const ::gamecore::BossStatus>(s.row);
        s.aliveIdx = b->deadFlag;
        s.bootIdx = b->bootFlag;
        s.aliveFlag = ::gamecore::_gameFlagChk(s.aliveIdx);
        s.bootFlag = ::gamecore::_gameFlagChk(s.bootIdx);
        s.area = b->area;
        s.shrineStage = b->hokoraStage;
        s.playerMaxHp = b->fightMaxHp;
        s.playerMaxGrip = b->fightMaxGrip;
    }
    s.obj = static_cast<std::uint32_t>(::gamecore::GAMEUTIL_get_boss_obj());
    if (!plausible(s.obj)) {
        s.obj = 0;
        return s;
    }
    const char* const o = reinterpret_cast<const char*>(static_cast<std::uintptr_t>(s.obj));
    const std::uint32_t lc = static_cast<std::uint32_t>(static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(s.obj))))));
    if (plausible(lc))
        for (int i = 0; i < 3; ++i)
            s.pos[i] = rdf(lc + 0x10u + 4u * i);
    const std::uint32_t cc = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(s.obj)))));
    if (plausible(cc)) {
        s.motion = rd32(cc + 0x1C0u);
        if (plausible(s.motion))
            for (int i = 0; i < 4; ++i)
                s.motionWords[i] = rd32(s.motion + 4u * i);
    }
    const std::uint32_t dc = static_cast<std::uint32_t>(
        reinterpret_cast<std::uintptr_t>(::gamecore::getSCRDataCtrlWork(const_cast<char*>(o))));
    ::gamecore::SCRDataCtrlWork* const dcObj = ::kernel::ps2mem::ps2ptr<::gamecore::SCRDataCtrlWork>(dc);
    if (plausible(dc))
        s.mode = dcObj->nowMode.addr;
    // A boss object with no AI script has no AI work (preview --boss 4, 6, 10).
    s.work = ::gamecore::GetSCRCharaAIWorkPtr(const_cast<char*>(o))
                 ? static_cast<std::uint32_t>(::gamecore::SCRGetBossWork(o))
                 : 0u;
    if (!plausible(s.work)) {
        s.work = 0;
        return s;
    }
    const ::gamecore::BossWork* const bossWork = ::kernel::ps2mem::ps2ptr<const ::gamecore::BossWork>(s.work);
    s.maxLife = bossWork->maxLife;
    s.life = bossWork->life;
    s.deathNext = bossWork->absoluteDeath;
    s.debugDead = bossWork->deadMotionFlag;
    const std::uint32_t defs = s.partDefs = bossWork->partDefs.addr;
    const std::uint32_t states = s.partStates = bossWork->saveArea;
    s.partCountRaw = static_cast<std::uint32_t>(bossWork->partCount);
    s.partCount = static_cast<std::int32_t>(s.partCountRaw);
    if (s.partCount < 0 || s.partCount > 64 || !plausible(defs) || !plausible(states))
        s.partCount = 0;
    for (int32_t i = 0; i < s.partCount; ++i) {
        Part& p = s.parts[i];
        const ::gamecore::BossPartsDamage* const def =
            ::kernel::ps2mem::ps2ptr<const ::gamecore::BossPartsDamage>(defs) + i;
        p.attr = def->partAttr;
        p.weakAttr = def->weakAttr;
        p.maxLife = def->maxLife;
        p.damage = rdf(states + 0x24u + 8u * static_cast<std::uint32_t>(i));
        p.hit = rd32(states + 0x28u + 8u * static_cast<std::uint32_t>(i));
        p.ratio = ::gamecore::getBossPartsLifeRatio(s.obj, p.attr);
    }
    return s;
}

inline const char* bossName(const State& s) {
    return s.fan ? ::aom::dbg::bossNames()[s.fan - 1].fanName : "?";
}

inline bool canKill(const State& s) {
    if (!s.obj || !s.work || s.life <= 0.0f || s.debugDead)
        return false;
    const std::uint8_t type = ::kernel::ps2mem::ps2ptr<::kernel::IsysObj>(s.obj)->type;
    return type == 0x09 || type == 0x16;  // RequestCharacterMotionShiftFunc's character types
}

inline void kill(const State& s) {
    ::gamecore::achievements::taint("debug kill of the colossus");
    if (canKill(s))
        ::gamecore::SCRBossDebugDeath(reinterpret_cast<void*>(static_cast<std::uintptr_t>(s.obj)));
}

inline void log(const char* tag, const State& s) {
    SDL_Log("[boss-panel] %s row=%d (%s) rowAdr=0x%08x alive=%ld(flag %u) boot=%ld(flag %u) area=%u "
            "shrineStage=%u playerMax=%.0f/%.0f obj=0x%08x work=0x%08x life=%.2f/%.2f deathNext=%u "
            "debugDead=%u pos=(%.2f,%.2f,%.2f) motion=0x%08x [%08x %08x %08x %08x] mode=0x%08x "
            "gameflow=%u parts=%d (raw %u defs 0x%08x states 0x%08x)",
            tag, s.rowIndex, bossName(s), s.row, s.aliveFlag, s.aliveIdx, s.bootFlag, s.bootIdx, s.area, s.shrineStage,
            s.playerMaxHp, s.playerMaxGrip, s.obj, s.work, s.life, s.maxLife, s.deathNext, s.debugDead, s.pos[0],
            s.pos[1], s.pos[2], s.motion, s.motionWords[0], s.motionWords[1], s.motionWords[2], s.motionWords[3],
            s.mode, s.gameflow, s.partCount, s.partCountRaw, s.partDefs, s.partStates);
    for (int32_t i = 0; i < s.partCount; ++i) {
        const Part& p = s.parts[i];
        SDL_Log("[boss-panel]   part %d attr=0x%03x weak=0x%016llx life=%.2f/%.2f ratio=%.3f hit=%u", i, p.attr,
                static_cast<unsigned long long>(p.weakAttr), p.maxLife - p.damage, p.maxLife, p.ratio, p.hit);
    }
}

inline long envFrame(const char* name) {
    const char* e = std::getenv(name);
    return e ? std::strtol(e, nullptr, 10) : -1L;
}

inline void selfTest(long frame) {
    static const long test = envFrame("AOM_BOSS_PANEL_TEST");
    static const long killAt = envFrame("AOM_BOSS_PANEL_KILL");
    if (test < 0 && killAt < 0)
        return;
    if (frame == test)
        log("sample1", read());
    if (frame == test + 30)
        log("sample2", read());
    if (killAt < 0 || frame < killAt)
        return;
    static State last;
    const State s = read();
    if (frame == killAt) {
        log("beforeKill", s);
        SDL_Log("[boss-panel] kill pressed frame=%ld canKill=%d", frame, canKill(s) ? 1 : 0);
        kill(s);
    } else if (s.life != last.life || s.debugDead != last.debugDead || s.gameflow != last.gameflow ||
               s.obj != last.obj) {
        SDL_Log("[boss-panel] after kill frame=%ld obj=0x%08x life=%.2f debugDead=%u alive=%ld gameflow=%u", frame,
                s.obj, s.life, s.debugDead, s.aliveFlag, s.gameflow);
    }
    last = s;
}

}  // namespace boss_panel_detail

inline void DebugUI::tickBossPanel() {
    static long frame = 0;
    grab_probe_detail::tick(frame);
    post_kill_probe_detail::tick(frame);
    coop_opt_probe_detail::tick(frame);
    boss_panel_detail::selfTest(frame++);
}

inline void DebugUI::drawBossPanel() {
#if HAS_IMGUI
    namespace D = boss_panel_detail;
    if (!ImGuiDrv::shown(showBossPanel))
        return;
    ImGuiDrv::SetNextWindowSize(ImVec2(470, 520), ImGuiCond_FirstUseEver);
    if (!ImGuiDrv::Begin("Boss", &showBossPanel)) {
        ImGuiDrv::End();
        return;
    }
    const D::State s = D::read();
    ImGui::Text("st_gameflow state %u", s.gameflow);
    ImGui::SeparatorText("Active boss (SH_BossStatusDEFAULT)");
    if (!s.row) {
        ImGui::TextDisabled("No active boss (bossStatGetActiveBoss = 0).");
    } else {
        ImGui::Text("row %d  %s  (0x%08x)", s.rowIndex, D::bossName(s), s.row);
        ImGui::Text("alive %ld (flag %u)  booted %ld (flag %u)", s.aliveFlag, s.aliveIdx, s.bootFlag, s.bootIdx);
        ImGui::Text("restart area %u  shrine-demo stage %u", s.area, s.shrineStage);
        ImGui::TextDisabled("player max HP %.0f / grip %.0f for this fight (row +0xBC / +0xC0)", s.playerMaxHp,
                            s.playerMaxGrip);
    }
    ImGui::SeparatorText("Colossus (GAMEUTIL_get_boss_obj)");
    if (!s.obj) {
        ImGui::TextDisabled("No object in the boss group.");
    } else {
        ImGui::Text("obj 0x%08x  boss work 0x%08x", s.obj, s.work);
        ImGui::Text("position (%.1f, %.1f, %.1f)", s.pos[0], s.pos[1], s.pos[2]);
        if (s.work) {
            const float frac = s.maxLife > 0.0f ? s.life / s.maxLife : 0.0f;
            char label[48];
            std::snprintf(label, sizeof label, "%.1f / %.1f", s.life, s.maxLife);
            ImGui::ProgressBar(frac, ImVec2(-1, 0), label);
            ImGui::Text("dies on next attack %u   debug-dead %u", s.deathNext, s.debugDead);
        }
        ImGui::Text("motion record 0x%08x [%08x %08x %08x %08x]", s.motion, s.motionWords[0], s.motionWords[1],
                    s.motionWords[2], s.motionWords[3]);
        ImGui::Text("AI mode record 0x%08x", s.mode);
        ImGui::BeginDisabled(!D::canKill(s));
        if (ImGuiDrv::Button("Kill"))
            D::kill(s);
        ImGui::EndDisabled();
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
            ImGui::SetTooltip("SCRBossDebugDeath(obj): the game's debug death. At the boss's next\n"
                              "motion shift it zeroes life and raises ScrIntrDef_DEAD_BOSS, the\n"
                              "interrupt a killing stab raises.");
    }
    if (s.partCount > 0 && ImGuiDrv::CollapsingHeader("Parts (vital points)", ImGuiTreeNodeFlags_DefaultOpen)) {
        for (int32_t i = 0; i < s.partCount; ++i) {
            const D::Part& p = s.parts[i];
            ImGui::Text("%2d attr 0x%03x weak 0x%llx  %.1f / %.1f  (%.0f%%)%s", i, p.attr,
                        static_cast<unsigned long long>(p.weakAttr), p.maxLife - p.damage, p.maxLife, p.ratio * 100.0f,
                        p.hit ? "  HIT" : "");
        }
        ImGui::TextDisabled("The game stores no world position for a vital point.");
    }
    if (ImGuiDrv::CollapsingHeader("Weak-point glow slots")) {
        for (std::uint32_t i = 0; i < 8; ++i) {
            const std::uint32_t a = D::kGlowSlots + i * 0x78u;
            ImGui::Text("%u type %u index %u active %u strength %.2f lws 0x%08x", i, D::rd32(a), D::rd32(a + 8u),
                        D::rd32(a + 0x0Cu), D::rdf(a + 0x10u), D::rd32(a + 0x6Cu));
        }
    }
    ImGuiDrv::End();
#endif
}

}  // namespace manager
#endif  // AOM_DEBUG_TOOLS
