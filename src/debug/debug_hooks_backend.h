#pragma once

#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include "../kernel/memory/ps2_memory.h"

#ifndef AOM_DEBUG_TOOLS
#define AOM_DEBUG_TOOLS 0
#endif

#if AOM_DEBUG_TOOLS
#include <SDL.h>
#include "log_channels.h"
#include "clip_probe.h"
#include "draw_counter.h"
#include "host_prof.h"
#endif

// Log probes. AOM_DBG_ON(Id) tests a channel of log_channels.h. AOM_DBG_LOG prints like SDL_Log
// ("INFO: " prefix), AOM_DBG_ERR like fprintf(stderr), AOM_DBG_OUT like printf. Off, a probe is
// ((void)0) and its arguments are not evaluated.
#if AOM_DEBUG_TOOLS
#define AOM_DBG_ON(ch) (::aom::dbg::on(::aom::dbg::Ch::ch))
#define AOM_DBG_PARAM(name) (::aom::dbg::envParam(name))
#define AOM_DBG_LOG(...) SDL_Log(__VA_ARGS__)
#define AOM_DBG_ERR(...) std::fprintf(stderr, __VA_ARGS__)
#define AOM_DBG_OUT(...) std::printf(__VA_ARGS__)
#else
#define AOM_DBG_ON(ch) (false)
#define AOM_DBG_PARAM(name) (static_cast<const char*>(nullptr))
#define AOM_DBG_LOG(...) ((void)0)
#define AOM_DBG_ERR(...) ((void)0)
#define AOM_DBG_OUT(...) ((void)0)
#endif

// Render Stats per-view draw counts: placed beside a bgfx::submit, with that draw's view, its
// bgfx state (for the primitive type) and its index count, or vertex count when unindexed.
#if AOM_DEBUG_TOOLS
#define AOM_DBG_DRAW(view, state, elems)                                                                               \
    (::aom::dbg::noteDraw(static_cast<unsigned>(view), static_cast<unsigned long long>(state),                         \
                          static_cast<unsigned>(elems), __FILE__))
#else
#define AOM_DBG_DRAW(view, state, elems) ((void)0)
#endif

// AOM_HOST_PROF: the enclosing scope's main-thread time, in section `sec` of host_prof.h.
#if AOM_DEBUG_TOOLS
#define AOM_HOST_PROF_CAT2(a, b) a##b
#define AOM_HOST_PROF_CAT(a, b) AOM_HOST_PROF_CAT2(a, b)
#define AOM_HOST_PROF(sec)                                                                                             \
    const ::aom::dbg::HostProfScope AOM_HOST_PROF_CAT(aomHostProf, __LINE__)(::aom::dbg::HostSec::sec)
#else
#define AOM_HOST_PROF(sec) ((void)0)
#endif

// The free-fly camera's seam: after the frame's camera context is composed, a host hook may
// recompose it from another pose (frame_hooks.h installs it).
#if AOM_DEBUG_TOOLS
namespace aom::dbg {
using CameraContextHook = void (*)(unsigned char* ctx, unsigned char* camObj);
inline CameraContextHook& cameraContextHook() {
    static CameraContextHook h = nullptr;
    return h;
}
// st_camfinalizer's copy of the context eye into the camera globals (0x4022C830), which the stage
// streaming and area queries read: the hook may put the game camera's pose back there.
using CameraFinalizeHook = void (*)(unsigned char* camGlobals, int flag);
inline CameraFinalizeHook& cameraFinalizeHook() {
    static CameraFinalizeHook h = nullptr;
    return h;
}
}  // namespace aom::dbg
#define AOM_DBG_CAMERA_CONTEXT(ctx, camObj)                                                                            \
    (::aom::dbg::cameraContextHook() ? ::aom::dbg::cameraContextHook()((ctx), (camObj)) : (void)0)
#define AOM_DBG_CAMERA_FINALIZE(camGlobals, flag)                                                                      \
    (::aom::dbg::cameraFinalizeHook() ? ::aom::dbg::cameraFinalizeHook()((camGlobals), (flag)) : (void)0)
#else
#define AOM_DBG_CAMERA_CONTEXT(ctx, camObj) ((void)0)
#define AOM_DBG_CAMERA_FINALIZE(camGlobals, flag) ((void)0)
#endif

// After the macros: the director's own probes use them.
#if AOM_DEBUG_TOOLS
#include "cutscene/cutscene_director.h"
#include "ui/game_transport.h"
#endif

