#pragma once
#include <cstdint>
#include <cstdio>
#include "../link/data_cells.h"
#include "../gamecore/boot/gc_global_var_struct.h"
namespace aom::dbg {

#if AOM_DEBUG_TOOLS

struct FadeTraceCut {
    float f21 = 0.0f, f22 = 0.0f;
    int32_t seg = -1;
    unsigned long long frame = 0;
};
inline FadeTraceCut& fadeTraceCutState() {
    static FadeTraceCut s;
    return s;
}
inline unsigned long long& fadeTraceFrameNo() {
    static unsigned long long n = 0;
    return n;
}

inline float fadeTraceRd(std::uint32_t a) {
    return *reinterpret_cast<const float*>(static_cast<std::uintptr_t>(a));
}

// The orient task, once per pass, after its clock advance.
inline void fadeTraceCut(float f21, float f22, int32_t seg) {
    auto& c = fadeTraceCutState();
    c.f21 = f21;
    c.f22 = f22;
    c.seg = seg;
    c.frame = fadeTraceFrameNo();
}

// A cut callback about to run (trig = its f12, the node's first float).
inline void fadeTraceFire(std::uint32_t cbPC, float trig, const char* site) {
    if (!AOM_DBG_ON(DiagFade))
        return;
    const auto& c = fadeTraceCutState();
    std::fprintf(stderr,
                 "[fade-trace] FIRE f=%llu site=%s cb=0x%08x trig=%.3f seg=%d cutT=%.3fs cutLen=%.3fs "
                 "left=%.3fs clock=%.3f\n",
                 fadeTraceFrameNo(), site, cbPC, trig, c.seg, c.f21 / 30.0f, c.f22 / 30.0f, (c.f22 - c.f21) / 30.0f,
                 gcGlobal()->systemTime);
}

// Once per render frame.
inline void fadeTraceFrame() {
    ++fadeTraceFrameNo();
    if (!AOM_DBG_ON(DiagFade))
        return;
    const std::uint32_t state = *reinterpret_cast<const std::uint32_t*>(static_cast<std::uintptr_t>(cell::gamecore::fadeState));
    const float dur = fadeTraceRd(cell::gamecore::fadeDuration);
    const float st = fadeTraceRd(cell::gamecore::screenFadeParam), en = fadeTraceRd(cell::gamecore::screenFadeEndTime);
    const float sv = fadeTraceRd(cell::gamecore::screenFadeStartValue), tv = fadeTraceRd(cell::gamecore::screenFadeTargetValue);
    const float cur = fadeTraceRd(cell::gamecore::screenFadeValue);
    const float clock = gcGlobal()->systemTime;
    static std::uint32_t lastState = 0xFFFFFFFFu;
    static float lastSt = -1.0f, lastCur = -1.0f;
    const bool changed = state != lastState || st != lastSt;
    const bool moving = cur != lastCur;
    if (changed || moving) {
        const auto& c = fadeTraceCutState();
        std::fprintf(stderr,
                     "[fade-trace] %s f=%llu clock=%.3f state=%u dur=%.3f fp{start=%.3f end=%.3f %.3f->%.3f "
                     "cur=%.3f} seg=%d cutT=%.3fs cutLen=%.3fs\n",
                     changed ? "SET " : "TICK", fadeTraceFrameNo(), clock, state, dur, st, en, sv, tv, cur, c.seg,
                     c.f21 / 30.0f, c.f22 / 30.0f);
    }
    lastState = state;
    lastSt = st;
    lastCur = cur;
}

#else

inline void fadeTraceCut(float, float, int32_t) {}
inline void fadeTraceFire(std::uint32_t, float, const char*) {}
inline void fadeTraceFrame() {}

#endif  // AOM_DEBUG_TOOLS

}  // namespace aom::dbg
