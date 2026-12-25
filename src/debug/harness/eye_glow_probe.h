#pragma once
#if AOM_DEBUG_TOOLS  // whole file: host debug tools (CMake AOM_DEBUG_TOOLS)
// Eye glow variants: the screenshot rig.
//   AOM_EYE_GLOW_LOG=<every>   log the drawn eye's colour, centre and normal every <every> host frames
//   AOM_EYE_CAM=<f>:<dist>:<up>:<side>[:<turn>[:<hold>]][,...]   from host frame f, with AOM_FREE_CAM on, the free camera looks at
//                              the eye from <dist> out along its (horizontal) normal, <up> above, <side> right,
//                              then turns <turn> degrees (the eye off the screen centre)
//   AOM_EYE_PLAYER=<f>:<dist>[:<lift>[:1]]   at host frame f the player, made invincible, is put <dist> out along
//                              the eye's normal, <lift> above where it stands (with :1, above the eye), so the
//                              colossus can see it; the log then gives the player's position every <every> frames
//   AOM_EYE_GLOW_SHOTS=<prefix>@<f>[,<f>...]   at host frame f the game pauses and every variant 0..5 draws 24
//                              frames: the 20th is <prefix>_f<f>_v<n>.png, and the GPU time of frames 8..23 is logged
//   AOM_EYE_GLOW_AT=<f>:<values>[|<f>:<values>...]   at host frame f, eyeglow_values::apply(<values>): the
//                              "Copy values" keys, freeze=0/1 and eyes=auto|dark|lit|attack
#include <SDL.h>
#include <bgfx/bgfx.h>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "../camera/free_cam.h"
#include "../ui/game_transport.h"
#include "../frame_timing.h"
#include "../../gamecore/boss/boss_chara_work_struct.h"
#include "../player_cheats_backend.h"
#include "../cutscene/cutscene_director.h"
#include "../../manager/geometry/eye_glow_backend.h"
#include "eye_glow_values.h"

namespace gamecore {
void PauseGame(int bits);                         // boot/game_pause.h
void ReleaseGame(int bits);                       // boot/game_pause.h
inline int getPlayerColCont2(std::uint32_t obj);  // player/get_player_col_cont2.h
inline std::int32_t ColCont2_IsColStatus(int32_t colCont2Ptr, uint64_t mask,
                                         uint64_t expected);  // collision/col_cont.h
inline intptr_t SCRGetBossWork(const char* obj);              // boss/boss_parts_damage.h
}
namespace manager {
struct GeometryPointer;
inline int32_t SendCharaAttackMsg(float attackParam, int32_t attackObj, int32_t targetObj, GeometryPointer* param4,
                                  int32_t param5);  // character/chara_ctrl_messages.h
}