namespace aom::dbg {

inline long long scaleHostTickQuantum(long long quantum, unsigned long long perfFreq) {
#if AOM_DEBUG_TOOLS
    const float realSec =
        (perfFreq != 0) ? static_cast<float>(static_cast<double>(quantum) / static_cast<double>(perfFreq)) : 0.0f;
    const double k = ::gamecore::cutsceneClockScale(realSec) * gameTransportTimeScale();
    if (k == 1.0)
        return quantum;
    return static_cast<long long>(static_cast<double>(quantum) * k);
#else
    (void)perfFreq;
    return quantum;
#endif
}

// The same transport on the VBlank count (KERNEL 0x400354A8): the fields to add to one host frame's
// `raised` VBlanks so getVIntrDiffTime moves at the rate scaleHostTickQuantum gives the tick clock.
// Only the count moves; no extra VBlank interrupt is raised.
inline long long hostVBlankTransportFields(long long raised) {
#if AOM_DEBUG_TOOLS
    ::gamecore::CutsceneDirectorState& d = ::gamecore::cutsceneDirector();
    ::gamecore::cutsceneEnvSeedOnce(d);
    double k = !d.active ? 1.0 : ((d.paused && d.stepFrames <= 0) ? 0.0 : static_cast<double>(d.speed));
    if (!(k >= 0.0))
        k = 0.0;
    k *= gameTransportTimeScale();
    static double s_carry = 0.0;
    s_carry += (k - 1.0) * static_cast<double>(raised);
    const long long n = static_cast<long long>(s_carry);
    s_carry -= static_cast<double>(n);
    return n;
#else
    (void)raised;
    return 0;
#endif
}

inline void cutsceneTurboEndAtOp2() {
#if AOM_DEBUG_TOOLS
    ::gamecore::cutsceneEndEnvTurbo("demo_op2");
#endif
}

// A game loaded from the card never reaches demo_op2: without this its whole game clock stays at the turbo.
inline void cutsceneTurboEndAtLoad() {
#if AOM_DEBUG_TOOLS
    ::gamecore::cutsceneEndEnvTurbo("card load");
#endif
}

// AOM_DIAG_STATE_HASH: one `[state-hash]` line per frame, a hash of each ps2mem region, to compare platforms.
// AOM_DIAG_STATE_DUMP=<frame> + AOM_DIAG_STATE_DUMP_DIR=<dir>:
// that frame's regions as raw <dir>/state_<frame>_<region>.bin.
inline void stateHashFrame(unsigned long long frame) {
#if AOM_DEBUG_TOOLS
    static const bool s_hash = std::getenv("AOM_DIAG_STATE_HASH") != nullptr;
    static const char* const s_dumpAt = std::getenv("AOM_DIAG_STATE_DUMP");
    if (!s_hash && !s_dumpAt)
        return;
    struct Region {
        const char* name;
        std::uintptr_t base;
        std::size_t size;
    };
    static const Region kRegions[] = {
        {"lo", 0x00010000u, 0x000F0000u},
#if defined(__ANDROID__) || defined(AOM_PS2MEM_MOVABLE_TEST)
        {"ee", 0x00100000u, ::kernel::ps2mem::LOW_RAM_END - 0x00100000u},
        {"hw", ::kernel::ps2mem::INFO_AREA_BASE,
         ::kernel::ps2mem::MAIN_RAM_CAPPED_END - ::kernel::ps2mem::INFO_AREA_BASE},
#else
        {"ee", 0x00100000u, 0x01F00000u},
        {"hw", 0x02000000u, 0x02000000u},
#endif
        {"glob", 0x40000000u, 0x00400000u},
        {"spr", ::kernel::ps2mem::SPR_HOST_BASE, ::kernel::ps2mem::SPR_SIZE},
        {"low", ::kernel::ps2mem::LOWRAM_SHADOW_BASE, ::kernel::ps2mem::LOWRAM_SHADOW_SIZE},
        {"heap", ::kernel::ps2mem::ARENA_BASE, ::kernel::ps2mem::ARENA_SIZE},
        {"mres", ::kernel::ps2mem::MODEL_RES_BASE, ::kernel::ps2mem::MODEL_RES_SIZE},
    };
    if (s_hash) {
        char line[512];
        int n = std::snprintf(line, sizeof(line), "[state-hash] f=%llu", frame);
        for (const Region& r : kRegions) {
            const std::uint64_t* w = reinterpret_cast<const std::uint64_t*>(r.base);
            std::uint64_t h[4] = {0xCBF29CE484222325ull, 0x84222325CBF29CE4ull, 0x9E3779B97F4A7C15ull,
                                  0xC2B2AE3D27D4EB4Full};
            for (std::size_t i = 0, words = r.size / 8; i < words; i += 4)
                for (int k = 0; k < 4; ++k)
                    h[k] = (h[k] ^ w[i + k]) * 0x100000001B3ull;
            const std::uint64_t d = ((h[0] * 31 + h[1]) * 31 + h[2]) * 31 + h[3];
            n += std::snprintf(line + n, sizeof(line) - n, " %s=%016llx", r.name, static_cast<unsigned long long>(d));
        }
        std::fprintf(stderr, "%s\n", line);
    }
    if (s_dumpAt && std::strtoull(s_dumpAt, nullptr, 10) == frame) {
        const char* dir = std::getenv("AOM_DIAG_STATE_DUMP_DIR");
        for (const Region& r : kRegions) {
            char path[1024];
            std::snprintf(path, sizeof(path), "%s/state_%llu_%s.bin", dir ? dir : ".", frame, r.name);
            if (std::FILE* f = std::fopen(path, "wb")) {
                std::fwrite(reinterpret_cast<const void*>(r.base), 1, r.size, f);
                std::fclose(f);
            } else {
                std::fprintf(stderr, "[state-hash] cannot write %s\n", path);
            }
        }
    }
#else
    (void)frame;
#endif
}

}  // namespace aom::dbg

namespace manager {

// Backend of the game's own debug prints (the binary's TTY printf): stdout.
inline void debugLog(const char* fmt, ...) {
#if AOM_DEBUG_TOOLS
    va_list args;
    va_start(args, fmt);
    char buf[256];
    std::vsnprintf(buf, sizeof(buf), fmt, args);
    va_end(args);
    std::printf("%s\n", buf);
#else
    (void)fmt;
#endif
}

}  // namespace manager

// The AOM_TRACE_* progress markers (one-line calls in ported bodies).
#include "trace_marks.h"
#include "fade_trace.h"
#include "opflow_watchdog.h"
#include "cutscene/orient_seek.h"
#include "cutscene/lws_probe_decls.h"
#include "cutscene/shot_future.h"
