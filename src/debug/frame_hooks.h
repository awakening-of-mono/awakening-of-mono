#pragma once
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <SDL.h>
#include "debug_hooks_backend.h"
#include "frame_timing.h"
#include "nonfinite_tripwire.h"
#include "warp_boss_backend.h"
#include "chip_stream_probe.h"
#include "../manager/geometry/layout_class_struct.h"
#include "../manager/camera/camera_context_struct.h"
#include "../manager/camera/camera_obj_struct.h"
#include "../kernel/platform/host_env_backend.h"
#include "../kernel/platform/host_menu_mouse_backend.h"
#include "../kernel/pad/bindings_backend.h"

#if AOM_DEBUG_TOOLS
#include "ui/debug_ui.h"
#include "ui/debug_pad.h"
#include "ui/collision_viz.h"
#include "camera/free_cam.h"
#include "cutscene/cutscene_director.h"
#include "../kernel/render/gs_vram_backend.h"
#include "harness/eye_glow_probe.h"  // eye glow screenshot rig
#include "harness/fur_probe.h"       // fur_layers screenshot rig
#include "harness/fur_all_probe.h"   // the same for every colossus
#include "harness/photo_cam_test.h"
#include "harness/photo_mode_test.h"
#include "../kernel/platform/mod_lua_backend.h"
#endif

namespace gamecore {
inline void reloadStage(int64_t condition, uint32_t stageParam);
}
namespace kernel::platform {
inline int* terrainFarStreamCentre();  // platform/settings_backend.h
}
namespace manager {
inline void update_camera_obj(uint8_t* camObj);                    // camera/camera_update.h
inline void update_camera_context(uint8_t* ctx, uint8_t* camObj);  // camera/camera_update.h
}  // namespace manager
namespace gamecore {
inline void* get_main_cameraman();             // camera/cameraman_manager.h
inline void* get_main_cameraman_camera_obj();  // camera/cameraman_manager.h
}  // namespace gamecore
inline int32_t get_cur_camera_target(const char* cameraman);  // camera/cameraman_manager.h

namespace aom::dbg {

#if AOM_DEBUG_TOOLS
inline void postGameTick();     // post_game_unlocks.h, via ui/scene_selector.h
inline void surfaceVizFrame();  // ui/surface_viz.h
#endif

inline long& startStageFired() {
    static long f = -1;
    return f;
}  // render frame it fired, -1 = not
inline void startStageTick() {
    warpBossTick();  // --boss / --warp, and the F1 Warp / Boss tools' requests
    chipStreamProbeTick();
#if AOM_DEBUG_TOOLS
    postGameTick();  // AOM_FORCE_UNLOCKS and the F1 Game menu's post-game forces, AOM_TA_*
#endif
    static int armed = -1;
    static int32_t stage = 0, area = -1;
    static long after = 0, frames = 0;
    if (armed < 0) {
        const char* e = std::getenv("AOM_START_STAGE");
        const char* a = std::getenv("AOM_START_STAGE_AFTER");
        const char* r = std::getenv("AOM_START_AREA");
        stage = e ? std::atoi(e) : 0;
        after = a ? std::atol(a) : 0;
        area = r ? std::atoi(r) : -1;
        armed = stage > 0 ? 1 : 0;
        if (e && stage <= 0)
            SDL_Log("[start-stage] ignored '%s': stage must be >= 1", e);
    }
    if (armed != 1)
        return;
    if (++frames < after)
        return;
    if (reinterpret_cast<const volatile int32_t&>(stageReloadRequest()) != -1)
        return;
    const int32_t cur = *reinterpret_cast<const volatile int32_t*>(&gcGlobal()->curStage);
    if (cur < 0)
        return;
    ::gamecore::reloadStage(stage, static_cast<uint32_t>(area));
    SDL_Log("[start-stage] requested stage %d (area %d) at frame %ld, current stage %d", stage, area, frames, cur);
    armed = 0;
    startStageFired() = frames;
}

#if AOM_DEBUG_TOOLS

// [start-stage-pos]: after --start-stage fires, every 300 frames, the world position (*(layout
// class+0x134)) of every object in the charClass 2 (player) and 3 (horse) groups, 0x40209260 +
// charClass*4 (loadObj's 0x401183bc node-add). Read-only walk of the group chain.
inline void startStageProbe() {
    static long n = 0;
    if (startStageFired() < 0)
        return;
    if ((++n % 300) != 0 || n > 3000)
        return;
    // The glu camera context (*0x40331260) the frame was rendered from: +0x140 eye, +0x1a0 world->view.
    const uint8_t* ctx = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(manager::g_cameraContextArray[0]));
    if (ctx) {
        const float* e = reinterpret_cast<const ::manager::CameraContext*>(ctx)->position;
        const float* v = reinterpret_cast<const ::manager::CameraContext*>(ctx)->viewMatrix;
        SDL_Log("[start-stage-pos] +%ld camera eye=(%.2f, %.2f, %.2f) view col2=(%.3f, %.3f, %.3f)", n, e[0], e[1],
                e[2], v[2], v[6], v[10]);
    }
    // The main cameraman's camera object (+0x1e0 eye) and target (cameraman+0x1c).
    const int32_t cm =
        static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(::gamecore::get_main_cameraman())));
    const int32_t co = static_cast<int32_t>(
        static_cast<uint32_t>(reinterpret_cast<uintptr_t>(::gamecore::get_main_cameraman_camera_obj())));
    if (cm && co) {
        const float* e = reinterpret_cast<const float*>(static_cast<uintptr_t>(static_cast<uint32_t>(co) + 0x1e0u));
        SDL_Log("[start-stage-pos] +%ld cameraman=0x%08x target=0x%08x camObj eye=(%.2f, %.2f, %.2f)", n,
                static_cast<uint32_t>(cm),
                static_cast<uint32_t>(::get_cur_camera_target(
                    reinterpret_cast<const char*>(static_cast<uintptr_t>(static_cast<uint32_t>(cm))))),
                e[0], e[1], e[2]);
    }
    auto& mgr = ::kernel::getIsysManager();
    for (int cc = 2; cc <= 3; ++cc) {
        const int g = mgr.resolveGroupIndex(static_cast<int32_t>(
            static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->charClassGroup0)) + cc * 4));
        for (uint16_t i = mgr.groups[g].firstLink; i != 0 && i < ::kernel::ISYS_MAX_NODES; i = mgr.nodes[i].nextLink) {
            const int32_t obj = mgr.nodes[i].objDataPtr;
            const int32_t lc = obj ? static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(manager::GetLayoutClass(
                                         ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(obj)))))
                                   : 0;
            ::manager::LayoutClass* const lcObj =
                ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(static_cast<std::uint32_t>(lc));
            const uint32_t pp = lc ? lcObj->posPtr.addr : 0u;
            const float* p = pp ? reinterpret_cast<const float*>(static_cast<uintptr_t>(pp)) : nullptr;
            SDL_Log("[start-stage-pos] +%ld charClass=%d obj=0x%08x pos=(%.2f, %.2f, %.2f)", n, cc,
                    static_cast<uint32_t>(obj), p ? p[0] : 0.f, p ? p[1] : 0.f, p ? p[2] : 0.f);
        }
    }
}