namespace aom::dbg::eyeglow_probe {

// The shots redraw every variant with the world held, so they hold it with the game's own PauseGame and keep the
// scheduler drawing, rather than the game freeze. 0x80000000: the game's callers pass 1 and its readers test the
// whole word. Re-asserted every pass: two game sites store the whole word (0x4011759C, 0x401178E0).
inline void holdWorld(bool hold) {
    constexpr std::uint32_t kBit = 0x80000000u;
    const bool held = (static_cast<std::uint32_t>(gcGlobal()->pauseGame) & kBit) != 0u;
    if (hold && !held)
        ::gamecore::PauseGame(static_cast<int>(kBit));
    else if (!hold && held)
        ::gamecore::ReleaseGame(static_cast<int>(kBit));
}

constexpr int kVariants = 6, kSpan = 24, kShotAt = 20, kMeasureFrom = 8;

struct Cam {
    long f;
    float dist, up, side, turn;
    int hold;  // 1: placed once, then held while the colossus turns
};

// The eye work's rig, for any colossus (a story one or a mod's), the same events at the same host frames:
//   AOM_EYE_WORK_LOG=<every>   each boss's eye work (current mode as its offset from the first, seconds in it, the
//                              first scale quad), the sight result and whether the player stands on a BOSS surface,
//                              every <every> frames and on each change of mode, with the game's anime clock and the
//                              host frames so far in which it did not move
//   AOM_EYE_WORK_HIT=<f>[,...] at host frame f the player sends that boss a direct attack letter with no hit surface
//                              (SendCharaAttackMsg): its character control step turns the damage class to struck
//                              (type 3, what SCRConditionAttacked tests) and no weak point takes damage. A write of
//                              the damage class from here is cleared by that step's DecreaseDamageLockTime first
//   AOM_EYE_WORK_PUT=<f>:<dx>:<dy>:<dz>[,...]   at host frame f the player (made invincible) is put at the first
//                              boss with an eye work's root plus (dx, dy, dz)
//   AOM_EYE_WORK_KILL=<f>      at frame f that boss's life is 0
inline void eyeWorkTick(int f) {
    using ::kernel::ps2mem::ps2ptr;
    namespace pc = ::aom::dbg::player_cheats;
    struct Put {
        int f;
        float d[3];
    };
    static bool parsed = false;
    static int every = 0, kill = -1;
    static Put puts[16];
    static int hits[16];
    static int nPuts = 0, nHits = 0;
    if (!parsed) {
        parsed = true;
        if (const char* e = std::getenv("AOM_EYE_WORK_LOG"))
            every = std::atoi(e);
        if (const char* e = std::getenv("AOM_EYE_WORK_KILL"))
            kill = std::atoi(e);
        for (const char* p = std::getenv("AOM_EYE_WORK_PUT"); p && *p && nPuts < 16;) {
            Put u{0, {0.0f, 0.0f, 0.0f}};
            if (std::sscanf(p, "%d:%f:%f:%f", &u.f, &u.d[0], &u.d[1], &u.d[2]) == 4)
                puts[nPuts++] = u;
            p = std::strchr(p, ',');
            p = p ? p + 1 : nullptr;
        }
        for (const char* p = std::getenv("AOM_EYE_WORK_HIT"); p && *p && nHits < 16;) {
            hits[nHits++] = std::atoi(p);
            p = std::strchr(p, ',');
            p = p ? p + 1 : nullptr;
        }
    }
    if (every <= 0 && nPuts == 0 && nHits == 0 && kill < 0)
        return;
    static float lastClock = -1.0f;
    static int stillFrames = 0;
    const float clock = gcGlobal()->animeTime;
    if (clock == lastClock)
        ++stillFrames;
    lastClock = clock;
    auto& mgr = ::kernel::getIsysManager();
    const auto it = mgr.groupKeyMap.find(static_cast<std::int32_t>(
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->bossGroup))));
    if (it == mgr.groupKeyMap.end())
        return;
    static std::uint32_t lastCur[8] = {}, firstCur[8] = {};
    std::uint32_t target = 0;
    int n = 0;
    for (std::uint16_t i = mgr.groups[it->second].firstLink; i != 0 && i < ::kernel::ISYS_MAX_NODES && n < 8;
         i = mgr.nodes[i].nextLink, ++n) {
        const std::uint32_t obj = static_cast<std::uint32_t>(mgr.nodes[i].objDataPtr);
        if (obj == 0 || mgr.nodes[i].deleteFlag != 0 || ::gamecore::CheckSCRCharaAIWorkPtr(ps2ptr<void>(obj)) == 0)
            continue;
        ::gamecore::SCRDataCtrlWork* const w = ::gamecore::getSCRDataCtrlWork(ps2ptr<void>(obj));
        const std::uint32_t cur = w->eyeMode.addr;
        if (cur == 0)
            continue;
        if (target == 0)
            target = obj;
        if (firstCur[n] == 0)
            firstCur[n] = cur;
        const bool changed = cur != lastCur[n];
        if (every > 0 && (changed || f % every == 0)) {
            const std::uint32_t player = pc::groupObj(pc::kPlayerGroup);
            const int cc = player != 0 ? ::gamecore::getPlayerColCont2(player) : 0;
            const int onBoss = cc != 0 ? (::gamecore::ColCont2_IsColStatus(cc, 1, 1) != 0 ? 1 : 0) : -1;
            const float* q = w->eyeColorScale;
            SDL_Log("[eye-work] f=%d boss %d obj 0x%08x mode +0x%x%s t=%.3f scale (%.3f %.3f %.3f %.3f) sight %d "
                    "on-boss %d clock %.4f dt %.4f still %d",
                    f, n, obj, cur - firstCur[n], changed ? " NEW" : "", w->eyeModeLapsedTime, q[0], q[1], q[2], q[3],
                    w->playerInSight != 0 ? 1 : 0, onBoss, clock, gcGlobal()->animeDelta, stillFrames);
        }
        lastCur[n] = cur;
    }
    if (target == 0)
        return;
    for (int k = 0; k < nPuts; ++k) {
        if (puts[k].f != f)
            continue;
        const std::uint32_t player = pc::groupObj(pc::kPlayerGroup);
        alignas(16) float bp[4] = {0.0f, 0.0f, 0.0f, 1.0f}, pp[4] = {0.0f, 0.0f, 0.0f, 1.0f};
        alignas(16) float quat[4];
        const std::uint32_t lc = player != 0 ? static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(
                                                   ::manager::GetLayoutClass(ps2ptr<std::uint8_t>(player))))
                                             : 0u;
        if (lc == 0 || !pc::position(target, bp) || !pc::position(player, pp))
            continue;
        std::memcpy(quat, ps2ptr<const float>(ps2ptr<::manager::LayoutClass>(lc)->quatPtr.addr), 16);
        for (int c = 0; c < 3; ++c)
            pp[c] = bp[c] + puts[k].d[c];
        pc::invincible().on = true;
        pc::cannotDie().on = true;
        SDL_Log("[eye-work] f=%d player to (%.2f %.2f %.2f), boss root (%.2f %.2f %.2f)", f, pp[0], pp[1], pp[2], bp[0],
                bp[1], bp[2]);
        DebugSetObjectGeometry(player, quat, pp);
    }
    for (int k = 0; k < nHits; ++k) {
        if (hits[k] != f)
            continue;
        const std::uint32_t player = pc::groupObj(pc::kPlayerGroup);
        if (player == 0)
            continue;
        ::manager::SendCharaAttackMsg(
            0.0f, static_cast<std::int32_t>(player), static_cast<std::int32_t>(target),
            ps2ptr<::manager::GeometryPointer>(static_cast<std::uint32_t>(cell::manager::InitialGeometryPointer)), 0);
        SDL_Log("[eye-work] f=%d boss struck (attack letter from the player)", f);
    }
    if (f == kill) {
        const std::intptr_t bw = ::gamecore::SCRGetBossWork(ps2ptr<const char>(target));
        if (bw != 0) {
            ps2ptr<::gamecore::BossWork>(static_cast<std::uint32_t>(bw))->life = 0.0f;
            SDL_Log("[eye-work] f=%d boss life 0", f);
        }
    }
}

