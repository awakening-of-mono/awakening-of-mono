#pragma once
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include <SDL.h>
#include <bgfx/bgfx.h>
#ifndef _WIN32
#include <ctime>
#endif
#include "debug_hooks_backend.h"
#include "view_kinds.h"
#include "host_prof.h"
#include "../kernel/render/bgfx_debug_backend.h"

namespace aom::dbg {

enum class FramePhase : int {
    Start = 0,  // top of the main loop
    Events,     // SDL events + debug-tool input done
    Pad,        // padRead (VBlank raise) done
    Begin,      // frameBegin done
    Tick,       // gamecoreTick done (game logic + draw submission)
    End,        // frameEnd done
    PrePace,    // dlSwap work before the pacing wait done
    Paced,      // pacing wait done
    Swapped,    // bgfx::frame() returned
    Count
};

#if AOM_DEBUG_TOOLS

// AOM_SIM_REFRESH_HZ=<hz>: after each bgfx::frame(), wait for the next vblank of a display at that
// rate, so a hidden window (whose present does not wait) behaves as such a display for the pacing.
inline int simulatedRefreshHz() {
    static const int s_hz = [] {
        const char* v = std::getenv("AOM_SIM_REFRESH_HZ");
        return v ? std::max(0, std::atoi(v)) : 0;
    }();
    return s_hz;
}
// AOM_SIM_VSYNC_OFF=1: the simulated display with VSync off: the pacing knows its rate, no present waits for it.
inline bool simulatedVsyncOff() {
    static const bool s_off = std::getenv("AOM_SIM_VSYNC_OFF") != nullptr;
    return s_off;
}
inline void simulatedVblankWait() {
    const int s_hz = simulatedRefreshHz();
    if (s_hz <= 0 || simulatedVsyncOff())
        return;
    static uint64_t s_next = 0;
    const uint64_t freq = SDL_GetPerformanceFrequency(), period = freq / static_cast<uint64_t>(s_hz);
    uint64_t now = SDL_GetPerformanceCounter();
    if (s_next == 0 || now > s_next + period) {
        s_next = now + period;
        return;
    }
    while (now < s_next) {
        if (s_next - now > freq / 500)
            SDL_Delay(static_cast<uint32_t>((s_next - now - freq / 1000) * 1000 / freq));
        now = SDL_GetPerformanceCounter();
    }
    s_next += period;
}

// AOM_TICK_REPLAYS=<n> (with frame_interpolation): n display frames that replay the tick after each GP
// pass, so a frame-locked run shows each tick n + 1 times. AOM_TICK_REPLAY_SHOT=1 moves AOM_SHOT_FRAMES'
// captures to the tick's last replay.
inline int tickReplays() {
    static const int s_n = [] {
        const char* v = std::getenv("AOM_TICK_REPLAYS");
        return v ? std::max(0, std::atoi(v)) : 0;
    }();
    return s_n;
}
// AOM_TICK_REPLAY_FRAMES=<first>,<last>: only the ticks of host frames first..last are replayed.
inline bool tickReplayFrame(uint64_t frameNo) {
    static long long s_first = -2, s_last = -1;
    if (s_first == -2) {
        const char* v = std::getenv("AOM_TICK_REPLAY_FRAMES");
        if (!v || std::sscanf(v, "%lld,%lld", &s_first, &s_last) != 2)
            s_first = -1;
    }
    return s_first < 0 || (static_cast<long long>(frameNo) >= s_first && static_cast<long long>(frameNo) <= s_last);
}
inline bool tickReplayShot() {
    static const bool s_on = std::getenv("AOM_TICK_REPLAY_SHOT") != nullptr;
    return s_on;
}
inline char* deferredShot() {
    static char s_path[600] = {};
    return s_path;
}
inline void requestFrameShot(const char* path) {
    if (tickReplays() > 0 && tickReplayShot())
        std::snprintf(deferredShot(), 600, "%s", path);
    else
        bgfx::requestScreenShot(BGFX_INVALID_HANDLE, path);
}
inline void takeDeferredShot() {
    if (deferredShot()[0] == 0)
        return;
    bgfx::requestScreenShot(BGFX_INVALID_HANDLE, deferredShot());
    deferredShot()[0] = 0;
}

struct FrameTimingState {
    bool checked = false;
    bool enabled = false;
    std::string path;
    char capsLine[96] = "# renderer=?";
    uint64_t freq = 0;
    uint64_t t0 = 0;
    uint64_t mark[static_cast<int>(FramePhase::Count)] = {};
    uint32_t logLines = 0;
    uint32_t meshBuilds = 0;
    bool presented = false;  // this row's bgfx::frame() showed a picture
    // 1: a replay of the held tick; 2: the held tick's picture was restored; 4: the display presented again; 8: the
    // picture was drawn through a blended camera (an in-between picture).
    uint32_t kind = 0;
    // runtime::displayPacedFieldsDue: the passes due, the time past the next field's edge before them (ms) and the
    // display frames that had shown the held tick; due 255 on a row the pacing did not decide.
    uint32_t paceDue = 255, paceShown = 0;
    float paceLagMs = 0.0f;
    // runtime::noteFrameSubmitted: the row's last bgfx frame number, the room's cost estimate (ms, -1 while unknown)
    // and the room's state: 1 the blend tries held off, 2 blending ahead of the clock (runtime::blendRoomAhead),
    // 3 paced (kernel::BlendPace), 4 run as with 60 (kernel::platform::CatchUp), 0 else.
    uint32_t bgfxFrame = 0, roomHeld = 0;
    float roomMs = -1.0f;
    char clockLine[128] = "";
    SDL_LogOutputFunction chainFn = nullptr;
    void* chainUser = nullptr;
    struct Row {
        uint32_t frame;
        float tMs, frameMs;
        float ph[static_cast<int>(FramePhase::Count)];
        float bgfxCpuMs, bgfxGpuMs, waitRenderMs, waitSubmitMs;
        uint32_t draws, logLines, meshBuilds;
        uint32_t presented;
        uint32_t kind;
        uint32_t due, shown;
        float lagMs;
        uint32_t bgfxFrame, gpuFrame, held;
        float roomMs;
        double gpuEndMs;  // when the GPU finished gpu_frame, on its own clock
    };
    std::vector<Row> rows;
    // AOM_FRAME_TIMING_VIEWS=<path>: GPU ms per pass kind (view_kinds.h), one row per frame.
    struct ViewRow {
        uint32_t frame, gpuFrame;
        float frameGpuMs, unmatchedMs;
        float ms[kVkCount];
        uint16_t views[kVkCount];
        uint32_t draws[kVkCount];
        float mpx[kVkCount];
    };
    std::string viewsPath;
    std::vector<ViewRow> viewRows;
    static constexpr int kHistory = 240;
    Row history[kHistory] = {};
    int historyHead = 0;  // next slot to write
    int historyCount = 0;
};

inline FrameTimingState& frameTiming() {
    static FrameTimingState s;
    return s;
}

// AOM_EXIT_ON_LOG=<text> (with AOM_FRAME_TIMING): the run ends by itself, its CSVs written, once a log line holds
// the text (frameSeriesShotTick stops the loop).
inline bool& exitOnLogSeen() {
    static bool s_seen = false;
    return s_seen;
}
inline void frameTimingLogHook(void*, int category, SDL_LogPriority prio, const char* msg) {
    auto& s = frameTiming();
    ++s.logLines;
    static const char* const s_exitOn = std::getenv("AOM_EXIT_ON_LOG");
    if (s_exitOn && *s_exitOn && msg && std::strstr(msg, s_exitOn) != nullptr)
        exitOnLogSeen() = true;
    if (msg && std::strncmp(msg, "[gs-mesh] meshRes=", 18) == 0)
        ++s.meshBuilds;
    if (s.chainFn)
        s.chainFn(s.chainUser, category, prio, msg);
}

inline void frameTimingWriteViews() {
    auto& s = frameTiming();
    if (s.viewsPath.empty() || s.viewRows.empty())
        return;
    std::FILE* f = std::fopen(s.viewsPath.c_str(), "w");
    if (!f)
        return;
    std::fprintf(f, "%s\n", s.capsLine);
    std::fprintf(f, "frame,gpu_frame,frame_gpu_ms,unmatched_ms");
    for (int k = 0; k < kVkCount; ++k)
        std::fprintf(f, ",%s_ms,%s_views,%s_draws,%s_mpx", viewKindName(k), viewKindName(k), viewKindName(k),
                     viewKindName(k));
    std::fprintf(f, "\n");
    for (const auto& r : s.viewRows) {
        std::fprintf(f, "%u,%u,%.3f,%.3f", r.frame, r.gpuFrame, r.frameGpuMs, r.unmatchedMs);
        for (int k = 0; k < kVkCount; ++k)
            std::fprintf(f, ",%.3f,%u,%u,%.2f", r.ms[k], r.views[k], r.draws[k], r.mpx[k]);
        std::fprintf(f, "\n");
    }
    std::fclose(f);
}

inline void frameTimingWrite() {
    hostProfWrite();
    frameTimingWriteViews();
    auto& s = frameTiming();
    if (!s.enabled || s.rows.empty())
        return;
    std::FILE* f = std::fopen(s.path.c_str(), "w");
    if (!f)
        return;
    std::fprintf(f, "%s\n", s.capsLine);
    if (s.clockLine[0] != 0)
        std::fprintf(f, "%s\n", s.clockLine);
    std::fprintf(
        f,
        "frame,t_ms,frame_ms,events_ms,pad_ms,begin_ms,tick_ms,end_ms,preswap_ms,"
        "pace_ms,bgfxframe_ms,bgfx_cpu_ms,bgfx_gpu_ms,wait_render_ms,wait_submit_ms,"
        "draws,log_lines,mesh_builds,presented,kind,due,lag_ms,shown,bgfx_frame,gpu_frame,room_ms,held,gpu_end_ms\n");
    for (const auto& r : s.rows) {
        std::fprintf(f,
                     "%u,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,"
                     "%u,%u,%u,%u,%u,%u,%.3f,%u,%u,%u,%.3f,%u,%.3f\n",
                     r.frame, r.tMs, r.frameMs, r.ph[1], r.ph[2], r.ph[3], r.ph[4], r.ph[5], r.ph[6], r.ph[7], r.ph[8],
                     r.bgfxCpuMs, r.bgfxGpuMs, r.waitRenderMs, r.waitSubmitMs, r.draws, r.logLines, r.meshBuilds,
                     r.presented, r.kind, r.due, r.lagMs, r.shown, r.bgfxFrame, r.gpuFrame, r.roomMs, r.held,
                     r.gpuEndMs);
    }
    std::fclose(f);
}

inline bool frameTimingOn() {
    auto& s = frameTiming();
    if (!s.checked) {
        s.checked = true;
        const char* p = envParam("AOM_FRAME_TIMING");
        if (on(Ch::FrameTiming) && p && *p) {
            s.enabled = true;
            s.path = (std::strcmp(p, "1") == 0) ? "aom_frame_timing.csv" : p;
            s.freq = SDL_GetPerformanceFrequency();
            s.t0 = SDL_GetPerformanceCounter();
#ifndef _WIN32
            // t_ms against CLOCK_MONOTONIC (the system's presentation timestamps); SDL's counter is MONOTONIC_RAW.
            timespec ts{};
            clock_gettime(CLOCK_MONOTONIC, &ts);
            std::snprintf(s.clockLine, sizeof(s.clockLine),
                          "# clock perf_at=%llu mono_ns_at=%lld perf_freq=%llu perf0=%llu",
                          static_cast<unsigned long long>(SDL_GetPerformanceCounter()),
                          static_cast<long long>(ts.tv_sec) * 1000000000LL + ts.tv_nsec,
                          static_cast<unsigned long long>(s.freq), static_cast<unsigned long long>(s.t0));
#endif
            if (const bgfx::Caps* c = bgfx::getCaps()) {
                std::snprintf(s.capsLine, sizeof(s.capsLine), "# renderer=%s vendor=0x%04x device=0x%04x",
                              bgfx::getRendererName(c->rendererType), c->vendorId, c->deviceId);
            }
            s.rows.reserve(1 << 16);
            if (const char* v = std::getenv("AOM_FRAME_TIMING_VIEWS"); v && *v) {
                s.viewsPath = v;
                s.viewRows.reserve(1 << 15);
                kernel::setBgfxDebug(BGFX_DEBUG_PROFILER);
            }
            SDL_LogGetOutputFunction(&s.chainFn, &s.chainUser);
            SDL_LogSetOutputFunction(&frameTimingLogHook, nullptr);
            std::atexit(&frameTimingWrite);
        }
    }
    return s.enabled;
}

inline void frameTimingMark(FramePhase p) {
    if (p == FramePhase::Start)
        (void)frameTimingOn();
    frameTiming().mark[static_cast<int>(p)] = SDL_GetPerformanceCounter();
}

inline void frameTimingNotePresent() {
    frameTiming().presented = true;
}
inline void frameTimingNoteKind(uint32_t k) {
    frameTiming().kind |= k;
}
inline void frameTimingNotePace(float lagMs, uint32_t shown) {
    frameTiming().paceLagMs = lagMs;
    frameTiming().paceShown = shown;
}
inline void frameTimingNoteDue(uint32_t due) {
    frameTiming().paceDue = due;
}
inline void frameTimingNoteRoom(uint32_t bgfxFrame, float costMs, uint32_t held) {
    frameTiming().bgfxFrame = bgfxFrame;
    frameTiming().roomMs = costMs;
    frameTiming().roomHeld = held;
}

// After dlSwap: close the row. frame_ms runs from this frame's Start mark to here, so it includes
// the pacing wait and the swap.
inline void frameTimingEndFrame(uint32_t frameNo) {
    const bool csv = frameTimingOn();
    auto& s = frameTiming();
    if (s.freq == 0) {
        s.freq = SDL_GetPerformanceFrequency();
        s.t0 = SDL_GetPerformanceCounter();
    }
    s.mark[static_cast<int>(FramePhase::Swapped)] = SDL_GetPerformanceCounter();
    const double toMs = 1000.0 / static_cast<double>(s.freq);
    FrameTimingState::Row r{};
    r.frame = frameNo;
    const uint64_t start = s.mark[0];
    r.tMs = static_cast<float>((start - s.t0) * toMs);
    r.frameMs = static_cast<float>((s.mark[static_cast<int>(FramePhase::Swapped)] - start) * toMs);
    for (int i = 1; i < static_cast<int>(FramePhase::Count); ++i) {
        const uint64_t a = s.mark[i - 1], b = s.mark[i];
        r.ph[i] = (a && b >= a) ? static_cast<float>((b - a) * toMs) : 0.0f;
    }
    if (const bgfx::Stats* st = bgfx::getStats()) {
        const double cpuMs = st->cpuTimerFreq ? 1000.0 / static_cast<double>(st->cpuTimerFreq) : 0.0;
        const double gpuMs = st->gpuTimerFreq ? 1000.0 / static_cast<double>(st->gpuTimerFreq) : 0.0;
        r.bgfxCpuMs = static_cast<float>((st->cpuTimeEnd - st->cpuTimeBegin) * cpuMs);
        r.bgfxGpuMs = static_cast<float>((st->gpuTimeEnd - st->gpuTimeBegin) * gpuMs);
        r.waitRenderMs = static_cast<float>(st->waitRender * cpuMs);
        r.waitSubmitMs = static_cast<float>(st->waitSubmit * cpuMs);
        r.draws = st->numDraw;
        r.gpuFrame = st->gpuFrameNum;
        r.gpuEndMs = static_cast<double>(st->gpuTimeEnd) * gpuMs;
        if (csv && !s.viewsPath.empty() && st->numViews > 0) {
            FrameTimingState::ViewRow vr{};
            vr.frame = frameNo;
            vr.frameGpuMs = r.bgfxGpuMs;
            for (uint16_t i = 0; i < st->numViews; ++i) {
                const bgfx::ViewStats& vs = st->viewStats[i];
                const float ms = static_cast<float>((vs.gpuTimeEnd - vs.gpuTimeBegin) * gpuMs);
                const ViewKindFrame* kf = viewKindFrame(vs.gpuFrameNum);
                if (kf == nullptr || vs.view >= sizeof(kf->kind) || kf->kind[vs.view] >= kVkCount) {
                    vr.unmatchedMs += ms;
                    continue;
                }
                vr.gpuFrame = vs.gpuFrameNum;
                int k = kf->kind[vs.view];
                if (k == kVkOther) {
                    if (vs.view == 99)
                        k = kVkPresent;
                    else if (vs.view >= 107 && vs.view <= 109)
                        k = kVkPostAa;
                    else if ((vs.view >= 100 && vs.view <= 106) || vs.view == 150)
                        k = kVkBloom;
                }
                vr.ms[k] += ms;
                ++vr.views[k];
                vr.draws[k] += kf->draws[vs.view];
                vr.mpx[k] += static_cast<float>(kf->px[vs.view]) / 1.0e6f;
            }
            s.viewRows.push_back(vr);
        }
    }
    r.logLines = s.logLines;
    r.presented = s.presented;
    s.presented = false;
    r.kind = s.kind;
    s.kind = 0;
    r.due = s.paceDue;
    r.lagMs = s.paceLagMs;
    r.shown = s.paceShown;
    r.bgfxFrame = s.bgfxFrame;
    r.roomMs = s.roomMs;
    r.held = s.roomHeld;
    s.paceDue = 255;
    s.paceLagMs = 0.0f;
    s.paceShown = 0;
    r.meshBuilds = s.meshBuilds;
    s.logLines = 0;
    s.meshBuilds = 0;
    if (csv)
        s.rows.push_back(r);
    s.history[s.historyHead] = r;
    s.historyHead = (s.historyHead + 1) % FrameTimingState::kHistory;
    if (s.historyCount < FrameTimingState::kHistory)
        ++s.historyCount;
    std::memset(s.mark, 0, sizeof(s.mark));
    drawCounterEndFrame();
    hostProfEndFrame(frameNo);
    static const long markStep = [] {
        const char* p = on(Ch::FrameMark) ? envParam("AOM_FRAME_MARK") : nullptr;
        return p ? std::strtol(p, nullptr, 10) : 0L;
    }();
    if (markStep > 0 && (frameNo + 1) % static_cast<uint32_t>(markStep) == 0) {
        std::fprintf(stderr, "[frame] %u\n", frameNo + 1);
        std::fflush(stderr);
    }
}

#else

inline void frameTimingMark(FramePhase) {}
inline void frameTimingEndFrame(uint32_t) {}
inline void frameTimingNotePresent() {}
inline void frameTimingNoteKind(uint32_t) {}
inline void frameTimingNotePace(float, uint32_t) {}
inline void frameTimingNoteDue(uint32_t) {}
inline void frameTimingNoteRoom(uint32_t, float, uint32_t) {}
inline int simulatedRefreshHz() {
    return 0;
}
inline bool simulatedVsyncOff() {
    return false;
}
inline void simulatedVblankWait() {}
inline int tickReplays() {
    return 0;
}
inline void takeDeferredShot() {}
inline bool tickReplayFrame(uint64_t) {
    return true;
}

#endif

}  // namespace aom::dbg