// Once per render frame: consume a queued single-frame Step and accumulate the director panel's
// counters. The pause/speed scaling itself is applied to the host tick quantum.
inline void frameStart() {
    gameTransportLogFrame();
    photoCutLogPass();
    ::gamecore::cutsceneFrameTick();
    fadeTraceFrame();
    startStageProbe();
}

inline void uiInit() {
    ::manager::debugUI().init();
}
inline bool uiInitialized() {
    return ::manager::debugUI().initialized;
}
inline void uiBeginFrame(SDL_Window* w) {
    ::manager::debugUI().beginFrame(w);
}
inline void uiDraw() {
    ::manager::debugUI().draw();
    ::manager::debugUI().endFrame();
}
inline void uiShutdown() {
    ::manager::debugUI().shutdown();
}

// The F1 overlays, emitted into the DebugDraw line layer before runtime.h submits view 254.
inline void frameOverlays() {
    surfaceVizFrame();
    // F1 > AOM (custom tools) > Host debug views: collision wireframe (debug/ui/collision_viz.h).
    // AOM_COLL_VIZ turns it on at boot.
    {
        static bool s_vizEnvApplied = false;
        if (!s_vizEnvApplied) {
            s_vizEnvApplied = true;
            if (AOM_DBG_ON(CollViz))
                manager::debugUI().showCollisionViz = true;
        }
        static int s_vizFrame = 0;
        const bool logNow = (++s_vizFrame % 300) == 0;
        const manager::HostVizStats& st = manager::hostVizStats();
        if (manager::debugUI().showCollisionViz) {
            const int before = manager::debugDraw().count;
            manager::hostWalkCollisionViz(manager::debugUI().collVizRadius);
            if (logNow)
                SDL_Log("[coll-viz] centre=%s(%.1f, %.1f, %.1f) radius=%.0f groups=%d surfaces=%d "
                        "line-vertices=%d gather=%.1fms draw=%.1fms eye=%s(%.1f, %.1f, %.1f) fade-depth=%.1f..%.1f",
                        st.haveCentre ? "" : "none ", st.centre[0], st.centre[1], st.centre[2],
                        manager::debugUI().collVizRadius, st.groups, st.surfaces, manager::debugDraw().count - before,
                        st.gatherMs, st.drawMs, st.haveEye ? "" : "none ", st.eye[0], st.eye[1], st.eye[2], st.fadeNear,
                        st.fadeFar);
        }
    }
    {
        ::gamecore::CutsceneDirectorState& cd = ::gamecore::cutsceneDirector();
        if (cd.freeCam && cd.showShotGizmo && cd.shotValid && aom::freeCam().enabled) {
            const float* E = cd.shotEye;
            const float* D = cd.shotDir;
            const float* U = cd.shotUp;
            float dl = std::sqrt(D[0] * D[0] + D[1] * D[1] + D[2] * D[2]);
            if (dl < 1e-6f)
                dl = 1.0f;
            const float dn[3] = {D[0] / dl, D[1] / dl, D[2] / dl};
            float r[3] = {U[1] * dn[2] - U[2] * dn[1], U[2] * dn[0] - U[0] * dn[2],
                          U[0] * dn[1] - U[1] * dn[0]};  // right = up x dir
            float rl = std::sqrt(r[0] * r[0] + r[1] * r[1] + r[2] * r[2]);
            if (rl < 1e-6f) {
                r[0] = 1.0f;
                r[1] = 0.0f;
                r[2] = 0.0f;
                rl = 1.0f;
            }
            r[0] /= rl;
            r[1] /= rl;
            r[2] /= rl;
            const float u2[3] = {dn[1] * r[2] - dn[2] * r[1], dn[2] * r[0] - dn[0] * r[2],
                                 dn[0] * r[1] - dn[1] * r[0]};             // up = dir x right
            const uint32_t cBody = manager::debugColor(255, 80, 80, 255);  // red   = camera body
            const uint32_t cRay = manager::debugColor(255, 230, 60, 255);  // amber = look direction / frustum
            const uint32_t cUp = manager::debugColor(70, 160, 255, 255);   // blue  = up
            const float B = 4.0f, RAY = 36.0f, FAR = 22.0f, HW = 9.0f, HH = 6.0f;
            auto L = [&](const float a[3], const float b[3], uint32_t c) {
                manager::debugDraw().line(a[0], a[1], a[2], b[0], b[1], b[2], c);
            };
            const float bxp[3] = {E[0] + r[0] * B, E[1] + r[1] * B, E[2] + r[2] * B},
                        bxn[3] = {E[0] - r[0] * B, E[1] - r[1] * B, E[2] - r[2] * B};
            const float byp[3] = {E[0] + u2[0] * B, E[1] + u2[1] * B, E[2] + u2[2] * B},
                        byn[3] = {E[0] - u2[0] * B, E[1] - u2[1] * B, E[2] - u2[2] * B};
            L(bxn, bxp, cBody);
            L(byn, byp, cBody);  // body cross (right/up axes)
            const float rayEnd[3] = {E[0] + dn[0] * RAY, E[1] + dn[1] * RAY, E[2] + dn[2] * RAY};
            L(E, rayEnd, cRay);  // look ray
            L(E, byp, cUp);      // up tick
            // small view frustum: 4 corners at distance FAR, eye->corner + the far rectangle.
            const float ctr[3] = {E[0] + dn[0] * FAR, E[1] + dn[1] * FAR, E[2] + dn[2] * FAR};
            float cor[4][3];
            const int sgx[4] = {1, 1, -1, -1}, sgy[4] = {1, -1, -1, 1};
            for (int k = 0; k < 4; ++k) {
                cor[k][0] = ctr[0] + r[0] * HW * sgx[k] + u2[0] * HH * sgy[k];
                cor[k][1] = ctr[1] + r[1] * HW * sgx[k] + u2[1] * HH * sgy[k];
                cor[k][2] = ctr[2] + r[2] * HW * sgx[k] + u2[2] * HH * sgy[k];
                L(E, cor[k], cRay);
            }
            L(cor[0], cor[1], cRay);
            L(cor[1], cor[2], cRay);
            L(cor[2], cor[3], cRay);
            L(cor[3], cor[0], cRay);
        }
    }
    // [cutscene-director: shot-camera PATH] Draw the trajectory the shot camera has followed,
    // as a green polyline through the recorded ring buffer.  Segments longer than ~50 units are
    // skipped (cut hard-jumps) so each cut's arc reads as its own stroke.  Same view-254 layer.
    {
        ::gamecore::CutsceneDirectorState& cd = ::gamecore::cutsceneDirector();
        if (cd.showPath && cd.pathCount >= 2) {
            const uint32_t cPath = manager::debugColor(90, 255, 130, 255);  // green trail
            const int oldest = (cd.pathHead - cd.pathCount + cd.kPathMax) % cd.kPathMax;
            for (int i = 0; i < cd.pathCount - 1; ++i) {
                const int a = (oldest + i) % cd.kPathMax;
                const int b = (oldest + i + 1) % cd.kPathMax;
                const float dx = cd.pathPts[b][0] - cd.pathPts[a][0], dy = cd.pathPts[b][1] - cd.pathPts[a][1],
                            dz = cd.pathPts[b][2] - cd.pathPts[a][2];
                if (dx * dx + dy * dy + dz * dz > 2500.0f)
                    continue;  // cut-jump gap (>50 units) — don't connect
                manager::debugDraw().line(cd.pathPts[a][0], cd.pathPts[a][1], cd.pathPts[a][2], cd.pathPts[b][0],
                                          cd.pathPts[b][1], cd.pathPts[b][2], cPath);
            }
        }
        // FUTURE path (upcoming eye within the cut, sampled ahead by sampleShotFuture) — cyan, so it
        // reads distinctly from the green PAST trail.
        if (cd.showFuture && cd.futureCount >= 2) {
            const uint32_t cFut = manager::debugColor(60, 200, 255, 255);  // cyan = future
            for (int i = 0; i < cd.futureCount - 1; ++i) {
                const float dx = cd.futurePts[i + 1][0] - cd.futurePts[i][0],
                            dy = cd.futurePts[i + 1][1] - cd.futurePts[i][1],
                            dz = cd.futurePts[i + 1][2] - cd.futurePts[i][2];
                if (dx * dx + dy * dy + dz * dz > 2500.0f)
                    continue;  // skip any spurious jump
                manager::debugDraw().line(cd.futurePts[i][0], cd.futurePts[i][1], cd.futurePts[i][2],
                                          cd.futurePts[i + 1][0], cd.futurePts[i + 1][1], cd.futurePts[i + 1][2], cFut);
            }
        }
    }
    // [imgui] F1 > AOM > Host debug views > Character Status window (char_status.h).
    {
        const DebugScaleScope scaled(manager::debugUI().initialized && manager::debugUI().showCharStatus);
        manager::debugUI().drawCharStatusOverlay();
    }
    // [texture-inspector] one-shot readable signal: how many content textures the model/
    // sprite/vram/asset loaders have registered (manager::loadedTextures()). Logs whenever
    // the count grows. AOM_SHOW_DEBUG-gated; the F1 > Texture Inspector window shows them.
    if (::kernel::platform::hostGetEnv("AOM_SHOW_DEBUG")) {
        static size_t s_texSeen = 0;
        const size_t nTex = manager::loadedTextures().size();
        if (nTex != s_texSeen) {
            s_texSeen = nTex;
            SDL_Log("[texture-inspector] %zu content textures registered", nTex);
        }
    }
}

