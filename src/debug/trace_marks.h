#pragma once
#include <cstdio>

#if AOM_DEBUG_TOOLS

inline void aom_igsMark(const char* what) {
    static const bool on = AOM_DBG_ON(TraceReloadtask);
    if (!on)
        return;
    std::fprintf(stderr, "[rt-trace] spawn %s\n", what);
    std::fflush(stderr);
}
// AOM-TRACE-END
// ---------------------------------------------------------------------------------------------

inline bool aom_gfTraceOn() {
    static const bool on = AOM_DBG_ON(TraceGameflow);
    return on;
}
inline void aom_gfMark(int n, const char* what) {
    if (!aom_gfTraceOn())
        return;
    std::fprintf(stderr, "[gf-trace] %03d %s\n", n, what);
    std::fflush(stderr);
}
// Every wait loop here yields through scrRun, so the host frame loop keeps running and the process
// still exits cleanly at --exit-frames: a parked wait is indistinguishable from progress unless the
// iteration count is printed.  First pass plus every 256th, so a 2000-frame run costs <= 8 lines.
inline void aom_gfSpin(int n, const char* what) {
    if (!aom_gfTraceOn())
        return;
    static unsigned long iter[128] = {0};
    const unsigned long i = (n >= 0 && n < 128) ? iter[n]++ : 0ul;
    if (i == 0ul || (i & 0xFFul) == 0ul) {
        std::fprintf(stderr, "[gf-trace] %03d spin=%lu %s\n", n, i, what);
        std::fflush(stderr);
    }
}
// AOM-TRACE-END
// ---------------------------------------------------------------------------------------------

inline bool aom_srdTraceOn() {
    static const bool on = AOM_DBG_ON(TraceScrrun);
    return on;
}
inline unsigned long aom_srdCount(int n) {
    static unsigned long iter[128] = {0};
    return (n >= 0 && n < 128) ? iter[n]++ : 0ul;
}
inline bool aom_srdShow(unsigned long i) {
    static const bool all = AOM_DBG_ON(TraceScrrunAll);
    if (all)
        return true;
    return (i < 64ul) || (i < 0x10000ul && (i & 0xFFul) == 0ul) || ((i & (i - 1ul)) == 0ul);
}
inline void aom_srdLog(int n, const char* what) {
    if (!aom_srdTraceOn())
        return;
    const unsigned long i = aom_srdCount(n);
    if (!aom_srdShow(i))
        return;
    std::fprintf(stderr, "[sr-trace] %03d n=%lu %s\n", n, i, what);
    std::fflush(stderr);
}
// Value form: the class byte, a loop flag or a pointer the next statement is about to deref.
inline void aom_srdLogV(int n, const char* what, unsigned long v) {
    if (!aom_srdTraceOn())
        return;
    const unsigned long i = aom_srdCount(n);
    if (!aom_srdShow(i))
        return;
    std::fprintf(stderr, "[sr-trace] %03d n=%lu %s =0x%08lx\n", n, i, what, v);
    std::fflush(stderr);
}
// AOM-TRACE-END
// ---------------------------------------------------------------------------------------------

inline bool aom_srcTraceOn() {
    static const bool on = AOM_DBG_ON(TraceScrrun);
    return on;
}
inline void aom_srcLog(int n, const char* what, unsigned long v) {
    if (!aom_srcTraceOn())
        return;
    static unsigned long iter[8] = {0};
    const unsigned long i = (n >= 0 && n < 8) ? iter[n]++ : 0ul;
    static const bool aom_srAll = AOM_DBG_ON(TraceScrrunAll);
    if (!aom_srAll && !((i < 64ul) || (i < 0x10000ul && (i & 0xFFul) == 0ul) || ((i & (i - 1ul)) == 0ul)))
        return;
    std::fprintf(stderr, "[sr-trace] %03d n=%lu %s =0x%08lx\n", n, i, what, v);
    std::fflush(stderr);
}
// AOM-TRACE-END
// ---------------------------------------------------------------------------------------------

inline bool aom_rtTraceOn() {
    static const bool on = AOM_DBG_ON(TraceReloadtask);
    return on;
}
inline unsigned long aom_rtCount(int n) {
    static unsigned long iter[64] = {0};
    return (n >= 0 && n < 64) ? iter[n]++ : 0ul;
}
inline void aom_rtLog(int n, const char* what) {
    if (!aom_rtTraceOn())
        return;
    const unsigned long i = aom_rtCount(n);
    if (i == 0ul || (i & 0xFFul) == 0ul) {
        std::fprintf(stderr, "[rt-trace] %03d n=%lu %s\n", n, i, what);
        std::fflush(stderr);
    }
}
// Loop head: the three cells that pick the branch, so the run says WHICH arm was taken.
inline void aom_rtLogV(int n, const char* what, long a, long b, long c) {
    if (!aom_rtTraceOn())
        return;
    const unsigned long i = aom_rtCount(n);
    if (i == 0ul || (i & 0xFFul) == 0ul) {
        std::fprintf(stderr, "[rt-trace] %03d n=%lu %s req=%ld cur=%ld param=%ld\n", n, i, what, a, b, c);
        std::fflush(stderr);
    }
}
// AOM-TRACE-END
// ---------------------------------------------------------------------------------------------

#else  // !AOM_DEBUG_TOOLS

inline void aom_igsMark(const char*) {}
inline bool aom_gfTraceOn() {
    return false;
}
inline void aom_gfMark(int, const char*) {}
inline void aom_gfSpin(int, const char*) {}
inline bool aom_srdTraceOn() {
    return false;
}
inline unsigned long aom_srdCount(int) {
    return 0ul;
}
inline bool aom_srdShow(unsigned long) {
    return false;
}
inline void aom_srdLog(int, const char*) {}
inline void aom_srdLogV(int, const char*, unsigned long) {}
inline bool aom_srcTraceOn() {
    return false;
}
inline void aom_srcLog(int, const char*, unsigned long) {}
inline bool aom_rtTraceOn() {
    return false;
}
inline unsigned long aom_rtCount(int) {
    return 0ul;
}
inline void aom_rtLog(int, const char*) {}
inline void aom_rtLogV(int, const char*, long, long, long) {}

#endif  // AOM_DEBUG_TOOLS
