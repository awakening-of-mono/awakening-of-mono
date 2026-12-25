#pragma once
#if AOM_DEBUG_TOOLS  // whole file: host debug tools (CMake AOM_DEBUG_TOOLS)
#include "../../link/data_cells.h"
#include "../../gamecore/boot/gc_global_var_struct.h"
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <SDL.h>
#include "../cutscene/cutscene_director.h"
#include "../../kernel/sound/spu2_backend.h"
#include "../../kernel/platform/frame_counter_backend.h"
#include "../../kernel/platform/game_freeze_backend.h"
#include <bgfx/bgfx.h>
#if defined(AOM_HAS_IMGUI)
#include <imgui.h>
#include "debug_menu_driver.h"
#include "debug_icons.h"
#include "debug_scale.h"
#endif

namespace aom::dbg {

// Pause and step are the game freeze (kernel/platform/game_freeze_backend.h); the transport adds the time scale
// and the env schedule.
struct GameTransportState {
    float timeScale = 1.0f;
    bool envSeeded = false;
    bool log = false;
    long long pauseAt = -1;
    long long stepAt[16] = {};
    int stepAtCount = 0;
    long long photoFreezeFrom = -1, photoFreezeTo = -1;  // AOM_PHOTO_FREEZE, display frames
    char photoFreezeShot[512] = {};
    std::uint64_t hostFrames = 0;  // display frames
    std::uint64_t steppedFrames = 0;
};

inline GameTransportState& gameTransport() {
    static GameTransportState s;
    return s;
}

inline std::uint32_t gcCellU32(std::uint32_t addr) {
    return *reinterpret_cast<const std::uint32_t*>(static_cast<std::uintptr_t>(addr));
}
inline float gcCellF32(std::uint32_t addr) {
    return *reinterpret_cast<const float*>(static_cast<std::uintptr_t>(addr));
}

inline void gameTransportEnvSeedOnce(GameTransportState& t) {
    if (t.envSeeded)
        return;
    t.envSeeded = true;
    if (const char* s = std::getenv("AOM_TIMESCALE")) {
        const float v = static_cast<float>(std::atof(s));
        if (v > 0.0f)
            t.timeScale = v;
    }
    if (const char* s = std::getenv("AOM_GAME_PAUSE_AT"))
        t.pauseAt = std::atoll(s);
    if (const char* s = std::getenv("AOM_GAME_STEP_AT")) {
        char* p = const_cast<char*>(s);
        while (*p != '\0' && t.stepAtCount < 16) {
            char* end = nullptr;
            const long long v = std::strtoll(p, &end, 10);
            if (end == p)
                break;
            t.stepAt[t.stepAtCount++] = v;
            p = (*end == ',') ? end + 1 : end;
        }
    }
    // AOM_PHOTO_FREEZE=<from>[,<to>[,<png>]]: freeze at display frame <from>, release at <to>, and save the
    // frozen picture to <png> ten frozen frames in.
    if (const char* s = std::getenv("AOM_PHOTO_FREEZE")) {
        long long from = -1, to = -1;
        int used = 0;
        const int n = std::sscanf(s, "%lld,%lld%n", &from, &to, &used);
        if (n < 2)
            std::sscanf(s, "%lld", &from);
        t.photoFreezeFrom = from;
        t.photoFreezeTo = (n >= 2 && to > from) ? to : -1;
        if (n >= 2 && s[used] == ',')
            std::snprintf(t.photoFreezeShot, sizeof(t.photoFreezeShot), "%s", s + used + 1);
        std::fprintf(stderr, "[game-transport] AOM_PHOTO_FREEZE: freeze at %lld, release at %lld, shot '%s'\n",
                     t.photoFreezeFrom, t.photoFreezeTo, t.photoFreezeShot);
    }
    t.log = std::getenv("AOM_GAME_TRANSPORT_LOG") != nullptr;
    if (t.timeScale != 1.0f || t.pauseAt >= 0 || t.stepAtCount > 0)
        std::fprintf(stderr, "[game-transport] env: timescale=%.3f pauseAt=%lld steps=%d\n",
                     static_cast<double>(t.timeScale), t.pauseAt, t.stepAtCount);
}

// The factor scaleHostTickQuantum applies on top of the Cutscene Director's.
inline double gameTransportTimeScale() {
    GameTransportState& t = gameTransport();
    gameTransportEnvSeedOnce(t);
    const double k = static_cast<double>(t.timeScale);
    return (k > 0.0) ? k : 1.0;
}

inline bool gameTransportPaused() {
    return ::kernel::platform::isFrozen();
}
inline void gameTransportSetPaused(bool paused) {
    if (paused)
        ::kernel::platform::freeze();
    else
        ::kernel::platform::unfreeze();
}
inline void gameTransportTogglePause() {
    gameTransportSetPaused(!gameTransportPaused());
}

inline void gameTransportStep() {
    if (gameTransportPaused())
        ++gameTransport().steppedFrames;
    ::kernel::platform::freezeStep();
}

// Once per display frame, before runtime::freezeFrame applies the freeze.
inline void gameTransportFrame() {
    GameTransportState& t = gameTransport();
    gameTransportEnvSeedOnce(t);
    ++t.hostFrames;
    const long long f = static_cast<long long>(t.hostFrames);
    if (t.pauseAt >= 0 && f == t.pauseAt)
        gameTransportSetPaused(true);
    for (int i = 0; i < t.stepAtCount; ++i)
        if (t.stepAt[i] == f)
            gameTransportStep();
    if (t.photoFreezeFrom >= 0 && f == t.photoFreezeFrom) {
        std::fprintf(stderr, "[game-transport] AOM_PHOTO_FREEZE: freeze at display frame %lld\n", f);
        ::kernel::platform::freeze();
    }
    if (t.photoFreezeTo >= 0 && f == t.photoFreezeTo) {
        std::fprintf(stderr, "[game-transport] AOM_PHOTO_FREEZE: release at display frame %lld\n", f);
        ::kernel::platform::unfreeze();
    }

    // The game has no call that stops a demo's sound: its pause menu is disabled during demos, and the
    // menu's adpcmGamePause / sndSepPauseAll only duck BGM and SE. So the SPU2 also holds while the
    // director is frozen; the IOP driver and the streams wait on it and resume where they stopped.
    const ::gamecore::CutsceneDirectorState& d = ::gamecore::cutsceneDirector();
    ::kernel::platform::gameFreeze().soundHold = d.active && d.paused && d.stepFrames <= 0;
}

// A frozen display frame: AOM_PHOTO_FREEZE's capture, before its present.
inline void gameTransportFrozenShot() {
    const GameTransportState& t = gameTransport();
    if (t.photoFreezeShot[0] != '\0' && ::kernel::platform::gameFreeze().frozenFrames == 10) {
        bgfx::requestScreenShot(BGFX_INVALID_HANDLE, t.photoFreezeShot);
        std::fprintf(stderr, "[game-transport] AOM_PHOTO_FREEZE: frozen shot %s\n", t.photoFreezeShot);
    }
}

// Once per host frame, after the scheduler tick.
inline void gameTransportLogFrame() {
    GameTransportState& t = gameTransport();
    if (!t.log)
        return;
    const ::gamecore::CutsceneDirectorState& d = ::gamecore::cutsceneDirector();
    std::fprintf(stderr,
                 "[game-transport] host=%llu sched=%u pause=0x%08x game=%.6f anim=%.6f raw=%.6f gdt=%.6f "
                 "cut=%d/%d dirPaused=%d seek=%d vintr=%d spu2=%llu hold=%d frozen=%d\n",
                 static_cast<unsigned long long>(t.hostFrames), gcCellU32(cell::kernel::ischedulerExecCount),
                 static_cast<std::uint32_t>(gcGlobal()->pauseGame), static_cast<double>(gcGlobal()->gameTime),
                 static_cast<double>(gcGlobal()->animeTime), static_cast<double>(gcGlobal()->systemTime),
                 static_cast<double>(gcGlobal()->gameDelta), d.curCutIndex, d.cutCount, static_cast<int>(d.paused),
                 d.seekToCutIndex, static_cast<int>(gcCellU32(cell::kernel::vIntrCount)),
                 static_cast<unsigned long long>(::kernel::spu2::state().ticks),
                 static_cast<int>(::kernel::spu2::state().hold),
                 static_cast<int>(::kernel::platform::gameFreeze().frozen));
}

// F6 pause. Returns true when the event was consumed.
inline bool gameTransportKey(const SDL_Event& e) {
    if (e.type != SDL_KEYDOWN || e.key.repeat != 0)
        return false;
    if (e.key.keysym.sym == SDLK_F6) {
        gameTransportTogglePause();
        return true;
    }
    return false;
}

inline constexpr float kGameTransportPresets[] = {0.1f, 0.25f, 0.5f, 1.0f, 2.0f};

// One preset down (dir < 0) or up from the current scale.
inline void gameTransportStepPreset(GameTransportState& t, int dir) {
    const int n = static_cast<int>(sizeof(kGameTransportPresets) / sizeof(kGameTransportPresets[0]));
    if (dir < 0) {
        for (int i = n - 1; i >= 0; --i)
            if (kGameTransportPresets[i] < t.timeScale - 1e-4f) {
                t.timeScale = kGameTransportPresets[i];
                return;
            }
    } else {
        for (int i = 0; i < n; ++i)
            if (kGameTransportPresets[i] > t.timeScale + 1e-4f) {
                t.timeScale = kGameTransportPresets[i];
                return;
            }
    }
}

#if defined(AOM_HAS_IMGUI)
inline void gameTransportStatusTooltip() {
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("game %.2fs  dt %.4f  pause word 0x%08x  steps %llu\n"
                          "Pause is the game freeze: no game frame runs and the last picture shows\n"
                          "again; Step runs one. Timescale scales the host tick.",
                          static_cast<double>(gcGlobal()->gameTime), static_cast<double>(gcGlobal()->gameDelta),
                          static_cast<std::uint32_t>(gcGlobal()->pauseGame),
                          static_cast<unsigned long long>(gameTransport().steppedFrames));
}
#endif

// The Game menu's transport section.
inline void drawGameTransportControls() {
#if defined(AOM_HAS_IMGUI)
    GameTransportState& t = gameTransport();
    gameTransportEnvSeedOnce(t);
    if (iconButton("##gtpause", gameTransportPaused() ? Icon::Play : Icon::Pause,
                   gameTransportPaused() ? "Resume (F6)" : "Pause (F6)", false))
        gameTransportTogglePause();
    ImGui::SameLine();
    if (iconButton("##gtstep", Icon::StepFwd, "Step one frame", false))
        gameTransportStep();
    if (gameTransportPaused()) {
        ImGui::SameLine();
        ImGui::TextColored(ImVec4(1.0f, 0.8f, 0.2f, 1.0f), "PAUSED");
    }
    ImGuiDrv::SetNextItemWidth(160);
    ImGuiDrv::SliderFloat("timescale", &t.timeScale, 0.1f, 2.0f, "%.2fx");
    for (int i = 0; i < 5; ++i) {
        if (i)
            ImGui::SameLine();
        char label[16];
        std::snprintf(label, sizeof(label), "%gx##ts", static_cast<double>(kGameTransportPresets[i]));
        if (ImGuiDrv::SmallButton(label))
            t.timeScale = kGameTransportPresets[i];
    }
    ImGui::TextDisabled("game %.2fs  dt %.4f  pause word 0x%08x  steps %llu", static_cast<double>(gcGlobal()->gameTime),
                        static_cast<double>(gcGlobal()->gameDelta), static_cast<std::uint32_t>(gcGlobal()->pauseGame),
                        static_cast<unsigned long long>(t.steppedFrames));
    gameTransportStatusTooltip();
#endif
}

// The transport at the right end of the F1 menu bar: pause / step / time scale.
inline void drawGameTransportBar() {
#if defined(AOM_HAS_IMGUI)
    GameTransportState& t = gameTransport();
    gameTransportEnvSeedOnce(t);
    static float s_width = 0.0f;  // measured last frame
    const float menus = ImGui::GetCursorPosX(), spacing = ImGui::GetStyle().ItemSpacing.x;
    const float x0 = ImGui::GetWindowWidth() - s_width - spacing;
    if (x0 > menus)
        ImGui::SetCursorPosX(x0);
    const float start = ImGui::GetCursorPosX();
    if (gameTransportPaused())
        ImGui::TextColored(ImVec4(1.0f, 0.8f, 0.2f, 1.0f), "PAUSED");
    if (iconButton("##barpause", gameTransportPaused() ? Icon::Play : Icon::Pause,
                   gameTransportPaused() ? "Resume (F6)" : "Pause (F6)"))
        gameTransportTogglePause();
    if (iconButton("##barstep", Icon::StepFwd, "Step one frame"))
        gameTransportStep();
    if (iconButton("##barslower", Icon::Slower, "Slower: previous time-scale preset"))
        gameTransportStepPreset(t, -1);
    ImGui::SetNextItemWidth(ImGui::CalcTextSize("0.00x").x + ImGui::GetStyle().FramePadding.x * 2.0f);
    ImGuiDrv::DragFloat("##bartimescale", &t.timeScale, 0.01f, 0.1f, 2.0f, "%.2fx", ImGuiSliderFlags_AlwaysClamp);
    gameTransportStatusTooltip();
    if (iconButton("##barfaster", Icon::Faster, "Faster: next time-scale preset"))
        gameTransportStepPreset(t, 1);
    if (textIconButton("1x##barreset", "Reset time scale to 1x"))
        t.timeScale = 1.0f;
    // Presented pictures: with frame_interpolation a GP pass (an ImGui frame) is not a picture.
    ImGui::TextDisabled("%5.1f fps", static_cast<double>(::kernel::platform::perfOverlay::frameCounter().fps));
    s_width = ImGui::GetCursorPosX() - start;
    debugScaleNoteBar(menus + s_width + spacing +
                      (gameTransportPaused() ? 0.0f : ImGui::CalcTextSize("PAUSED").x + spacing));
#endif
}

}  // namespace aom::dbg
#endif  // AOM_DEBUG_TOOLS