inline void cutsceneSeekTick(gamecore::CutsceneDirectorState& cd) {
    if (cd.seekToCutIndex < 0 || cd.cutCount <= 0)
        return;
    if (!cd.seekRunning) {
        if (cd.seekToCutIndex <= cd.curCutIndex) {
            std::fprintf(stderr,
                         "[cut-seek] REFUSED: cut %d is not ahead of the current cut %d; "
                         "restart the cutscene to see it again\n",
                         cd.seekToCutIndex, cd.curCutIndex);
            cd.seekToCutIndex = -1;
            return;
        }
        cd.seekRunning = true;
        cd.seekSavedSpeed = cd.speed;
        cd.seekSavedPaused = cd.paused;
        cd.seekSavedGamePaused = gameTransportPaused();
        cd.speed = 30.0f;
        cd.paused = false;
        gameTransportSetPaused(false);
        if (AOM_DBG_ON(DiagCutdir))
            std::fprintf(stderr, "[cut-seek] fast-forward %d -> %d\n", cd.curCutIndex, cd.seekToCutIndex);
        return;
    }
    if (cd.curCutIndex < cd.seekToCutIndex)
        return;
    cd.speed = cd.seekSavedSpeed;
    cd.paused = cd.seekSavedPaused;
    gameTransportSetPaused(cd.seekSavedGamePaused);
    cd.seekRunning = false;
    if (AOM_DBG_ON(DiagCutdir))
        std::fprintf(stderr, "[cut-seek] arrived at cut %d\n", cd.curCutIndex);
    cd.seekToCutIndex = -1;
}

