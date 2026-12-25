#pragma once
#if AOM_DEBUG_TOOLS

#include <cstdint>
#include <cstdlib>
#include <SDL.h>
#include "debug_ui.h"
#include "player_cheats.h"

// TOOL_SWORDEFFECT (e3demo GRPTOOLS .data 0x3B18, 26 float rows, no setters).
namespace manager {
namespace sword_glow_detail {

inline float* cellOf(void* p) {
    return static_cast<float*>(p);
}
inline float* cellOf(std::uintptr_t p) {
    return reinterpret_cast<float*>(p);
}

struct Row {
    const char* label;
    float* (*cell)();
    float hi;
    float step;
};

#define AOM_SWORD_ROW(label, getter, hi, step) {label, [] { return cellOf(getter()); }, hi, step}

inline const Row* rows(int& n) {
    static const Row kRows[] = {
        AOM_SWORD_ROW("BossSearch Ambient min", ::gamecore::getMinAmbient, 1.0f, 0.01f),
        AOM_SWORD_ROW("BossSearch Ambient max", ::gamecore::getMaxAmbient, 1.0f, 0.01f),
        AOM_SWORD_ROW("BossSearch Ambient line min", ::gamecore::getMinAmbientLine, 1.0f, 0.01f),
        AOM_SWORD_ROW("BossSearch Ambient line max", ::gamecore::getMaxAmbientLine, 1.0f, 0.01f),
        AOM_SWORD_ROW("BossSearch player rot min", ::gamecore::getMinAngle, 180.0f, 0.1f),
        AOM_SWORD_ROW("BossSearch player rot max", ::gamecore::getMaxAngle, 180.0f, 0.1f),
        AOM_SWORD_ROW("BossSearch lineOpenAngle max", ::gamecore::getMaxLineAngle, 180.0f, 0.1f),
        AOM_SWORD_ROW("WeakSearch Ambient min", ::gamecore::getMinAmbientWeak, 1.0f, 0.01f),
        AOM_SWORD_ROW("WeakSearch Ambient max", ::gamecore::getMaxAmbientWeak, 1.0f, 0.01f),
        AOM_SWORD_ROW("WeakSearch Ambient line min", ::gamecore::getMinAmbientLineWeak, 1.0f, 0.01f),
        AOM_SWORD_ROW("WeakSearch Ambient line max", ::gamecore::getMaxAmbientLineWeak, 1.0f, 0.01f),
        AOM_SWORD_ROW("WeakSearch player rot min", ::gamecore::getMinAngleWeak, 180.0f, 0.1f),
        AOM_SWORD_ROW("WeakSearch player rot max", ::gamecore::getMaxAngleWeak, 180.0f, 0.1f),
        AOM_SWORD_ROW("WeakSearch lineOpenAngle max", ::gamecore::getMaxLineAngleWeak, 180.0f, 0.1f),
        AOM_SWORD_ROW("SwordEff Fog coef max", ::gamecore::getMaxFogMulVal, 1.0f, 0.01f),
        AOM_SWORD_ROW("SwordEff Fog change speed", ::gamecore::getFogChangeSpeed, 1.0f, 0.01f),
        AOM_SWORD_ROW("WeakP GlowSpeed", ::getWeakGlowSpeed, 1.0f, 0.01f),
        AOM_SWORD_ROW("WeakP GlowTime", ::getWeakGlowTime, 30.0f, 0.01f),
        AOM_SWORD_ROW("WeakP MaxGlow dist", ::gamecore::getSwordGlowDistMin, 50.0f, 0.01f),
        AOM_SWORD_ROW("WeakP MinGlow dist", ::gamecore::getSwordGlowDistMax, 50.0f, 0.01f),
        AOM_SWORD_ROW("Colli glow speed", ::gamecore::getCollisionGlowSpeed, 1.0f, 0.01f),
        AOM_SWORD_ROW("Colli glow time", ::gamecore::getCollisionGlowTime, 30.0f, 0.01f),
        AOM_SWORD_ROW("Colli coord offs(m)", ::gamecore::getCollisionPosOffset, 1.0f, 0.01f),
        AOM_SWORD_ROW("LineThickness max", ::gamecore::getSwordLineWidthMax, 10.0f, 0.01f),
        AOM_SWORD_ROW("LineThick change speed", ::gamecore::getSwordLineChangeSpeed, 1.0f, 0.01f),
        AOM_SWORD_ROW("LineThick change threshold", ::getSwordLlineChangeThreshold, 1.0f, 0.01f),
    };
    n = static_cast<int>(sizeof kRows / sizeof kRows[0]);
    return kRows;
}

#undef AOM_SWORD_ROW

// AOM_SWORD_GLOW_TEST=<frames after the player appears>.
inline void selfTest() {
    static const long start = [] {
        const char* e = std::getenv("AOM_SWORD_GLOW_TEST");
        return e ? std::strtol(e, nullptr, 10) : -1L;
    }();
    static long present = 0;
    if (start < 0 || !::manager::player_cheats_detail::playerPresent())
        return;
    const long step = present++ - start;
    int n = 0;
    const Row* r = rows(n);
    static float saved[2] = {};
    if (step == 0) {
        for (int i = 0; i < n; ++i)
            SDL_Log("[sword-glow] initial %s = %.3f (cell 0x%08x)", r[i].label, static_cast<double>(*r[i].cell()),
                    static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(r[i].cell())));
    } else if (step == 1) {
        saved[0] = *r[16].cell();
        saved[1] = *r[23].cell();
        *r[16].cell() = 0.5f;
        *r[23].cell() = 5.0f;
        SDL_Log("[sword-glow] set %s 0.5 -> read %.3f; %s 5.0 -> read %.3f", r[16].label,
                static_cast<double>(*cellOf(::getWeakGlowSpeed())), r[23].label,
                static_cast<double>(*cellOf(::gamecore::getSwordLineWidthMax())));
    } else if (step == 60) {
        SDL_Log("[sword-glow] after 60 frames %s = %.3f, %s = %.3f", r[16].label,
                static_cast<double>(*cellOf(::getWeakGlowSpeed())), r[23].label,
                static_cast<double>(*cellOf(::gamecore::getSwordLineWidthMax())));
        *r[16].cell() = saved[0];
        *r[23].cell() = saved[1];
        SDL_Log("[sword-glow] restored %.3f %.3f", static_cast<double>(*r[16].cell()),
                static_cast<double>(*r[23].cell()));
    }
}

}  // namespace sword_glow_detail

inline void DebugUI::drawSwordGlow() {
    namespace D = sword_glow_detail;
    D::selfTest();
#if HAS_IMGUI
    if (!ImGuiDrv::shown(showSwordGlow))
        return;
    ImGuiDrv::SetNextWindowSize(ImVec2(440, 640), ImGuiCond_FirstUseEver);
    if (!ImGuiDrv::Begin("Sword / weak-point glow", &showSwordGlow)) {
        ImGuiDrv::End();
        return;
    }
    int n = 0;
    const D::Row* rows = D::rows(n);
    for (int i = 0; i < n; ++i) {
        if (i == 7 || i == 14 || i == 16 || i == 20 || i == 23)
            ImGui::Separator();
        ImGui::PushID(i);
        ImGuiDrv::DragFloat(rows[i].label, rows[i].cell(), rows[i].step, 0.0f, rows[i].hi, "%.3f",
                            ImGuiSliderFlags_AlwaysClamp);
        ImGui::PopID();
    }
    ImGuiDrv::End();
#endif
}

}  // namespace manager
#endif  // AOM_DEBUG_TOOLS
