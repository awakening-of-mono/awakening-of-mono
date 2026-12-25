#pragma once
#if AOM_DEBUG_TOOLS

#include <cstdint>
#include <cstdlib>
#include <SDL.h>
#include "debug_ui.h"
#include "player_cheats.h"
#include "../warp_boss_backend.h"

// MCMENU "Checkpoint load" (e3demo DBGCORE 0x4680): scriptIntrSignal(*&ScrIntrDef_DEBUG_CHECKPOINT_LOAD).
namespace manager {
namespace checkpoint_load_detail {

inline std::uint32_t record() {
    const std::uint32_t imp = ::kernel::xff_import::resolveImport("ScrIntrDef_DEBUG_CHECKPOINT_LOAD");
    return imp != 0 ? ::kernel::xff_import::rd32(imp) : 0u;
}

inline bool signal() {
    const std::uint32_t rec = record();
    if (rec == 0)
        return false;
    ::manager::scriptIntrSignal(rec);
    return true;
}

inline std::int32_t stage() {
    return *reinterpret_cast<const volatile std::int32_t*>(&gcGlobal()->curStage);
}

inline std::int32_t flowState() {
    return reinterpret_cast<const volatile std::int32_t&>(::gameflowState());
}

inline void logPos(const char* tag, long step) {
    float p[3] = {0, 0, 0};
    const bool ok = ::aom::dbg::playerPos(p);
    SDL_Log("[checkpoint-load] %s at %ld tick=%u pos=%d (%.2f %.2f %.2f) flow=%d stage=%d", tag, step,
            ::kernel::pad_backend_detail::tickCount(), ok ? 1 : 0, p[0], p[1], p[2], flowState(), stage());
}

// AOM_CHECKPOINT_LOAD_TEST=<frames after the player appears>.
inline void selfTest() {
    static const long start = [] {
        const char* e = std::getenv("AOM_CHECKPOINT_LOAD_TEST");
        return e ? std::strtol(e, nullptr, 10) : -1L;
    }();
    static long frame = -1;
    if (start < 0)
        return;
    if (frame < 0) {
        if (!::manager::player_cheats_detail::playerPresent())
            return;
        frame = 0;
    }
    const long step = frame++ - start;
    static int lastPresent = -1;
    static std::int32_t lastStage = -1;
    if (step == 0) {
        const std::uint32_t imp = ::kernel::xff_import::resolveImport("ScrIntrDef_DEBUG_CHECKPOINT_LOAD");
        const std::uint32_t rec = record();
        SDL_Log("[checkpoint-load] import=0x%08x record=0x%08x word0=0x%08x stage=%d", imp, rec,
                rec ? ::kernel::xff_import::rd32(rec) : 0u, stage());
        SDL_Log("[checkpoint-load] scriptIntrSignal sent=%d", signal() ? 1 : 0);
    }
    if (step >= 0 && step <= 1500) {
        const int present = ::manager::player_cheats_detail::playerPresent() ? 1 : 0;
        if (present != lastPresent || stage() != lastStage || step == 1500)
            logPos(present ? "player present" : "player absent", step);
        lastPresent = present;
        lastStage = stage();
    }
}

// AOM_CHECKPOINT_SAVE_AT / AOM_CHECKPOINT_LOAD_AT=<pad tick>: gStatCheckPointSave (RETAIL GAMECORE
// 0x40119878), then the Checkpoint load signal; logs the flow state and player position until 3000
// ticks after the load.
inline void tickTest() {
    static const long saveAt = [] {
        const char* e = std::getenv("AOM_CHECKPOINT_SAVE_AT");
        return e ? std::strtol(e, nullptr, 10) : -1L;
    }();
    static const long loadAt = [] {
        const char* e = std::getenv("AOM_CHECKPOINT_LOAD_AT");
        return e ? std::strtol(e, nullptr, 10) : -1L;
    }();
    if (saveAt < 0 && loadAt < 0)
        return;
    const long tick = static_cast<long>(::kernel::pad_backend_detail::tickCount());
    static bool saved = false, loaded = false;
    if (saveAt >= 0 && !saved && tick >= saveAt) {
        saved = true;
        logPos("before save", tick);
        ::gamecore::gStatCheckPointSave();
        logPos("saved", tick);
    }
    if (loadAt >= 0 && !loaded && tick >= loadAt) {
        loaded = true;
        logPos("before load", tick);
        SDL_Log("[checkpoint-load] scriptIntrSignal sent=%d", signal() ? 1 : 0);
    }
    static std::int32_t lastFlow = -1, lastStage = -2;
    static int lastPresent = -1;
    static long lastLog = 0;
    const int present = ::manager::player_cheats_detail::playerPresent() ? 1 : 0;
    if (loadAt >= 0 && tick <= loadAt + 3000 &&
        (flowState() != lastFlow || stage() != lastStage || present != lastPresent || tick - lastLog >= 500)) {
        lastFlow = flowState();
        lastStage = stage();
        lastPresent = present;
        lastLog = tick;
        logPos("state", tick);
    }
}

}  // namespace checkpoint_load_detail

inline void DebugUI::drawCheckpointLoad() {
    namespace D = checkpoint_load_detail;
    D::selfTest();
    D::tickTest();
#if HAS_IMGUI
    if (!ImGuiDrv::shown(showCheckpointLoad))
        return;
    ImGuiDrv::SetNextWindowSize(ImVec2(360, 110), ImGuiCond_FirstUseEver);
    if (!ImGuiDrv::Begin("Checkpoint load", &showCheckpointLoad)) {
        ImGuiDrv::End();
        return;
    }
    const std::uint32_t rec = D::record();
    ImGui::BeginDisabled(rec == 0);
    if (ImGuiDrv::Button("Load checkpoint"))
        D::signal();
    ImGui::EndDisabled();
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
        ImGui::SetTooltip("scriptIntrSignal(ScrIntrDef_DEBUG_CHECKPOINT_LOAD), as the original MC menu does.");
    if (rec == 0)
        ImGui::TextDisabled("ScrIntrDef_DEBUG_CHECKPOINT_LOAD is not resolved yet.");
    ImGuiDrv::End();
#endif
}

}  // namespace manager
#endif  // AOM_DEBUG_TOOLS