// --cutscene-snap: play forward to the requested shot and position, pause, raise snapReady.
inline void cutsceneSnapshotTick() {
    gamecore::CutsceneDirectorState& cd = gamecore::cutsceneDirector();
    cutsceneSeekTick(cd);
    if (!cd.snapActive || cd.snapState >= 2)
        return;
    int32_t popAddr = 0;
    // sect13 0x4031B200 + section offset 0x16700 = 0x40331900 (see THE TABLE ADDRESS block in
    // manager/camera/camera_lws_animation.h).
    for (int32_t sa = cell::manager::cameraLwsSlots, i = 0; i < 10; ++i, sa += 0xc0) {
        if (*reinterpret_cast<int32_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(sa))) != 0) {
            popAddr = sa;
            break;
        }
    }
    const bool resident = (popAddr != 0) && lwsKeyframesResident(popAddr);
    if (cd.snapState == 1) {  // HOLD: frozen, let the pose settle
        cd.paused = true;
        if (--cd.snapSettle <= 0) {
            cd.snapState = 2;
            cd.snapReady = true;
            std::fprintf(stderr, "[cam-snap] READY: shot %d playhead %.2f -- capture now\n", cd.snapShot,
                         cd.snapTargetFrame);
        }
        return;
    }
    if (cd.cutCount <= 0)
        return;  // orient task not publishing yet
    int tgtShot = cd.snapShot;
    if (tgtShot >= cd.cutCount)
        tgtShot = cd.cutCount - 1;
    if (tgtShot < 0)
        tgtShot = 0;
    if (AOM_DBG_ON(DiagCutdir)) {
        static int s_ss = 0;
        if ((s_ss++ % 120) == 0)
            std::fprintf(stderr, "[cam-snap-seek] tgt=%d cur=%d cutCount=%d resident=%d speed=%.1f\n", tgtShot,
                         cd.curCutIndex, cd.cutCount, (int)resident, cd.speed);
    }
    if (cd.curCutIndex < tgtShot)
        return;  // fast-forward at the seeded turbo rate
    if (cd.curCutIndex > tgtShot) {
        std::fprintf(stderr, "[cam-snap] FAILED: shot %d already played (now on shot %d); no capture\n", tgtShot,
                     cd.curCutIndex);
        cd.paused = true;
        cd.snapState = 3;
        return;
    }
    // On the target shot: play it at 1x so the pause lands within a frame of the position.
    cd.speed = 1.0f;
    if (!resident)
        return;
    const int32_t rp = *reinterpret_cast<int32_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(popAddr)) + 0x44);
    const int count = rp ? *reinterpret_cast<int16_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(rp)) + 4) : 0;
    float tgt = 0.0f;
    if (cd.snapPosMode == 1)
        tgt = (cd.snapPosVal / 100.0f) * static_cast<float>(count);  // percent
    else if (cd.snapPosMode == 2)
        tgt = cd.snapPosVal * 30.0f;  // seconds (~30fps)
    else
        tgt = cd.snapPosVal;  // frame
    if (tgt < 0.0f)
        tgt = 0.0f;
    if (count > 1 && tgt > static_cast<float>(count - 1))
        tgt = static_cast<float>(count - 1);
    const float playhead = *reinterpret_cast<float*>(static_cast<uintptr_t>(static_cast<uint32_t>(popAddr)) + 0x0C);
    if (playhead < tgt)
        return;
    cd.paused = true;
    cd.snapTargetFrame = playhead;
    cd.snapState = 1;
    cd.snapSettle = 8;
    std::fprintf(stderr, "[cam-snap] reached shot %d (cutscene %d) at playhead %.2f (asked %.2f of %d) -- holding\n",
                 tgtShot, cd.snapCutsceneId, playhead, tgt, count);
}

