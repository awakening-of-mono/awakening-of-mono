#pragma once
// host_prof.h -- AOM_HOST_PROF=<file>: main-thread time a frame in the host work that could run beside the game's
// thread (host debug tooling). One CSV row a frame, written at exit with AOM_FRAME_TIMING's CSV. Sections may nest
// (a kick inside the layered replay); each is timed on its own.

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>
#include <SDL.h>

namespace aom::dbg {

enum class HostSec : int {
    Spu2,      // spu2::advanceField: the mixer's field (inside the game tick, on the RPC the driver makes)
    Skin,      // ModelRenderer::applyWorldPalette: CPU skinning (inside the game tick)
    P1Interp,  // GsPath1Backend::kick: the chain's interpretation (or its kept record)
    P1Submit,  // GsPath1Backend::kick: its batches' conversion and submits
    Layered,   // GsMeshBackend::submitLayered: the frame's layered replay (contains the kicks)
    // GsMeshBackend::acquire at a model's first draw: Prefetch::take by the prefetch's state then (done, running on
    // a worker, still queued), and finishFromMemory / loadFromMemory (the build's bgfx buffers and textures).
    MeshTakeDone,
    MeshTakeRunning,
    MeshTakeQueued,
    MeshFinish,
    MeshKey,   // GsMeshBackend::prefetchModel: the snapshot's content key, and a parked build taken back (MESH_REUSE)
    LiveTex,   // ModelRenderer::refreshLive: an animated palette's re-decode
    ReflectQ,  // a mod water body's reflection: the frame's surfaces tested and queued mirrored (in the tick)
    Reflect,   // a mod water body's reflection: the mirrored draws' submits (inside Layered)
    ModPose,   // mod_colossus's pose window (hookPose): the rebuilt matrices, a rope's chain, foot IK, on_pose
    ModTick,   // kernel::platform::modsTick: every mod's on_tick and its observers, after the game's tick
    Caption,   // CaptionTextBackend::texture: a caption strip's font texture, its raster included (inside P1Submit)
    Count
};

struct HostProf {
    bool on = false;
    std::string path;
    uint64_t acc[static_cast<int>(HostSec::Count)] = {};
    uint32_t calls[static_cast<int>(HostSec::Count)] = {};
    struct Row {
        uint32_t frame;
        float ms[static_cast<int>(HostSec::Count)];
        uint32_t calls[static_cast<int>(HostSec::Count)];
    };
    std::vector<Row> rows;
};

inline void hostProfWrite();
inline void hostProfWriteAtExit() {
    hostProfWrite();
}

inline HostProf& hostProf() {
    static HostProf* const s_p = [] {
        auto* p = new HostProf;
        if (const char* v = std::getenv("AOM_HOST_PROF"); v && *v) {
            p->on = true;
            p->path = v;
            p->rows.reserve(1 << 15);
            std::atexit(&hostProfWriteAtExit);
        }
        return p;
    }();
    return *s_p;
}

struct HostProfScope {
    HostSec sec;
    uint64_t t0;
    explicit HostProfScope(HostSec s) : sec(s), t0(hostProf().on ? SDL_GetPerformanceCounter() : 0) {}
    ~HostProfScope() {
        if (t0 == 0)
            return;
        HostProf& p = hostProf();
        p.acc[static_cast<int>(sec)] += SDL_GetPerformanceCounter() - t0;
        ++p.calls[static_cast<int>(sec)];
    }
};

// Adds `ticks` (SDL performance counter) to section `s`, for a span not shaped as a scope.
inline void hostProfAdd(HostSec s, uint64_t ticks) {
    HostProf& p = hostProf();
    if (!p.on)
        return;
    p.acc[static_cast<int>(s)] += ticks;
    ++p.calls[static_cast<int>(s)];
}

inline void hostProfEndFrame(uint32_t frame) {
    HostProf& p = hostProf();
    if (!p.on)
        return;
    const double toMs = 1000.0 / static_cast<double>(SDL_GetPerformanceFrequency());
    HostProf::Row r{};
    r.frame = frame;
    for (int i = 0; i < static_cast<int>(HostSec::Count); ++i) {
        r.ms[i] = static_cast<float>(static_cast<double>(p.acc[i]) * toMs);
        r.calls[i] = p.calls[i];
        p.acc[i] = 0;
        p.calls[i] = 0;
    }
    p.rows.push_back(r);
}

inline void hostProfWrite() {
    HostProf& p = hostProf();
    if (!p.on || p.rows.empty())
        return;
    std::FILE* f = std::fopen(p.path.c_str(), "w");
    if (!f)
        return;
    static const char* const kNames[] = {"spu2",     "skin",        "p1_interp",   "p1_submit", "layered",  "take_done",
                                         "take_run", "take_queued", "mesh_finish", "mesh_key",  "live_tex", "reflectq",
                                         "reflect",  "modpose",     "modtick",     "caption"};
    static_assert(sizeof(kNames) / sizeof(kNames[0]) == static_cast<size_t>(HostSec::Count), "section names");
    std::fprintf(f, "frame");
    for (const char* n : kNames)
        std::fprintf(f, ",%s_ms", n);
    for (const char* n : kNames)
        std::fprintf(f, ",%s_n", n);
    std::fprintf(f, "\n");
    for (const HostProf::Row& r : p.rows) {
        std::fprintf(f, "%u", r.frame);
        for (float ms : r.ms)
            std::fprintf(f, ",%.4f", ms);
        for (uint32_t n : r.calls)
            std::fprintf(f, ",%u", n);
        std::fprintf(f, "\n");
    }
    std::fclose(f);
}

}  // namespace aom::dbg