inline void tick(std::uint64_t frameNo) {
    eyeWorkTick(static_cast<int>(frameNo));
    namespace eg = ::manager::eyeglow;
    static bool parsed = false;
    static long logEvery = 0;
    static Cam cams[16];
    static int nCams = 0;
    static long shots[16];
    static int nShots = 0;
    static char prefix[400] = {};
    static int baseVariant = 0;
    static long playerAt = -1;
    static float playerDist = 25.0f, playerLift = 3.0f;
    static int playerOnEye = 0;
    static bool s_hold = false;
    if (!parsed) {
        parsed = true;
        baseVariant = eg::debugVariant();
        if (const char* e = std::getenv("AOM_EYE_GLOW_LOG"))
            logEvery = std::atol(e);
        if (const char* e = std::getenv("AOM_EYE_PLAYER"))
            std::sscanf(e, "%ld:%f:%f:%d", &playerAt, &playerDist, &playerLift, &playerOnEye);
        if (const char* e = std::getenv("AOM_EYE_CAM")) {
            const char* p = e;
            while (*p && nCams < 16) {
                Cam c{0, 20.0f, 0.0f, 0.0f, 0.0f, 0};
                if (std::sscanf(p, "%ld:%f:%f:%f:%f:%d", &c.f, &c.dist, &c.up, &c.side, &c.turn, &c.hold) >= 2)
                    cams[nCams++] = c;
                const char* n = std::strchr(p, ',');
                if (!n)
                    break;
                p = n + 1;
            }
        }
        if (const char* e = std::getenv("AOM_EYE_GLOW_SHOTS")) {
            const char* at = std::strchr(e, '@');
            if (at && at - e < static_cast<long>(sizeof(prefix))) {
                std::memcpy(prefix, e, static_cast<size_t>(at - e));
                const char* p = at + 1;
                while (*p && nShots < 16) {
                    shots[nShots++] = std::atol(p);
                    const char* n = std::strchr(p, ',');
                    if (!n)
                        break;
                    p = n + 1;
                }
            }
            if (nShots > 0)
                bgfx::setDebug(BGFX_DEBUG_PROFILER);
        }
        if (logEvery > 0 || nCams > 0 || nShots > 0 || playerAt >= 0)
            SDL_Log("[eye-glow] probe: variant %d, %d cameras, %d shot frames", eg::variant(), nCams, nShots);
    }
    const long f = static_cast<long>(frameNo);
    static const char* const at = std::getenv("AOM_EYE_GLOW_AT");
    if (at) {
        for (const char* p = at; *p;) {
            const char* bar = std::strchr(p, '|');
            const std::string item(p, bar ? static_cast<size_t>(bar - p) : std::strlen(p));
            const size_t colon = item.find(':');
            if (colon != std::string::npos && std::atol(item.c_str()) == f) {
                ::aom::dbg::eyeglow_values::apply(item.c_str() + colon + 1);
                SDL_Log("[eye-glow] f=%ld set %s", f, item.c_str() + colon + 1);
            }
            if (!bar)
                break;
            p = bar + 1;
        }
    }
    const eg::Seen& sn = eg::seen();
    if (logEvery > 0 && f % logEvery == 0 && sn.valid)
        SDL_Log("[eye-glow] f=%ld rgb=(%.3f,%.3f,%.3f) pos=(%.2f,%.2f,%.2f) nrm=(%.2f,%.2f,%.2f) clusters=%d draws=%u",
                f, sn.rgb[0], sn.rgb[1], sn.rgb[2], sn.pos[0], sn.pos[1], sn.pos[2], sn.nrm[0], sn.nrm[1], sn.nrm[2],
                sn.clusters, sn.frame);
    if (logEvery > 0 && f % logEvery == 0) {
        const eg::State& es = eg::st();
        SDL_Log("[eye-glow] f=%ld mask noSeg=%u region=%u(last %d) other=%u mask=%u post=%u postUsed=%u", f, es.nNoSeg,
                es.nRegion, es.lastTarget, es.nOther, es.nMask, es.nPost, es.nPostUsed);
    }

    if (playerAt >= 0 && f > playerAt && logEvery > 0 && f % logEvery == 0) {
        namespace pc = ::aom::dbg::player_cheats;
        alignas(16) float pos[4] = {0.0f, 0.0f, 0.0f, 1.0f};
        if (pc::position(pc::groupObj(pc::kPlayerGroup), pos))
            SDL_Log("[eye-glow] f=%ld player at (%.2f %.2f %.2f)", f, pos[0], pos[1], pos[2]);
    }
    if (f == playerAt && sn.valid) {
        namespace pc = ::aom::dbg::player_cheats;
        const std::uint32_t player = pc::groupObj(pc::kPlayerGroup);
        const std::uint32_t lc = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<std::uint8_t>(player))));
        alignas(16) float pos[4] = {0.0f, 0.0f, 0.0f, 1.0f};
        alignas(16) float quat[4];
        if (lc != 0 && pc::position(player, pos)) {
            float h[2] = {sn.nrm[0], sn.nrm[2]};
            const float hl = std::sqrt(h[0] * h[0] + h[1] * h[1]);
            if (hl > 1e-3f) {
                h[0] /= hl;
                h[1] /= hl;
            } else {
                h[0] = 0.0f;
                h[1] = 1.0f;
            }
            std::memcpy(quat,
                        ::kernel::ps2mem::ps2ptr<const float>(
                            ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(lc)->quatPtr.addr),
                        16);
            pos[0] = sn.pos[0] + h[0] * playerDist;
            pos[1] = (playerOnEye ? sn.pos[1] : pos[1]) + playerLift;
            pos[2] = sn.pos[2] + h[1] * playerDist;
            pc::invincible().on = true;
            pc::cannotDie().on = true;
            SDL_Log("[eye-glow] f=%ld player to (%.2f %.2f %.2f)", f, pos[0], pos[1], pos[2]);
            DebugSetObjectGeometry(player, quat, pos);
        }
    }
    if (nCams > 0)
        ::gamecore::cutsceneDirector().showShotGizmo = false;
    // The camera in force: the last entry whose frame has come.
    const Cam* cam = nullptr;
    for (int k = 0; k < nCams; ++k)
        if (cams[k].f <= f)
            cam = &cams[k];
    bool paused = false;
    for (int k = 0; k < nShots; ++k)
        if (f >= shots[k] && f <= shots[k] + kVariants * kSpan)
            paused = true;
    ::aom::FreeCam& fc = ::aom::freeCam();
    static const Cam* placed = nullptr;
    if (cam && sn.valid && fc.enabled && !paused && !(cam->hold && placed == cam)) {
        placed = cam;
        float h[2] = {sn.nrm[0], sn.nrm[2]};
        float hl = std::sqrt(h[0] * h[0] + h[1] * h[1]);
        if (hl < 1e-3f) {
            h[0] = 0.0f;
            h[1] = 1.0f;
            hl = 1.0f;
        }
        h[0] /= hl;
        h[1] /= hl;
        fc.x = sn.pos[0] + h[0] * cam->dist + h[1] * cam->side;
        fc.y = sn.pos[1] + cam->up;
        fc.z = sn.pos[2] + h[1] * cam->dist - h[0] * cam->side;
        const float dx = sn.pos[0] - fc.x, dy = sn.pos[1] - fc.y, dz = sn.pos[2] - fc.z;
        fc.yaw = std::atan2(dx, dz) + cam->turn * 0.017453293f;
        fc.pitch = std::atan2(dy, std::sqrt(dx * dx + dz * dz));
        fc.inited = true;
    }

    // Shots.
    static double gpuSum = 0.0, postSum = 0.0;
    static int gpuN = 0;
    for (int k = 0; k < nShots; ++k) {
        const long d = f - shots[k];
        if (d < 0 || d > kVariants * kSpan)
            continue;
        if (d == 0) {
            s_hold = true;
            SDL_Log("[eye-glow] f=%ld paused for shots; eye rgb=(%.3f,%.3f,%.3f) clusters=%d", f, sn.rgb[0], sn.rgb[1],
                    sn.rgb[2], sn.clusters);
        }
        if (d == kVariants * kSpan) {
            eg::debugVariant() = baseVariant;
            s_hold = false;
            continue;
        }
        const int v = static_cast<int>(d / kSpan), local = static_cast<int>(d % kSpan);
        if (local == 0) {
            eg::debugVariant() = v;
            gpuSum = postSum = 0.0;
            gpuN = 0;
        }
        if (local >= kMeasureFrom) {
            if (const bgfx::Stats* st = bgfx::getStats()) {
                const double ms = st->gpuTimerFreq ? 1000.0 / static_cast<double>(st->gpuTimerFreq) : 0.0;
                gpuSum += static_cast<double>(st->gpuTimeEnd - st->gpuTimeBegin) * ms;
                for (uint16_t i = 0; i < st->numViews; ++i) {
                    const bgfx::ViewStats& vs = st->viewStats[i];
                    for (const eg::Views& w : eg::kViews)
                        if (vs.view >= w.mask && vs.view <= w.composite)
                            postSum += static_cast<double>(vs.gpuTimeEnd - vs.gpuTimeBegin) * ms;
                }
                ++gpuN;
            }
        }
        if (local == kShotAt) {
            char path[600];
            std::snprintf(path, sizeof(path), "%s_f%ld_v%d.png", prefix, shots[k], v);
            requestFrameShot(path);
        }
        if (local == kSpan - 1 && gpuN > 0)
            SDL_Log("[eye-glow] shot f=%ld variant %d: frame GPU %.3f ms, bloom views %.3f ms (mean of %d)", shots[k],
                    v, gpuSum / gpuN, postSum / gpuN, gpuN);
    }
    if (s_hold || nShots > 0)
        holdWorld(s_hold);
}

}  // namespace aom::dbg::eyeglow_probe

#endif  // AOM_DEBUG_TOOLS