// frameEnd hands over the pose the tick committed to camObj (e / dr / u).
inline void cinematicCameraCapture(const float* e, const float* dr, const float* u) {
    {
        gamecore::CutsceneDirectorState& cd = gamecore::cutsceneDirector();
        cd.shotEye[0] = e[0];
        cd.shotEye[1] = e[1];
        cd.shotEye[2] = e[2];
        cd.shotDir[0] = dr[0];
        cd.shotDir[1] = dr[1];
        cd.shotDir[2] = dr[2];
        cd.shotUp[0] = u[0];
        cd.shotUp[1] = u[1];
        cd.shotUp[2] = u[2];
        cd.shotValid = true;
        // (cd.shotCutTime/shotCutFrames = the cut playhead were set by
        //  sampleShotFuture — they freeze on pause, unlike a render-frame count.)

        if (cd.pathClear) {
            cd.pathCount = 0;
            cd.pathHead = 0;
            cd.pathClear = false;
        }
        if (cd.active) {
            bool addPt = (cd.pathCount == 0);
            if (!addPt) {
                const int last = (cd.pathHead - 1 + cd.kPathMax) % cd.kPathMax;
                const float dx = e[0] - cd.pathPts[last][0], dy = e[1] - cd.pathPts[last][1],
                            dz = e[2] - cd.pathPts[last][2];
                addPt = (dx * dx + dy * dy + dz * dz) > 0.04f;  // moved > ~0.2 units
            }
            if (addPt) {
                cd.pathPts[cd.pathHead][0] = e[0];
                cd.pathPts[cd.pathHead][1] = e[1];
                cd.pathPts[cd.pathHead][2] = e[2];
                cd.pathHead = (cd.pathHead + 1) % cd.kPathMax;
                if (cd.pathCount < cd.kPathMax)
                    ++cd.pathCount;
                if (AOM_DBG_ON(DiagDemoscene)) {
                    static int s_pc = 0;
                    if ((s_pc++ % 300) == 0)
                        std::fprintf(stderr,
                                     "[cam-path] cutFrame=%.2f/%d past=%d future=%d latest eye=(% .2f,% .2f,% .2f)\n",
                                     cd.shotCutTime, cd.shotCutFrames, cd.pathCount, cd.futureCount, e[0], e[1], e[2]);
                }
            }
        }
        if (cd.logCamOnce || cd.logCamContinuous) {
            std::fprintf(stderr,
                         "[cam-log] cut=%d/%d cutFrame=%.2f/%d shot eye=(% .3f,% .3f,% .3f) dir=(% .4f,% .4f,% .4f) | "
                         "free eye=(% .3f,% .3f,% .3f) yaw=% .1f pitch=% .1f deg active=%d\n",
                         (cd.curCutIndex >= 0 ? cd.curCutIndex + 1 : 0), (cd.cutCount > 0 ? cd.cutCount : 0),
                         cd.shotCutTime, cd.shotCutFrames, e[0], e[1], e[2], dr[0], dr[1], dr[2], aom::freeCam().x,
                         aom::freeCam().y, aom::freeCam().z, aom::freeCam().yaw * 57.29578f,
                         aom::freeCam().pitch * 57.29578f, (int)(cd.freeCam && aom::freeCam().enabled));
            cd.logCamOnce = false;
        }
    }
}

// Stash the active view / projection (ctx+0x1a0 / +0x1e0) for the shot-camera gizmo.
inline void stashShotMatrices(const std::uint8_t* ctx) {
    gamecore::CutsceneDirectorState& cd = gamecore::cutsceneDirector();
    std::memcpy(cd.shotView, ctx + 0x1a0, 64);
    std::memcpy(cd.shotProj, ctx + 0x1e0, 64);  // proj lives at +0x1e0 (faithful slot)
    cd.shotMtxValid = true;
}

// A show flag counts as on only when set to a non-empty value other than "0" / "false".
inline bool showFlag(const char* name) {
    const char* v = std::getenv(name);
    return v && v[0] && std::strcmp(v, "0") != 0 && std::strcmp(v, "false") != 0;
}

// AOM_FREE_CAM=<from>[,<to>]: the host frames the free-fly camera turns on and off; 1 (or any
// value that is not a frame above 1) turns it on at boot.
struct FreeCamSchedule {
    long from = -1, to = -1;
    long frame = 0;
    bool keepPose = false;  // AOM_FREECAM_POSE seeded the first switch-on
    bool was = false;
};
inline FreeCamSchedule& freeCamSchedule() {
    static FreeCamSchedule s;
    return s;
}

// The game camera's context eye and direction (ctx+0x140 / +0x150) the last time the free-fly
// camera recomposed the context.
struct FreeCamGamePose {
    float eye[4] = {}, dir[4] = {};
    bool valid = false;
};
inline FreeCamGamePose& freeCamGamePose() {
    static FreeCamGamePose g;
    return g;
}

// With AOM_FREE_CAM set, every 60th frame logs the rendered eye (ctx+0x140), the game camera's eye,
// the eye in the camera globals the stage streaming reads (0x4022C830), the stage chip the terrain
// stream is centred on, and the player's position, free camera on or off.
inline void freeCamLog(const std::uint8_t* ctx, const float* gameEye) {
    static const bool s_on = std::getenv("AOM_FREE_CAM") != nullptr;
    static unsigned s_n = 0;
    if (!s_on || (s_n++ % 60) != 0)
        return;
    float p[3] = {0.0f, 0.0f, 0.0f};
    const bool havePlayer = playerPos(p);
    const float* ce = reinterpret_cast<const ::manager::CameraContext*>(ctx)->position;
    const float* se = &gcGlobal()->cameraPos[0];
    const int* chip = ::kernel::platform::terrainFarStreamCentre();
    SDL_Log("[free-cam] frame=%ld %s%s ctx eye=(%.2f, %.2f, %.2f) game eye=(%.2f, %.2f, %.2f) stream eye=(%.2f, "
            "%.2f, %.2f) chip=(%d, %d) player=%s(%.2f, %.2f, %.2f)",
            freeCamSchedule().frame, aom::freeCam().enabled ? "on" : "off",
            aom::freeCam().streamAtCam ? " stream-at-cam" : "", ce[0], ce[1], ce[2], gameEye[0], gameEye[1], gameEye[2],
            se[0], se[1], se[2], chip[0], chip[1], havePlayer ? "" : "none ", p[0], p[1], p[2]);
}

// st_camfinalizer's seam: it has copied the context eye (the free camera's, while that flies) into
// the camera globals. Unless "Stream terrain at free cam" is on, the game camera's eye and
// direction go back there, so the streaming and area queries keep following the game camera.
inline void freeCamFinalize(std::uint8_t* camGlobals, int flag) {
    const aom::FreeCam& fc = aom::freeCam();
    const FreeCamGamePose& g = freeCamGamePose();
    if (!fc.enabled || fc.streamAtCam || !g.valid)
        return;
    if (flag == 0) {
        std::memcpy(camGlobals + 0x00, g.eye, 16);
        std::memcpy(camGlobals + 0x20, g.dir, 16);
    }
    std::memcpy(camGlobals + 0x30, g.eye, 16);
}

