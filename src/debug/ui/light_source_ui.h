#pragma once
#if AOM_DEBUG_TOOLS

#include <cstdint>
#include <cstdlib>
#include <SDL.h>
#include "debug_ui.h"
#include "player_cheats.h"

// LightSourceTool (e3demo GRPTOOLS .data 0x68E0, 26 rows). The setters are GRPTOOLS-local; this
// glue makes the same calls into the retail functions.
namespace manager {
namespace light_tool_detail {

enum Apply { kNone = -1, kColours = 0, kRotLight0 = 1, kRotLight1 = 2, kRotLight2 = 3 };

struct Row {
    const char* label;
    std::int32_t* (*cell)();
    bool isSwitch;
    float lo, hi;
    int apply;
};

inline const Row* rows(int& n) {
    static const Row kRows[] = {
        {"Specularity", &::manager::getSpecularity, false, 0.0f, 2.0f, kNone},
        {"Light 1 switch", &::manager::lightsw0, true, 0.0f, 1.0f, kNone},
        {"Light 1 R", &::manager::getlc0_r, false, 0.0f, 4.0f, kColours},
        {"Light 1 G", &::manager::getlc0_g, false, 0.0f, 4.0f, kColours},
        {"Light 1 B", &::manager::getlc0_b, false, 0.0f, 4.0f, kColours},
        {"Light 1 rot H", &::manager::getlv0_h, false, -360.0f, 360.0f, kRotLight0},
        {"Light 1 rot P", &::manager::getlv0_p, false, -360.0f, 360.0f, kRotLight0},
        {"Light 1 rot B", &::manager::getlv0_b, false, -360.0f, 360.0f, kRotLight0},
        {"Light 2 switch", &::manager::lightsw1, true, 0.0f, 1.0f, kNone},
        {"Light 2 R", &::manager::getlc1_r, false, 0.0f, 4.0f, kColours},
        {"Light 2 G", &::manager::getlc1_g, false, 0.0f, 4.0f, kColours},
        {"Light 2 B", &::manager::getlc1_b, false, 0.0f, 4.0f, kColours},
        {"Light 2 rot H", &::manager::getlv1_h, false, -360.0f, 360.0f, kRotLight1},
        {"Light 2 rot P", &::manager::getlv1_p, false, -360.0f, 360.0f, kRotLight1},
        {"Light 2 rot B", &::manager::getlv1_b, false, -360.0f, 360.0f, kRotLight1},
        {"Light 3 switch", &::manager::lightsw2, true, 0.0f, 1.0f, kNone},
        {"Light 3 R", &::manager::getlc2_r, false, 0.0f, 4.0f, kColours},
        {"Light 3 G", &::manager::getlc2_g, false, 0.0f, 4.0f, kColours},
        {"Light 3 B", &::manager::getlc2_b, false, 0.0f, 4.0f, kColours},
        {"Light 3 rot H", &::manager::getlv2_h, false, -360.0f, 360.0f, kRotLight2},
        {"Light 3 rot P", &::manager::getlv2_p, false, -360.0f, 360.0f, kRotLight2},
        {"Light 3 rot B", &::manager::getlv2_b, false, -360.0f, 360.0f, kRotLight2},
        {"Ambient switch", &::manager::lightsw3, true, 0.0f, 1.0f, kNone},
        {"Ambient R", &::manager::getamb_r, false, 0.0f, 4.0f, kColours},
        {"Ambient G", &::manager::getamb_g, false, 0.0f, 4.0f, kColours},
        {"Ambient B", &::manager::getamb_b, false, 0.0f, 4.0f, kColours},
    };
    n = static_cast<int>(sizeof kRows / sizeof kRows[0]);
    return kRows;
}

inline float& f(std::int32_t* p) {
    return *reinterpret_cast<float*>(p);
}

// InitStageLightColMan dereferences the light-col-man work pointer; it is 0 before a stage loads.
inline bool workReady() {
    return ::manager::GetLightColMan() != 0;
}

// GRPTOOLS 0x35B8: ambient, then lights 0..2, then CopyAmbFromAmbdef (tail call).
inline void applyColours() {
    ::manager::InitStageLightColMan(reinterpret_cast<std::uint8_t*>(::manager::getlv0_h()),
                                    reinterpret_cast<const float*>(::manager::getamb_r()), 3);
    ::manager::InitStageLightColMan(reinterpret_cast<std::uint8_t*>(::manager::getlv0_h()),
                                    reinterpret_cast<const float*>(::manager::getlc0_r()), 0);
    ::manager::InitStageLightColMan(reinterpret_cast<std::uint8_t*>(::manager::getlv1_h()),
                                    reinterpret_cast<const float*>(::manager::getlc1_r()), 1);
    ::manager::InitStageLightColMan(reinterpret_cast<std::uint8_t*>(::manager::getlv2_h()),
                                    reinterpret_cast<const float*>(::manager::getlc2_r()), 2);
    ::manager::CopyAmbFromAmbdef();
}

// GRPTOOLS 0x36C0 / 0x37E0 / 0x3900: rotLightVector for the edited light, then the 0x35B8 sequence.
inline void applyRotation(int light) {
    std::int32_t* const hpb = light == 0   ? ::manager::getlv0_h()
                              : light == 1 ? ::manager::getlv1_h()
                                           : ::manager::getlv2_h();
    ::manager::rotLightVector(light, reinterpret_cast<const float*>(hpb));
    applyColours();
}

inline void apply(int what) {
    if (what == kNone || !workReady())
        return;
    if (what == kColours)
        applyColours();
    else
        applyRotation(what - kRotLight0);
}

inline const float* slotColour(int light) {
    const std::uint32_t work = static_cast<std::uint32_t>(::manager::GetLightColMan());
    return ::kernel::ps2mem::ps2ptr<::manager::LightColMan>(work)->stageLight.slots[light].color;
}

inline void logRow(const char* tag, int i) {
    int n = 0;
    const Row& r = rows(n)[i];
    if (r.isSwitch)
        SDL_Log("[light-tool] %s %s = %d", tag, r.label, static_cast<int>(*r.cell()));
    else
        SDL_Log("[light-tool] %s %s = %.3f", tag, r.label, static_cast<double>(f(r.cell())));
}

// AOM_LIGHT_TOOL_TEST=<frames after the player appears>.
inline void selfTest() {
    static const long start = [] {
        const char* e = std::getenv("AOM_LIGHT_TOOL_TEST");
        return e ? std::strtol(e, nullptr, 10) : -1L;
    }();
    static long present = 0;
    if (start < 0 || !::manager::player_cheats_detail::playerPresent())
        return;
    const long step = present++ - start;
    static float saveR = 0.0f, saveH = 0.0f;
    if (step == 0) {
        int n = 0;
        rows(n);
        SDL_Log("[light-tool] workReady=%d rows=%d", workReady() ? 1 : 0, n);
        for (int i = 0; i < n; ++i)
            logRow("initial", i);
        const float* c = slotColour(0);
        SDL_Log("[light-tool] light0 slot colour %.2f %.2f %.2f", c[0], c[1], c[2]);
        const float* amb = reinterpret_cast<const float*>(static_cast<std::uintptr_t>(cell::manager::ambientColorR));
        SDL_Log("[light-tool] ambient before %.3f %.3f %.3f", amb[0], amb[1], amb[2]);
    } else if (step == 1 && workReady()) {
        saveR = f(::manager::getlc0_r());
        f(::manager::getlc0_r()) = saveR + 0.5f;
        apply(kColours);
        logRow("set +0.5", 2);
        const float* c = slotColour(0);
        SDL_Log("[light-tool] light0 slot colour after InitStageLightColMan %.2f %.2f %.2f", c[0], c[1], c[2]);
        const float* amb = reinterpret_cast<const float*>(static_cast<std::uintptr_t>(cell::manager::ambientColorR));
        SDL_Log("[light-tool] ambient after CopyAmbFromAmbdef %.3f %.3f %.3f (cell %.3f %.3f %.3f)", amb[0], amb[1],
                amb[2], f(::manager::getamb_r()), f(::manager::getamb_g()), f(::manager::getamb_b()));
    } else if (step == 2 && workReady()) {
        const float* d = reinterpret_cast<const float*>(static_cast<std::uintptr_t>(::manager::kLightDir0));
        SDL_Log("[light-tool] light0 dir before %.3f %.3f %.3f", d[0], d[1], d[2]);
        saveH = f(::manager::getlv0_h());
        f(::manager::getlv0_h()) = saveH + 90.0f;
        apply(kRotLight0);
        logRow("set +90", 5);
        SDL_Log("[light-tool] light0 dir after rotLightVector %.3f %.3f %.3f", d[0], d[1], d[2]);
    } else if (step == 3 && workReady()) {
        f(::manager::getlc0_r()) = saveR;
        f(::manager::getlv0_h()) = saveH;
        apply(kRotLight0);
        logRow("restored", 2);
        logRow("restored", 5);
        const float* c = slotColour(0);
        SDL_Log("[light-tool] light0 slot colour restored %.2f %.2f %.2f", c[0], c[1], c[2]);
    }
}

}  // namespace light_tool_detail

inline void DebugUI::drawLightSource() {
    namespace D = light_tool_detail;
    D::selfTest();
#if HAS_IMGUI
    if (!ImGuiDrv::shown(showLightSource))
        return;
    ImGuiDrv::SetNextWindowSize(ImVec2(400, 620), ImGuiCond_FirstUseEver);
    if (!ImGuiDrv::Begin("Light source", &showLightSource)) {
        ImGuiDrv::End();
        return;
    }
    const bool ready = D::workReady();
    if (!ready)
        ImGui::TextDisabled("No stage light work yet (GetLightColMan is 0): edits are not applied.");
    int n = 0;
    const D::Row* rows = D::rows(n);
    for (int i = 0; i < n; ++i) {
        const D::Row& r = rows[i];
        if (i == 1 || i == 8 || i == 15 || i == 22)
            ImGui::Separator();
        ImGui::PushID(i);
        if (r.isSwitch) {
            bool on = *r.cell() != 0;
            if (ImGuiDrv::Checkbox(r.label, &on))
                *r.cell() = on ? 1 : 0;
        } else {
            float v = D::f(r.cell());
            if (ImGuiDrv::SliderFloat(r.label, &v, r.lo, r.hi, "%.3f")) {
                D::f(r.cell()) = v;
                D::apply(r.apply);
            }
        }
        ImGui::PopID();
    }
    ImGui::TextDisabled("Colour and rotation rows re-run InitStageLightColMan\n"
                        "(rotation rows rotLightVector first) and CopyAmbFromAmbdef.\n"
                        "These are the stage's default lights: an object inside a\n"
                        "global-light volume (the shrine interior) is lit by that\n"
                        "volume's lights and uses these only for the weight the\n"
                        "volumes leave below 1. Ambient applies where no ambient map does.\n"
                        "Edit the volume's own lights in Render > Global light.");
    ImGuiDrv::End();
#endif
}

}  // namespace manager
#endif  // AOM_DEBUG_TOOLS
