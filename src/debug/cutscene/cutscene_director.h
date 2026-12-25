#pragma once
#if AOM_DEBUG_TOOLS  // whole file: host debug tools (CMake AOM_DEBUG_TOOLS)
#include "../../debug/debug_hooks_backend.h"

#include <cstdint>
#include <cstdlib>  // std::getenv / std::atof (headless diagnostic seed)
#include <cstdio>   // diagnostic
#include <cstring>

namespace gamecore {

struct CutsceneDirectorState {
    // ---- master ----
    bool active = false;  // the panel is driving the clock (else this header is inert)
    // ---- transport ----
    bool paused = false;  // freeze every game clock (tick quantum -> 0)
    float speed = 1.0f;   // playback rate multiplier (slow-mo / fast-fwd), 0.05 .. 4.0
    int stepFrames = 0;   // queued single-frame steps (consumed 1/render-frame by cutsceneFrameTick)
    // ---- live readback (for the panel) ----
    float lastRealDelta = 0.0f;  // the host tick quantum last added, in seconds (BEFORE scaling)
    float appliedDelta = 0.0f;   // the same quantum after scaling
    double elapsedTime = 0.0;    // accumulated APPLIED delta since active (seconds), updated once/frame
    uint64_t playedFrames = 0;   // render-frames the cinematic actually advanced (appliedDelta>0)
    bool envSeeded = false;      // one-time AOM_CUTSCENE_* seed done
    bool envActivated = false;   // activated by AOM_CUTSCENE_* (not the panel) -> panel close must NOT clear it
    // ---- cut navigation (Slice B) — published by the camera-orient task, consumed by the panel ----
    int curCutIndex = -1;      // 0-based index of the cut the orient task is currently playing
    int cutCount = -1;         // total cuts in the OP1 demo-orient table
    int curCutNumber = -1;     // the live LWS camera-cut number (aom::dbg::orientCutNumberPublish) of the current cut
    int seekToCutIndex = -1;   // PANEL request: fast-forward to this later cut (0-based); -1 = none.
                               // Cleared on arrival or refusal (an earlier cut cannot be replayed).
    bool seekRunning = false;  // a fast-forward is in progress
    float seekSavedSpeed = 1.0f;  // speed / pause restored on arrival
    bool seekSavedPaused = false;
    bool seekSavedGamePaused = false;  // the menu-bar transport's pause, also lifted for the seek
    bool freeCam = false;              // panel: fly the scene yourself (overrides the cinematic view)
    bool showShotGizmo = true;         // panel: draw the shot-camera marker + look-ray in the scene
    bool logCamContinuous = false;     // panel: log free-cam + shot-cam pose every frame (throttled)
    bool logCamOnce = false;           // panel: one-shot "log now" request (consumed by runtime)
    // captured cinematic ("shot") camera pose — world frame, written each cinematic frame by
    // runtime.h BEFORE any free-cam override (camObj +0x1E0 eye / +0x1F0 dir / +0x200 up).
    bool shotValid = false;
    float shotCutTime = 0.0f;  // playhead WITHIN the current cut (keyframe-frames) — FREEZES on pause
    int shotCutFrames = 0;     // total frames in the current cut (ANB frame count)
    float shotEye[3] = {0.0f, 0.0f, 0.0f};
    float shotDir[3] = {0.0f, 0.0f, 1.0f};
    float shotUp[3] = {0.0f, 1.0f, 0.0f};
    // active render view/proj (the free-cam view while flying) — stored for the 1-frame-lagged
    // gizmo overlay (drawn in the skeleton-overlay region, which runs before the camera block).
    bool shotMtxValid = false;
    float shotView[16] = {0};
    float shotProj[16] = {0};
    enum { kPathMax = 4096 };
    bool showPath = false;       // panel: draw the followed (PAST) path — green
    bool pathClear = false;      // panel: one-shot clear request (consumed by runtime)
    int pathHead = 0;            // next write slot (ring)
    int pathCount = 0;           // valid points (<= kPathMax)
    float pathPts[kPathMax][3];  // shot-camera eye positions (world), PAST
    // ---- FUTURE path (upcoming shot-camera eye within the current cut) — drawn a 2nd color ----
    // Recomputed each cinematic frame by sampling the LWS anim ahead of the playhead (a saved copy
    // of the clock is advanced through the rest of the cut, re-sampled, then restored).
    enum { FUTURE_MAX = 48 };
    bool showFuture = false;  // panel: draw the UPCOMING path — cyan
    int futureCount = 0;
    float futurePts[FUTURE_MAX][3];
    bool snapActive = false;
    int snapCutsceneId = 1;  // 1 = OP1 (the only cinematic currently wired)
    int snapShot = -1;       // target cut (0-based)
    int snapPosMode = 0;     // 0 = frame, 1 = percent (0..100), 2 = seconds
    float snapPosVal = 0.0f;
    int snapState = 0;             // 0 = play forward, 1 = hold, 2 = ready, 3 = shot already played
    int snapSettle = 0;            // frames to settle on the held pose before snapReady
    float snapTargetFrame = 0.0f;  // playhead the pause landed on (keyframe-frames)
    bool snapReady = false;        // held + settled -> main.cpp may capture
    // Headless panel script: AOM_CUTSCENE_SCRIPT=<frame>:<op>,...  op = pause | play | <cut number>
    enum { SCRIPT_MAX = 16 };
    long long scriptAt[SCRIPT_MAX] = {};
    int scriptOp[SCRIPT_MAX] = {};  // -1 pause, -2 play, else the 0-based cut to jump to
    int scriptCount = 0;
    long long frames = 0;
};

inline CutsceneDirectorState& cutsceneDirector() {
    static CutsceneDirectorState s;
    return s;
}

// One-time headless diagnostic seed (no display needed to drive the transport): AOM_CUTSCENE_PAUSE
// starts the cinematic frozen; AOM_CUTSCENE_SPEED=<f> sets a playback rate.  Called lazily from
// cutsceneClockScale so the first tick seeds it.  The F1 panel overrides these at runtime.
inline void cutsceneEnvSeedOnce(CutsceneDirectorState& d) {
    if (d.envSeeded)
        return;
    d.envSeeded = true;
    const char* pz = std::getenv("AOM_CUTSCENE_PAUSE");
    const char* sp = std::getenv("AOM_CUTSCENE_SPEED");
    if (pz != nullptr) {
        d.active = true;
        d.envActivated = true;
        d.paused = true;
    }
    if (sp) {
        float v = static_cast<float>(std::atof(sp));
        if (v > 0.0f) {
            d.active = true;
            d.envActivated = true;
            d.speed = v;
        }
    }
    if (std::getenv("AOM_CUTSCENE_PATH")) {  // headless: activate + draw the shot-camera path trail
        d.active = true;
        d.envActivated = true;
        d.showPath = true;
        d.showFuture = true;
    }
    // Snapshot: AOM_CUTSCENE_SNAP_SHOT=<0-based cut> [+ one of _FRAME / _PCT / _TIME] plays forward to
    // that shot+position, freezes, and (with --screenshot) captures.
    if (const char* sh = std::getenv("AOM_CUTSCENE_SNAP_SHOT")) {
        d.active = true;
        d.envActivated = true;
        d.snapActive = true;
        d.snapShot = std::atoi(sh);
        if (const char* idv = std::getenv("AOM_CUTSCENE_SNAP_ID"))
            d.snapCutsceneId = std::atoi(idv);
        if (const char* f = std::getenv("AOM_CUTSCENE_SNAP_FRAME")) {
            d.snapPosMode = 0;
            d.snapPosVal = static_cast<float>(std::atof(f));
        } else if (const char* p = std::getenv("AOM_CUTSCENE_SNAP_PCT")) {
            d.snapPosMode = 1;
            d.snapPosVal = static_cast<float>(std::atof(p));
        } else if (const char* t = std::getenv("AOM_CUTSCENE_SNAP_TIME")) {
            d.snapPosMode = 2;
            d.snapPosVal = static_cast<float>(std::atof(t));
        } else {
            d.snapPosMode = 0;
            d.snapPosVal = 0.0f;
        }
        if (!std::getenv("AOM_CUTSCENE_SPEED"))
            d.speed = 30.0f;  // turbo up to the target shot
    }
    if (const char* sc = std::getenv("AOM_CUTSCENE_SCRIPT")) {
        d.active = true;
        d.envActivated = true;
        const char* q = sc;
        while (*q != '\0' && d.scriptCount < CutsceneDirectorState::SCRIPT_MAX) {
            char* end = nullptr;
            const long long at = std::strtoll(q, &end, 10);
            if (end == q || *end != ':')
                break;
            q = end + 1;
            int op = 0;
            if (std::strncmp(q, "pause", 5) == 0) {
                op = -1;
                q += 5;
            } else if (std::strncmp(q, "play", 4) == 0) {
                op = -2;
                q += 4;
            } else {
                op = static_cast<int>(std::strtol(q, &end, 10)) - 1;
                if (end == q || op < 0)
                    break;
                q = end;
            }
            d.scriptAt[d.scriptCount] = at;
            d.scriptOp[d.scriptCount++] = op;
            if (*q == ',')
                ++q;
        }
    }
    if (d.active && AOM_DBG_ON(DiagCutdir))
        std::fprintf(stderr, "[cutscene-dir] env-activated: paused=%d speed=%.2f (AOM_CUTSCENE_PAUSE/SPEED)\n",
                     (int)d.paused, d.speed);
}

// The factor applied to one render frame's host tick quantum (realSec = that quantum in seconds).
// Returns 1 unless the panel/env set active=true.
inline double cutsceneClockScale(float realSec) {
    CutsceneDirectorState& d = cutsceneDirector();
    cutsceneEnvSeedOnce(d);
    if (!d.active)
        return 1.0;
    double k = (d.paused && d.stepFrames <= 0) ? 0.0 : static_cast<double>(d.speed);
    if (!(k >= 0.0))
        k = 0.0;  // guard NaN / negative
    d.lastRealDelta = realSec;
    d.appliedDelta = static_cast<float>(realSec * k);
    return k;
}

// Env-seeded turbo is OP1-scoped: past it the frame-counted stage unload races the sped-up cut playback and crashes.
inline void cutsceneEndEnvTurbo(const char* at) {
    CutsceneDirectorState& d = cutsceneDirector();
    cutsceneEnvSeedOnce(d);
    if (!d.active || !d.envActivated || d.snapActive || !(d.speed > 1.0f))
        return;
    SDL_Log("[cutscene-cli] turbo %.1fx ended at %s -> 1x", d.speed, at);
    d.speed = 1.0f;
}

// Once per render frame (called from runtime.h frameEnd): consume one queued step (so a Step lasts
// ~one render frame) and accumulate the display counters.  Inert unless active.
inline void cutsceneFrameTick() {
    CutsceneDirectorState& d = cutsceneDirector();
    cutsceneEnvSeedOnce(d);
    if (!d.active)
        return;
    ++d.frames;
    for (int i = 0; i < d.scriptCount; ++i) {
        if (d.scriptAt[i] != d.frames)
            continue;
        if (d.scriptOp[i] == -1)
            d.paused = true;
        else if (d.scriptOp[i] == -2)
            d.paused = false;
        else
            d.seekToCutIndex = d.scriptOp[i];
        std::fprintf(stderr, "[cutscene-dir] script frame %lld: op %d (cut %d/%d)\n", d.frames, d.scriptOp[i],
                     d.curCutIndex + 1, d.cutCount);
    }
    if (d.appliedDelta > 0.0f) {
        d.elapsedTime += static_cast<double>(d.appliedDelta);
        ++d.playedFrames;
    }
    if (d.paused && d.stepFrames > 0)
        --d.stepFrames;  // a Step plays for ~one render frame, then re-freezes
}

}  // namespace gamecore
#endif  // AOM_DEBUG_TOOLS