// The camera task's seam (doit_cameraman_manager, after update_camera_context): with the free-fly
// camera on, its pose drives the photo camera and the frame's camera object and context are composed
// from it as the photo pass composes them (aom_photoComposeCameraAtRest), so the draws the tick submits are
// seen from it.
inline void freeCamCameraContext(std::uint8_t* ctx, std::uint8_t* camObj) {
    aom::FreeCam& fc = aom::freeCam();
    if (!ctx || !camObj)
        return;
    if (!fc.enabled) {
        freeCamLog(ctx, reinterpret_cast<const ::manager::CameraObj*>(camObj)->position);
        return;
    }
    float* const pose = reinterpret_cast<::manager::CameraObj*>(camObj)->position;  // eye +0x1e0, dir +0x1f0, up +0x200
    if (!fc.inited) {
        const float* d = pose + 4;
        const float dl = std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
        const float dy = dl > 1e-6f ? d[1] / dl : 0.0f;
        fc.x = pose[0];
        fc.y = pose[1];
        fc.z = pose[2];
        fc.yaw = std::atan2(d[0], d[2]);
        fc.pitch = std::asin(dy < -1.0f ? -1.0f : (dy > 1.0f ? 1.0f : dy));
        fc.inited = true;
    }
    FreeCamGamePose& g = freeCamGamePose();
    std::memcpy(g.eye, ctx + 0x140, sizeof g.eye);
    std::memcpy(g.dir, ctx + 0x150, sizeof g.dir);
    g.valid = true;
    float game[3];
    std::memcpy(game, pose, sizeof game);
    ::kernel::platform::PhotoCamera& pc = ::kernel::platform::photoCamera();
    pc.eye[0] = fc.x;
    pc.eye[1] = fc.y;
    pc.eye[2] = fc.z;
    pc.yaw = fc.yaw;
    pc.pitch = fc.pitch;
    ::gamecore::aom_photoComposeCameraAtRest(ctx, camObj);
    freeCamLog(ctx, game);
}

// Boot: AOM_FREE_CAM schedules the free-fly camera; AOM_SHOW_* open the matching ImGui panels so a
// scripted --screenshot run can show them.
inline void startupFromEnv() {
    cameraContextHook() = &freeCamCameraContext;
    cameraFinalizeHook() = &freeCamFinalize;
    aom::freeCam().streamAtCam = showFlag("AOM_FREECAM_STREAM");
    if (const char* v = std::getenv("AOM_FREE_CAM")) {
        FreeCamSchedule& fs = freeCamSchedule();
        long from = 0, to = -1;
        const int n = std::sscanf(v, "%ld,%ld", &from, &to);
        fs.from = (n >= 1 && from > 1) ? from : 0;
        fs.to = (n == 2 && to > fs.from) ? to : -1;
        aom::freeCamSeedFromEnv();  // optional AOM_FREECAM_POSE="x,y,z,yawDeg,pitchDeg"
        fs.keepPose = aom::freeCam().inited;
        SDL_Log("[free-cam] AOM_FREE_CAM: on at frame %ld, off at %ld (-1 never)", fs.from, fs.to);
    }
    auto& ui = ::manager::debugUI();
    if (showFlag("AOM_SHOW_DEBUG"))
        ui.showDebugMenu = true;  // F1
    if (showFlag("AOM_SHOW_MODELS"))
        ui.showLoadedModels = true;  // F2
    if (showFlag("AOM_SHOW_TEXTURES"))
        ui.showTextureInspector = true;  // F3
    if (showFlag("AOM_SHOW_OBJECTS"))
        ui.showObjectInspector = true;
    if (showFlag("AOM_SHOW_RENDERSTATS"))
        ui.showRenderStats = true;
    if (showFlag("AOM_SHOW_PAD"))
        ui.showPadVisualizer = true;
    if (showFlag("AOM_SHOW_ANIM"))
        ui.showAnimEditor = true;
    SDL_Log("[debug-ui] auto-open flags: debugMenu=%d models=%d textures=%d", ui.showDebugMenu, ui.showLoadedModels,
            ui.showTextureInspector);
}

// Before the Mods and debug handlers: the first debug key press opens the risk popup (debug_ui.h).
inline bool debugKeyWarningGate(const SDL_Event& e) {
    return ::manager::debugUI().toolsWarningGate(e, ::kernel::platform::modsDeveloperMode());
}

// One SDL event. F8 switches the free-fly camera; TAB toggles its cursor capture BEFORE ImGui sees
// it (ImGui would eat it for widget navigation); then ImGui. Returns true when the event was consumed.
inline bool handleEvent(const SDL_Event& e) {
    if (e.type == SDL_MOUSEBUTTONDOWN)
        ::kernel::platform::hostMenuMouseHeldBack() =
            e.button.which == SDL_TOUCH_MOUSEID &&
            ::manager::imguiBgfxWindowAt(static_cast<float>(e.button.x), static_cast<float>(e.button.y));
    else if (e.type == SDL_MOUSEMOTION && e.motion.which != SDL_TOUCH_MOUSEID)
        ::kernel::platform::hostMenuMouseHeldBack() = false;
    if (e.type == SDL_KEYDOWN && e.key.keysym.sym == SDLK_F8 && !e.key.repeat) {
        aom::freeCam().enabled = !aom::freeCam().enabled;
        return true;
    }
    if ((e.type == SDL_KEYDOWN || e.type == SDL_KEYUP) && e.key.keysym.sym == SDLK_TAB && aom::freeCam().enabled) {
        if (e.type == SDL_KEYDOWN)
            SDL_SetRelativeMouseMode(SDL_GetRelativeMouseMode() ? SDL_FALSE : SDL_TRUE);
        return true;
    }
    return ::manager::debugUI().processEvent(e);
}

