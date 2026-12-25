#pragma once
#if AOM_DEBUG_TOOLS  // whole file: host debug tools (CMake AOM_DEBUG_TOOLS)
// fur_layers' screenshot rig. AOM_FUR_PROBE=<prefix>@<f>[|<ex>:<ey>:<ez>:<tx>:<ty>:<tz>]...: with AOM_FREE_CAM on, the
// free camera looks at the first colossus before host frame f, where the game pauses; then for each pose it stands at
// the fur's box centre + e and looks at the centre + t (world axes), and fur_layers 0 (the picture settles), 0, 8, 16
// and 0 again draw kSpan frames each: <prefix>_p<pose>_v<n>.png and the median GPU time.
#include <SDL.h>
#include <bgfx/bgfx.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "eye_glow_probe.h"
#include "../camera/free_cam.h"
#include "../../manager/geometry/fur_layers_backend.h"

namespace aom::dbg::fur_probe {

inline void look(const float* from, const float* to) {
    ::aom::FreeCam& fc = ::aom::freeCam();
    fc.x = from[0];
    fc.y = from[1];
    fc.z = from[2];
    const float dx = to[0] - from[0], dy = to[1] - from[1], dz = to[2] - from[2];
    fc.yaw = std::atan2(dx, dz);
    fc.pitch = std::atan2(dy, std::sqrt(dx * dx + dz * dz));
    fc.inited = true;
}

// AOM_FUR_CLIP=<prefix>@<f>|<frames>|<ex>:<ey>:<ez>:<tx>:<ty>:<tz>|<dx>:<dy>:<dz>|<walk>: every host frame from f on as
// <prefix>_c<frame>.png, with fur_layers as set. walk 0: the game pauses at f - 40 and the camera moves by d a frame
// from the fur's box centre + e. walk 1: the game runs and the camera keeps to the colossus's own position + e, which
// does not depend on fur_layers, so two runs show the same moments.
inline bool clipTick(std::uint64_t frameNo) {
    static constexpr long kLead = 40;
    static char prefix[400] = {};
    static float e[3], t[3], d[3], c[3];
    static long at = -2, count = 0;
    static int walk = 0, layers = 0;
    if (at == -2) {
        at = -1;
        const char* v = std::getenv("AOM_FUR_CLIP");
        const char* a = v ? std::strrchr(v, '@') : nullptr;
        if (a && a - v < static_cast<long>(sizeof(prefix)) &&
            std::sscanf(a + 1, "%ld|%ld|%f:%f:%f:%f:%f:%f|%f:%f:%f|%d", &at, &count, &e[0], &e[1], &e[2], &t[0], &t[1],
                        &t[2], &d[0], &d[1], &d[2], &walk) == 12)
            std::memcpy(prefix, v, static_cast<size_t>(a - v));
        else
            at = -1;
        layers = ::kernel::platform::furLayers();
    }
    if (at < 0)
        return false;
    const long f = static_cast<long>(frameNo) - at;
    if (f < -100)
        return true;
    namespace pc = ::aom::dbg::player_cheats;
    float b[3] = {};
    const bool found =
        pc::position(pc::groupObj(cell::gamecore::gcGlobalVar + offsetof(::gamecore::GcGlobalVar, bossGroup)), b);
    ::gamecore::cutsceneDirector().showShotGizmo = false;
    if (walk == 0) {
        ::manager::FurSeen& seen = ::manager::furSeen();
        if (f < -kLead) {  // the box is only measured with the setting on
            ::kernel::platform::furLayers() = 8;
            const float from[3] = {b[0], b[1] + 15.0f, b[2] + 55.0f}, to[3] = {b[0], b[1] + 10.0f, b[2]};
            look(from, to);
            return true;
        }
        if (f == -kLead)
            for (int k = 0; k < 3; ++k)
                c[k] = 0.5f * (seen.lo[k] + seen.hi[k]);
        ::kernel::platform::furLayers() = layers;
        eyeglow_probe::holdWorld(f < count);
    } else {
        for (int k = 0; k < 3; ++k)
            c[k] = b[k];
    }
    float from[3], to[3];
    const float moved = walk == 0 ? static_cast<float>(std::clamp(f, -kLead / 4, count)) : 0.0f;
    for (int k = 0; k < 3; ++k) {
        from[k] = c[k] + e[k] + d[k] * moved;
        to[k] = c[k] + t[k] + d[k] * moved;
    }
    look(from, to);
    if (f < 0 || f >= count)
        return true;
    SDL_Log("[fur-clip] frame %ld clock %lld colossus %d (%.4f %.4f %.4f)", f,
            static_cast<long long>(::kernel::iosGetTCount()), found ? 1 : 0, b[0], b[1], b[2]);
    char path[600];
    std::snprintf(path, sizeof(path), "%s_c%04ld.png", prefix, f);
    requestFrameShot(path);
    return true;
}

inline void tick(std::uint64_t frameNo) {
    if (clipTick(frameNo))
        return;
    static constexpr int kSpan = 60, kSettle = 20, kShot = 56, kLayers[] = {0, 0, 8, 16, 0}, kVariants = 5;
    struct Pose {
        float e[3], t[3];
    };
    static Pose poses[16];
    static int nPoses = 0;
    static long at = -2;
    static char prefix[400] = {};
    if (at == -2) {
        at = -1;
        const char* e = std::getenv("AOM_FUR_PROBE");
        const char* a = e ? std::strrchr(e, '@') : nullptr;
        if (a && a - e < static_cast<long>(sizeof(prefix))) {
            std::memcpy(prefix, e, static_cast<size_t>(a - e));
            at = std::atol(a + 1);
            for (const char* p = std::strchr(a, '|'); p && nPoses < 16; p = std::strchr(p + 1, '|')) {
                Pose q{};
                if (std::sscanf(p + 1, "%f:%f:%f:%f:%f:%f", &q.e[0], &q.e[1], &q.e[2], &q.t[0], &q.t[1], &q.t[2]) == 6)
                    poses[nPoses++] = q;
            }
            bgfx::setDebug(BGFX_DEBUG_PROFILER);
        }
    }
    const long f = static_cast<long>(frameNo) - at;
    if (at < 0 || f < -100)
        return;
    if (f < 0) {
        namespace pc = ::aom::dbg::player_cheats;
        float b[3];
        if (pc::position(pc::groupObj(cell::gamecore::gcGlobalVar + offsetof(::gamecore::GcGlobalVar, bossGroup)), b)) {
            const float from[3] = {b[0], b[1] + 15.0f, b[2] + 55.0f}, to[3] = {b[0], b[1] + 10.0f, b[2]};
            look(from, to);
            if (f == -50)
                SDL_Log("[fur-probe] colossus at (%.2f %.2f %.2f)", b[0], b[1], b[2]);
        }
        if (f == -20)
            ::kernel::platform::furLayers() = 8;
        return;
    }
    static float c[3], gpu[kSpan];
    static int n = 0;
    ::manager::FurSeen& seen = ::manager::furSeen();
    if (f == 0) {
        for (int k = 0; k < 3; ++k)
            c[k] = 0.5f * (seen.lo[k] + seen.hi[k]);
        SDL_Log("[fur-probe] fur box (%.2f %.2f %.2f)..(%.2f %.2f %.2f)", seen.lo[0], seen.lo[1], seen.lo[2],
                seen.hi[0], seen.hi[1], seen.hi[2]);
    }
    const long pose = f / (kSpan * kVariants);
    eyeglow_probe::holdWorld(pose < nPoses);
    if (pose >= nPoses)
        return;
    const int variant = static_cast<int>(f / kSpan % kVariants), local = static_cast<int>(f % kSpan);
    ::kernel::platform::furLayers() = kLayers[variant];
    ::gamecore::cutsceneDirector().showShotGizmo = false;
    float from[3], to[3];
    for (int k = 0; k < 3; ++k) {
        from[k] = c[k] + poses[pose].e[k];
        to[k] = c[k] + poses[pose].t[k];
    }
    look(from, to);
    if (local == 0) {
        n = 0;
        seen.sheets = 0;
    }
    if (const bgfx::Stats* st = bgfx::getStats(); local >= kSettle && st && st->gpuTimerFreq)
        gpu[n++] = static_cast<float>(static_cast<double>(st->gpuTimeEnd - st->gpuTimeBegin) * 1000.0 /
                                      static_cast<double>(st->gpuTimerFreq));
    if (local == kShot) {
        char path[600];
        std::snprintf(path, sizeof(path), "%s_p%ld_v%d.png", prefix, pose, variant);
        requestFrameShot(path);
    }
    if (local == kSpan - 1 && n > 0) {
        std::sort(gpu, gpu + n);
        SDL_Log("[fur-probe] pose %ld v%d layers %d: frame GPU median %.3f ms, least %.3f (of %d), fur sheets %.1f a "
                "frame",
                pose, variant, kLayers[variant], gpu[n / 2], gpu[0], n, static_cast<double>(seen.sheets) / kSpan);
    }
}

}  // namespace aom::dbg::fur_probe

#endif  // AOM_DEBUG_TOOLS
