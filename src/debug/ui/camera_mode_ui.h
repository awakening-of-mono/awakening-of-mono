#pragma once
#if AOM_DEBUG_TOOLS

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <SDL.h>
#include "debug_ui.h"
#include "player_cheats.h"

// DEBUGPARAM row 13 "camera mode" (e3demo DBGCORE getCameraMode 0x3910 / gcMenuDataSetCameraMode 0x3988).
namespace manager {
namespace camera_mode_detail {

inline char* mainCameraman() {
    return static_cast<char*>(::gamecore::get_main_cameraman());
}

// gcMenuDataSetCameraMode keeps 1, 3 and 4 and turns any other request into 0 (0x39B8..0x39D0).
inline int menuClamp(int mode) {
    return (mode == 1 || mode == 3 || mode == 4) ? mode : 0;
}

inline void setMode(int mode) {
    char* const cm = mainCameraman();
    if (cm == nullptr)
        return;
    ::set_camera_mode(cm, menuClamp(mode));
}

inline const char* modeLabel(int mode, char* out, int n) {
    return ::manager::orig::eucJpToUtf8(::get_camera_mode_name(mode), out, n);
}

// AOM_CAMERA_MODE_TEST=<frames after the player appears>.
inline void selfTest() {
    static const long start = [] {
        const char* e = std::getenv("AOM_CAMERA_MODE_TEST");
        return e ? std::strtol(e, nullptr, 10) : -1L;
    }();
    static long present = 0;
    if (start < 0 || !::manager::player_cheats_detail::playerPresent())
        return;
    const long step = present++ - start;
    static int saved = 0;
    char* const cm = mainCameraman();
    if (cm == nullptr)
        return;
    char name[96];
    if (step == 0) {
        saved = ::get_cur_camera_mode(cm);
        SDL_Log("[camera-mode] cameraman=0x%08x mode=%d '%s'",
                static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(cm)), saved,
                modeLabel(saved, name, sizeof name));
        setMode(2);
        SDL_Log("[camera-mode] request 2 -> mode=%d (menu setter rejects 2)", ::get_cur_camera_mode(cm));
        setMode(3);
        SDL_Log("[camera-mode] request 3 -> mode=%d '%s'", ::get_cur_camera_mode(cm),
                modeLabel(::get_cur_camera_mode(cm), name, sizeof name));
    } else if (step == 120) {
        SDL_Log("[camera-mode] after 120 frames mode=%d", ::get_cur_camera_mode(cm));
        ::set_camera_mode(cm, saved);
        SDL_Log("[camera-mode] restored mode=%d", ::get_cur_camera_mode(cm));
    }
}

}  // namespace camera_mode_detail

inline void DebugUI::drawCameraMode() {
    namespace D = camera_mode_detail;
    D::selfTest();
#if HAS_IMGUI
    if (!ImGuiDrv::shown(showCameraMode))
        return;
    ImGuiDrv::SetNextWindowSize(ImVec2(420, 140), ImGuiCond_FirstUseEver);
    if (!ImGuiDrv::Begin("Camera mode", &showCameraMode)) {
        ImGuiDrv::End();
        return;
    }
    char* const cm = D::mainCameraman();
    if (cm == nullptr || !dbg::ptrReadable(cm)) {
        ImGui::TextDisabled("No main cameraman yet.");
        ImGuiDrv::End();
        return;
    }
    const int cur = ::get_cur_camera_mode(cm);
    char name[96];
    char label[128];
    std::snprintf(label, sizeof label, "%d: %s", cur, D::modeLabel(cur, name, sizeof name));
    if (ImGuiDrv::BeginCombo("Mode", label)) {
        static const int kModes[] = {0, 1, 3, 4};
        for (int m : kModes) {
            std::snprintf(label, sizeof label, "%d: %s", m, D::modeLabel(m, name, sizeof name));
            if (ImGuiDrv::Selectable(label, m == cur))
                D::setMode(m);
        }
        ImGuiDrv::EndCombo();
    }
    ImGui::TextDisabled("Modes the original menu setter accepts (0, 1, 3, 4).");
    ImGuiDrv::End();
#endif
}

}  // namespace manager
#endif  // AOM_DEBUG_TOOLS