// The game lets go of the mouse while a debug window wants the cursor; the free-fly camera manages
// its own capture.
inline bool debugToolOwnsMouse() {
    const auto& ui = ::manager::debugUI();
    return aom::freeCam().enabled || ui.showDebugMenu || ui.showCharStatus || ui.showLoadedModels ||
           ui.showTextureInspector || ui.showObjectInspector || ui.showObjectDetail || ui.showRenderStats ||
           ui.showAnimEditor || ui.showCutsceneDirector || ui.showWarpBoss || ui.showPlayerCheats || ui.showEquipment ||
           ui.showBossPanel || ui.showModelPreview || ui.showRenderOptions || ui.toolsWarningOpen;
}
inline bool debugOwnsMouse() {
    return debugToolOwnsMouse() || ::kernel::platform::hostMenuWantsMouse();
}

// Per frame, before the scheduler tick: the free-fly camera's schedule and switch, then WASD / mouse.
// While it is on, pad 0 reaches the game released (padHeldByHost), so the keys and stick that fly
// it do not also drive the game.
inline void frameUpdate() {
    FreeCamSchedule& fs = freeCamSchedule();
    aom::FreeCam& fc = aom::freeCam();
    if (fs.frame == fs.from)
        fc.enabled = true;
    if (fs.frame == fs.to)
        fc.enabled = false;
    ++fs.frame;
    if (fc.enabled != fs.was) {
        if (fc.enabled && !fs.keepPose)
            fc.inited = false;  // seeded from the game camera on its next frame
        fs.keepPose = false;
        fs.was = fc.enabled;
        ::gamecore::cutsceneDirector().freeCam = fc.enabled;
        // An automated run's window is hidden: grabbing the mouse would take the user's cursor.
        if (std::getenv("AOM_HIDDEN_WINDOW") == nullptr && std::getenv("AOM_HEADLESS") == nullptr)
            SDL_SetRelativeMouseMode(fc.enabled ? SDL_TRUE : SDL_FALSE);
        SDL_Log("[free-cam] %s at frame %ld", fc.enabled ? "on (game input held)" : "off", fs.frame - 1);
    }
    padHeldByHost() = fc.enabled;
    aom::freeCamUpdate();
}

// Once per display frame, before the game freeze is applied: who has the controllers, then the transport's
// schedule and sound hold.
inline void displayFrame() {
    debugPadFrame();
    gameTransportFrame();
}
inline void frozenFrameShot() {
    gameTransportFrozenShot();
    photoCamTestFrame();
}

// --screenshot: whether to request the capture this frame. With --cutscene-snap the capture waits
// for the held shot to settle, and the run stops 12 frames later so the async PNG delivers.
inline bool screenshotDue(std::uint64_t frameNo, std::uint64_t captureFrame, bool& running) {
    static std::uint64_t s_snapCapAt = 0;
    auto& cd = ::gamecore::cutsceneDirector();
    bool due = false;
    if (cd.snapActive) {
        if (cd.snapReady && s_snapCapAt == 0)
            s_snapCapAt = frameNo;
        due = (s_snapCapAt != 0 && frameNo == s_snapCapAt);
        if (s_snapCapAt != 0 && frameNo >= s_snapCapAt + 12)
            running = false;
        if (cd.snapState == 3)
            running = false;  // target shot already played: nothing to capture
    } else {
        due = (frameNo == captureFrame);
    }
    return due;
}

inline char* replayDumpPrefix() {
    static char s_path[600] = {};
    return s_path;
}

// AOM_VIRTUAL_PAD=<vid>:<pid> (hex): a virtual SDL pad of that vendor and product, attached on the first frame and
// taken as the pad that pressed last, so kernel::bindings::padFamily shows its pictures in a run with no pad.
inline void virtualPadTick() {
    static bool s_done = false;
    if (s_done)
        return;
    s_done = true;
    const char* env = std::getenv("AOM_VIRTUAL_PAD");
    unsigned vid = 0, pid = 0;
    if (!env || std::sscanf(env, "%x:%x", &vid, &pid) != 2)
        return;
    if (!SDL_WasInit(SDL_INIT_GAMECONTROLLER) && SDL_InitSubSystem(SDL_INIT_GAMECONTROLLER) != 0) {
        SDL_Log("[virtual-pad] no game controller subsystem: %s", SDL_GetError());
        return;
    }
    SDL_VirtualJoystickDesc d;
    SDL_zero(d);
    d.version = SDL_VIRTUAL_JOYSTICK_DESC_VERSION;
    d.type = SDL_JOYSTICK_TYPE_GAMECONTROLLER;
    d.naxes = SDL_CONTROLLER_AXIS_MAX;
    d.nbuttons = SDL_CONTROLLER_BUTTON_MAX;
    d.axis_mask = (1u << SDL_CONTROLLER_AXIS_MAX) - 1;
    d.button_mask = (1u << SDL_CONTROLLER_BUTTON_MAX) - 1;
    d.vendor_id = static_cast<Uint16>(vid);
    d.product_id = static_cast<Uint16>(pid);
    d.name = "AOM virtual pad";
    const int index = SDL_JoystickAttachVirtualEx(&d);
    SDL_GameController* c = index >= 0 ? SDL_GameControllerOpen(index) : nullptr;
    if (!c) {
        SDL_Log("[virtual-pad] %04X:%04X not attached: %s", vid, pid, SDL_GetError());
        return;
    }
    ::kernel::bindings::lastPadInstanceCell() = SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(c));
    SDL_Log("[virtual-pad] %04X:%04X attached, SDL type %d", vid, pid, static_cast<int>(SDL_GameControllerGetType(c)));
}

// AOM_SHOT_FRAMES=<first>,<every>,<count>,<prefix>: capture <count> backbuffer PNGs <every> host
// frames apart from frame <first>, as <prefix>_f<frame>.png, then stop the run.
inline void frameSeriesShotTick(std::uint64_t frameNo, bool& running) {
    virtualPadTick();
    eyeglow_probe::tick(frameNo);
    fur_probe::tick(frameNo);
    fur_all_probe::tick(frameNo);
    static long long s_first = -2, s_every = 10, s_count = 1, s_taken = 0;
    static char s_prefix[512] = {};
    static std::uint64_t s_stopAt = 0;
    if (exitOnLogSeen())
        running = false;
    if (s_first == -2) {
        const char* env = std::getenv("AOM_SHOT_FRAMES");
        if (!env || std::sscanf(env, "%lld,%lld,%lld,%511s", &s_first, &s_every, &s_count, s_prefix) < 4 ||
            s_first < 0 || s_every <= 0)
            s_first = -1;
    }
    if (s_first < 0)
        return;
    if (s_stopAt && frameNo >= s_stopAt)
        running = false;
    if (s_taken >= s_count || static_cast<long long>(frameNo) < s_first ||
        (static_cast<long long>(frameNo) - s_first) % s_every != 0)
        return;
    char path[600];
    std::snprintf(path, sizeof(path), "%s_f%llu.png", s_prefix, static_cast<unsigned long long>(frameNo));
    requestFrameShot(path);
    // AOM_GSVRAM_DUMP=1: also every GS target of this frame's replay (GsVramBackend::dumpTarget); =layers: and the
    // display after each display-list layer.
    if (std::getenv("AOM_GSVRAM_DUMP")) {
        std::snprintf(path, sizeof(path), "%s_f%llu_gs", s_prefix, static_cast<unsigned long long>(frameNo));
        ::kernel::getGsVramBackend().armDump(path);
        std::snprintf(replayDumpPrefix(), 600, "%s_f%llu_r", s_prefix, static_cast<unsigned long long>(frameNo));
    }
    if (++s_taken == s_count)
        s_stopAt = frameNo + 12;
}

// AOM_GSVRAM_DUMP with AOM_TICK_REPLAYS: each replay k (1..n) of a captured tick dumps its GS targets as well,
// as <prefix>_f<frame>_r<k>gs; the last one ends it.
inline void armReplayDump(int k, bool last) {
    if (replayDumpPrefix()[0] == 0)
        return;
    char path[620];
    std::snprintf(path, sizeof(path), "%s%dgs", replayDumpPrefix(), k);
    ::kernel::getGsVramBackend().armDump(path);
    if (last)
        replayDumpPrefix()[0] = 0;
}

// AOM_SHOT_SERIES=<cut>,<every>,<count>,<prefix>: while the orient task plays 0-based cut <cut>,
// capture <count> backbuffer PNGs <every> frames apart as <prefix>_<k>.png, then stop the run.
// <cut> = -1 only logs each cut change with its frame number. Runs without --screenshot.
inline void seriesShotTick(std::uint64_t frameNo, bool& running) {
    frameSeriesShotTick(frameNo, running);
    static int s_cut = -3, s_every = 10, s_count = 6, s_taken = 0, s_lastCut = -2;
    static char s_prefix[512] = {};
    static std::uint64_t s_enter = 0, s_stopAt = 0;
    if (s_cut == -3) {
        const char* env = std::getenv("AOM_SHOT_SERIES");
        if (!env) {
            s_cut = -4;
            return;
        }
        if (std::sscanf(env, "%d,%d,%d,%511s", &s_cut, &s_every, &s_count, s_prefix) < 1)
            s_cut = -4;
    }
    if (s_cut == -4)
        return;
    const int cur = ::gamecore::cutsceneDirector().curCutIndex;
    if (cur != s_lastCut) {
        SDL_Log("[shot-series] frame=%llu cut %d -> %d", static_cast<unsigned long long>(frameNo), s_lastCut, cur);
        s_lastCut = cur;
        if (cur == s_cut)
            s_enter = frameNo;
    }
    if (s_cut < 0 || cur != s_cut || s_taken >= s_count) {
        if (s_stopAt && frameNo >= s_stopAt)
            running = false;
        return;
    }
    const std::uint64_t rel = frameNo - s_enter;
    if (s_every > 0 && rel % static_cast<std::uint64_t>(s_every) == 0) {
        char path[600];
        std::snprintf(path, sizeof(path), "%s_%d.png", s_prefix, s_taken);
        bgfx::requestScreenShot(BGFX_INVALID_HANDLE, path);
        SDL_Log("[shot-series] frame=%llu cut=%d request %s", static_cast<unsigned long long>(frameNo), cur, path);
        if (std::getenv("AOM_GSVRAM_DUMP")) {
            std::snprintf(path, sizeof(path), "%s_%d_gs", s_prefix, s_taken);
            ::kernel::getGsVramBackend().armDump(path);
        }
        if (++s_taken == s_count)
            s_stopAt = frameNo + 12;
    }
}

#else  // !AOM_DEBUG_TOOLS

inline void frameStart() {}
inline void uiInit() {}
inline bool uiInitialized() {
    return false;
}
inline void uiBeginFrame(SDL_Window*) {}
inline void uiDraw() {}
inline void uiShutdown() {}
inline void frameOverlays() {}
inline void cutsceneSnapshotTick() {}
inline void armReplayDump(int, bool) {}
inline void cinematicCameraCapture(const float*, const float*, const float*) {}
inline void stashShotMatrices(const std::uint8_t*) {}
inline void startupFromEnv() {}
inline bool debugPadEvent(const SDL_Event&) {
    return false;
}
inline bool debugKeyWarningGate(const SDL_Event&) {
    return false;
}
inline bool handleEvent(const SDL_Event&) {
    return false;
}
inline bool debugToolOwnsMouse() {
    return false;
}
inline bool debugOwnsMouse() {
    return ::kernel::platform::hostMenuWantsMouse();
}
inline void frameUpdate() {}
inline void displayFrame() {}
inline void frozenFrameShot() {}
inline void photoModeTestInput(std::uint16_t*, float (*)[4]) {}
inline void photoModeTestEnd() {}
inline void photoImageTestOverride() {}
inline bool screenshotDue(std::uint64_t frameNo, std::uint64_t captureFrame, bool&) {
    return frameNo == captureFrame;
}
inline void seriesShotTick(std::uint64_t, bool&) {}

#endif  // AOM_DEBUG_TOOLS

}  // namespace aom::dbg
