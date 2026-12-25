#pragma once
#if AOM_DEBUG_TOOLS
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <cstring>
#include <SDL.h>

#include "../../link/name_registry_backend.h"
#include "../../kernel/platform/coop_context_backend.h"
#include "../camera/free_cam.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "../../gamecore/path/user_path_work_struct.h"
#include "../../gamecore/script/scr_data_ctrl_work_struct.h"
#include "../../manager/character/character_class_struct.h"

extern "C" void DebugSetObjectGeometry(std::uint64_t obj, void* matrix, float* position);
namespace gamecore {
inline void _omakeSelectFlagSet(int flagId);     // gameflow/st_opflow_script_thread_entries.h
inline bool coopSigilCentre(int i, float* out);  // boss/coop_sigils_backend.h
inline bool coopSigilAnchor(int i, float* out);
inline bool coopSigilLocal(int i, const float* w, float* out);
}

namespace manager {
namespace grab_probe_detail {

inline std::uint32_t rd(std::uint32_t a) {
    return ::kernel::xff_import::rd32(a);
}
inline float rf(std::uint32_t a) {
    std::uint32_t w = rd(a);
    float f;
    std::memcpy(&f, &w, 4);
    return f;
}
inline bool ok(std::uint32_t a) {
    return a >= 0x10000u && a < ::kernel::ps2mem::HOST_REGIONS_END && ::kernel::ps2mem::isMapped(a, 4);
}

inline const char* modeName(std::uint32_t mode) {
    static const char* const kNames[] = {"ControlMode_PLAYER_DEFAULT",
                                         "ControlMode_PLAYER_FALL",
                                         "ControlMode_PLAYER_GRIP1",
                                         "ControlMode_PLAYER_GRIP2",
                                         "ControlMode_PLAYER_GRIP2_Y_REVISE",
                                         "ControlMode_PLAYER_GRIP2_Y_REVISE_START",
                                         "ControlMode_PLAYER_HANG_AFTER_FALL",
                                         "ControlMode_PLAYER_JUMP",
                                         "ControlMode_PLAYER_JUMP_ATTACK",
                                         "ControlMode_PLAYER_JUMP_WATER",
                                         "ControlMode_PLAYER_RUN_FALL",
                                         "ControlMode_PLAYER_TUMBLE_FALL",
                                         "ControlMode_PLAYER_FAINT",
                                         "ControlMode_PLAYER_DUMMY",
                                         "ControlMode_PLAYER_SWIM",
                                         "ControlMode_PLAYER_RIDING",
                                         "ControlMode_PLAYER_GRIP1_ATTACK",
                                         "ControlMode_PLAYER_GRIP1_ATTACK2",
                                         "ControlMode_PLAYER_GRIP2_ATTACK",
                                         "ControlMode_PLAYER_GRIP2_ATTACK2",
                                         "ControlMode_PLAYER_DEATH",
                                         "ControlMode_PLAYER_PRAY",
                                         "ControlMode_PLAYER_SWIM_DASH",
                                         "ControlMode_PLAYER_SWIM_MOVE",
                                         "ControlMode_PLAYER_RIDING_HANG"};
    static bool listed = false;
    for (const char* n : kNames) {
        const std::uint32_t e = ::kernel::xff_import::resolveImport(n);
        if (!listed)
            SDL_Log("[grab-probe] control mode %s = 0x%08x", n + 19, e ? rd(e) : 0u);
    }
    listed = true;
    for (const char* n : kNames) {
        const std::uint32_t e = ::kernel::xff_import::resolveImport(n);
        if (e && rd(e) == mode)
            return n + 19;
    }
    return "?";
}

// The extra sigil the last placement anchored on (-1: none).
inline int& trackSigil() {
    static int i = -1;
    return i;
}

inline long envL(const char* n, long d) {
    const char* e = std::getenv(n);
    return e ? std::strtol(e, nullptr, 10) : d;
}

// The packed-reference resolve updateScriptDataSystem (0x401F8C38) applies to mode-entry words.
inline std::uint32_t resolveRef(std::uint32_t at, std::uint32_t* index = nullptr) {
    const std::uint32_t word = ok(at) ? rd(at) : 0u;
    const std::uint32_t back = word & ::kernel::ps2mem::kBackRefOffsetMask;
    const std::uint32_t container = back && ok(at - back) ? rd(at - back) : 0u;
    if (index)
        *index = (word >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask;
    if (!ok(container) || container == static_cast<std::uint32_t>(::gamecore::DldSysUndefSymbol))
        return 0u;
    if (!ok(container + 16u) || !ok(container + 8u) || !ok(rd(container + 8u) + 12u))
        return 0u;
    return rd(container + 16u) +
           ((word >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
               rd(rd(container + 8u) + 12u);
}

inline void dumpCond(std::uint32_t at, int depth) {
    std::uint32_t cidx = 0;
    const std::uint32_t cl = resolveRef(at, &cidx);
    SDL_Log("[mode-dump] %*scond 0x%08x (idx %u) kind=%d", depth * 2, "", cl, cidx,
            ok(cl) ? static_cast<int>(rd(cl)) : -1);
    if (depth > 8)
        return;
    for (std::uint32_t r = cl; ok(r) && rd(r + 8u) != 0u && r < cl + 0x50u * 16u; r += 0x50u) {
        SDL_Log(
            "[mode-dump] %*s pred=0x%08x want=%d a=(%d,%d,%d) f=(%.2f,%.2f,%.2f) t=(0x%x,0x%x,0x%x) p=(%08x %08x %08x)",
            depth * 2, "", rd(r + 8u), static_cast<int>(rd(r + 4u)), static_cast<int>(rd(r + 12u)),
            static_cast<int>(rd(r + 16u)), static_cast<int>(rd(r + 20u)), rf(r + 24u), rf(r + 28u), rf(r + 32u),
            rd(r + 40u), rd(r + 48u), rd(r + 56u), rd(r + 64u), rd(r + 68u), rd(r + 72u));
        if (::kernel::name_registry::functionOf(rd(r + 8u)) ==
            ::kernel::name_registry::fn::gamecore::SCRConditionSubFunc)
            dumpCond(r + 0x44u, depth + 1);
    }
}

inline void dumpModeGraph(std::uint32_t boss) {
    const std::uint32_t dc = static_cast<std::uint32_t>(
        reinterpret_cast<std::uintptr_t>(::gamecore::getSCRDataCtrlWork(::kernel::ps2mem::ps2ptr<void>(boss))));
    ::gamecore::SCRDataCtrlWork* const dcObj = ::kernel::ps2mem::ps2ptr<::gamecore::SCRDataCtrlWork>(dc);
    if (!ok(dc))
        return;
    const std::uint32_t finish = rd(::kernel::xff_import::resolveImport("SCRConditionDef_ORIENT_FINISH"));
    std::uint32_t queue[256];
    int n = 0;
    queue[n++] = dcObj->nowMode.addr;
    auto ctrlId = [](std::uint32_t at) {
        const std::uint32_t r = resolveRef(at);
        return ok(r) ? rd(r + 4u) : 0xFFFFFFFFu;
    };
    for (int q = 0; q < n && q < 256; ++q) {
        const std::uint32_t m = queue[q];
        if (!ok(m))
            continue;
        const std::uint32_t prm = resolveRef(m);
        SDL_Log("[mode-dump] mode 0x%08x param=0x%08x upMode=%d gp=%d frameCtrl=0x%x enterCtrl=0x%x motWait=0x%08x "
                "exitCtrl=0x%x exitMot=0x%08x baseFrame=%08x baseEnter=%08x baseExit=%08x",
                m, prm, ok(prm) ? static_cast<int>(rd(prm)) : -1, ok(prm) ? static_cast<int>(rd(prm + 4u)) : -1,
                ctrlId(m + 12u), ctrlId(m + 20u), resolveRef(m + 24u), ctrlId(m + 32u), resolveRef(m + 36u), rd(m + 8u),
                rd(m + 16u), rd(m + 28u));
        std::uint32_t e = resolveRef(m + 4u);
        for (int k = 0; ok(e) && k < 64 && resolveRef(e) != finish; ++k, e += 12u) {
            std::uint32_t tidx = 0;
            const std::uint32_t target = resolveRef(e + 4u, &tidx);
            SDL_Log("[mode-dump]   t%d minTime=%.2f -> mode 0x%08x (idx %u)", k, rf(e + 8u), target, tidx);
            dumpCond(e, 2);
            bool seen = false;
            for (int j = 0; j < n; ++j)
                seen = seen || queue[j] == target;
            if (!seen && ok(target) && n < 256)
                queue[n++] = target;
        }
    }
}

// The anim file a motion record names (record +0x50, a packed reference to the resource).
inline void animName(std::uint32_t mot, char (&buf)[33]) {
    std::memset(buf, 0, sizeof buf);
    const std::uint32_t res = ok(mot) ? resolveRef(mot + 0x50u) : 0u;
    const std::uint32_t name = ok(res) ? rd(res) : 0u;
    if (ok(name) && ::kernel::ps2mem::isMapped(name, 32))
        std::memcpy(buf, reinterpret_cast<const void*>(static_cast<std::uintptr_t>(name)), 32);
    buf[32] = 0;
    for (char& c : buf)
        if (c && (c < 32 || c > 126))
            c = '.';
}

// The 0x54-byte attack table updateAttackWork walks from the control work's attackTable: +0x10 fallback
// flag, +0x14 hold time, +0x1C condition list, +0x20 judge volume, +0x34/+0x38 ScriptCtrl records,
// +0x3C motion-shift record, +0x40 pin-IK record, +0x4C time, +0x50 wait-for-way flag.
inline void dumpAttackTable(std::uint32_t dcRaw) {
    ::gamecore::SCRDataCtrlWork* const dc = ::kernel::ps2mem::ps2ptr<::gamecore::SCRDataCtrlWork>(dcRaw);
    const std::uint32_t root = dc->attackTable.addr;
    int k = 0;
    for (std::uint32_t e = root; ok(e) && resolveRef(e + 36u) != 0u && k < 32; e += 84u, ++k) {
        char buf[33];
        animName(resolveRef(e + 60u), buf);
        const std::uint32_t k1 = resolveRef(e + 52u), k2 = resolveRef(e + 56u);
        SDL_Log(
            "[atk-dump] e%d 0x%08x fallback=%u hold=%.2f cond=0x%08x vol=0x%08x key1=0x%x key2=0x%x shiftMot=0x%08x '%s' "
            "pin=0x%08x t4c=%.2f wait=%u",
            k, e, rd(e + 16u), rf(e + 20u), resolveRef(e + 28u), resolveRef(e + 32u),
            ok(k1) ? rd(k1 + 4u) : 0xFFFFFFFFu, ok(k2) ? rd(k2 + 4u) : 0xFFFFFFFFu, resolveRef(e + 60u), buf,
            resolveRef(e + 64u), rf(e + 76u), rd(e + 80u));
        dumpCond(e + 28u - 0u, 1);
    }
}

inline void tickModeTrace(long frame, std::uint32_t boss) {
    static const long dumpAt = envL("AOM_MODE_DUMP", -1);
    if (dumpAt < 0 || frame < dumpAt || !ok(boss))
        return;
    if (frame == dumpAt)
        dumpModeGraph(boss);
    const std::uint32_t dc = static_cast<std::uint32_t>(
        reinterpret_cast<std::uintptr_t>(::gamecore::getSCRDataCtrlWork(::kernel::ps2mem::ps2ptr<void>(boss))));
    ::gamecore::SCRDataCtrlWork* const dcObj = ::kernel::ps2mem::ps2ptr<::gamecore::SCRDataCtrlWork>(dc);
    static std::uint32_t lastRoot = 0;
    if (ok(dc) && dcObj->attackTable.addr != lastRoot) {  // the table is the mode's: dump it each time it changes
        lastRoot = dcObj->attackTable.addr;
        SDL_Log("[mode-trace] f=%ld attack table 0x%08x", frame, lastRoot);
        dumpAttackTable(dc);
    }
    static std::uint32_t lastAtk = 0;
    if (ok(dc) && dcObj->attackEntry.addr != lastAtk) {
        lastAtk = dcObj->attackEntry.addr;
        SDL_Log("[mode-trace] f=%ld attack entry 0x%08x", frame, lastAtk);
    }
    const std::uint32_t cc = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(boss)))));
    ::manager::CharacterClass* const ccObj = ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(cc);
    static std::uint32_t lastMode = 0, lastMot = 0;
    const std::uint32_t mode = ok(dc) ? dcObj->nowMode.addr : 0u;
    const std::uint32_t mot = ok(cc) ? ccObj->animation.curAnimation.addr : 0u;
    if (mode != lastMode || mot != lastMot) {
        char buf[33];
        animName(mot, buf);
        SDL_Log("[mode-trace] f=%ld mode 0x%08x motion 0x%08x anim '%s' ctrlMode=0x%08x", frame, mode, mot, buf,
                ok(cc) ? ccObj->controlMode : 0u);
        lastMode = mode;
        lastMot = mot;
    }
}

inline bool dumpWeakSurfaces(std::uint64_t mask = 0, float* mean = nullptr) {
    float sum[3] = {0, 0, 0};
    int count = 0;
    static const std::uintptr_t entryMem = ::kernel::ps2mem::createPartition(0x10, 0x10);
    std::int32_t* const entry = reinterpret_cast<std::int32_t*>(entryMem);
    const std::uint32_t entryAdr = static_cast<std::uint32_t>(entryMem);
    std::int32_t last = 0;
    for (std::int32_t node = ::kernel::isysGroupForFirst(
             static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->weakPointColiGroup)));
         node != 0; node = ::kernel::isysGroupForNext(node)) {
        last = node;
        const std::uint32_t lc = static_cast<std::uint32_t>(static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(node))))));
        ::manager::LayoutClass* const lcObj = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(lc);
        if (!ok(lc) || static_cast<const std::int8_t>(lcObj->collisionActive) == 0 || lcObj->collisionEnable == 0)
            continue;
        const std::uint32_t coll = rd(lcObj->collisionData.addr + 0x20u);
        std::uint32_t grp = rd(coll + 8u);
        for (std::int32_t gi = 0; gi < static_cast<std::int32_t>(rd(coll + 4u)); ++gi, grp += 0x90u) {
            if (rd(grp + 4u) == 0u)
                continue;
            for (int pass = 0; pass < 2; ++pass) {
                const std::int32_t n = static_cast<std::int32_t>(rd(grp + (pass == 0 ? 0x10u : 0x50u)));
                for (std::int32_t si = 0; si < n; ++si) {
                    entry[0] = node;
                    entry[1] = static_cast<std::int32_t>((pass == 0 ? 0x80000000u : 0u) |
                                                         (static_cast<std::uint32_t>(gi) << 24) |
                                                         static_cast<std::uint32_t>(si));
                    const std::uint32_t at = static_cast<std::uint32_t>(
                        ::manager::GetCollisionDBAttributeAdr(::kernel::ps2mem::ps2ptr<std::uint8_t>(entryAdr)));
                    const std::uint64_t attr =
                        ok(at) ? *reinterpret_cast<const std::uint64_t*>(static_cast<std::uintptr_t>(at)) : 0u;
                    if ((attr & (mask ? mask : ::manager::kCollisionAttrWeakMask)) == 0u)
                        continue;
                    alignas(16) float b[4] = {0, 0, 0, 0};
                    ::manager::GetCollisionDBSurfBoundary(b, entry);
                    for (int i = 0; i < 3; ++i)
                        sum[i] += b[i];
                    ++count;
                    if (!mask)
                        SDL_Log(
                            "[weak-dump] obj=0x%08x group=%d surf=%d full=%d attr=0x%016llx center=(%.2f,%.2f,%.2f) r=%.2f",
                            static_cast<unsigned>(node), gi, si, pass, static_cast<unsigned long long>(attr), b[0],
                            b[1], b[2], b[3]);
                }
            }
        }
    }
    if (last != 0)
        ::kernel::isysGroupForExit(last);
    if (mean && count)
        for (int i = 0; i < 3; ++i)
            mean[i] = sum[i] / static_cast<float>(count);
    return count != 0;
}

// AOM_PATH_TRACE=<every>: the colossus's user path work (= its dataCtrl work): ex mode, path mode,
// passage count and the passage list (32-byte entries: pos, +0x10 point flag, +0x14 line, +0x1C point),
// goal line/point, way finish, the ex root/area/goal/sub indices. A line on every change of those, and
// the root position every <every> frames.
inline void tickPathTrace(long frame, std::uint32_t boss) {
    static const long every = envL("AOM_PATH_TRACE", 0);
    if (every <= 0 || !ok(boss))
        return;
    const std::uint32_t w = static_cast<std::uint32_t>(
        reinterpret_cast<std::uintptr_t>(::gamecore::getSCRDataCtrlWork(::kernel::ps2mem::ps2ptr<void>(boss))));
    ::gamecore::UserPathWorkEx* const wObj = ::kernel::ps2mem::ps2ptr<::gamecore::UserPathWorkEx>(w);
    if (!ok(w))
        return;
    const std::uint32_t key[] = {static_cast<std::uint32_t>(wObj->exMode),
                                 static_cast<std::uint32_t>(wObj->path.userPathMode),
                                 static_cast<std::uint32_t>(wObj->path.passageCount),
                                 static_cast<std::uint32_t>(wObj->path.routePointIdx),
                                 static_cast<std::uint32_t>(wObj->path.routeAreaIdx),
                                 static_cast<std::uint32_t>(wObj->path.wayFinish),
                                 static_cast<std::uint32_t>(wObj->rootPointIdx),
                                 static_cast<std::uint32_t>(wObj->gpAreaType),
                                 static_cast<std::uint32_t>(wObj->gpIdx),
                                 static_cast<std::uint32_t>(wObj->subPointIdx),
                                 static_cast<std::uint32_t>(wObj->childSubPointIdx),
                                 wObj->groupId[0],
                                 wObj->groupId[1],
                                 *reinterpret_cast<std::uint32_t*>(&wObj->path.goalPos[0]),
                                 *reinterpret_cast<std::uint32_t*>(&wObj->path.goalPos[2]),
                                 static_cast<std::uint32_t>(wObj->path.stageArea),
                                 static_cast<std::uint32_t>(wObj->path.areaIdx),
                                 static_cast<std::uint32_t>(wObj->path.wayForRoute),
                                 static_cast<std::uint32_t>(wObj->path.forceRouteAttr),
                                 static_cast<std::uint32_t>(wObj->path.routeColCheck)};
    static std::uint32_t last[sizeof key / sizeof key[0]] = {};
    const bool changed = std::memcmp(last, key, sizeof key) != 0;
    if (changed) {
        std::memcpy(last, key, sizeof key);
        SDL_Log("[path-trace] f=%ld ex=%d pm=%d n=%d goal=(%.2f,%.2f,%.2f) lp=(%d,%d) wf=%d root=%d grp=(%d,%d) "
                "area=%d gi=%d si=%d ri=%d stArea=%d coli=%d entry=%d force=%d colck=%d pos=(%.2f,%.2f,%.2f)",
                frame, static_cast<int>(key[0]), static_cast<int>(key[1]), static_cast<int>(key[2]),
                wObj->path.goalPos[0], wObj->path.goalPos[1], wObj->path.goalPos[2], static_cast<int>(key[3]),
                static_cast<int>(key[4]), static_cast<int>(key[5]), static_cast<int>(key[6]), static_cast<int>(key[11]),
                static_cast<int>(key[12]), static_cast<int>(key[7]), static_cast<int>(key[8]), static_cast<int>(key[9]),
                static_cast<int>(key[10]), static_cast<int>(key[15]), static_cast<int>(key[16]),
                static_cast<int>(key[17]), static_cast<int>(key[18]), static_cast<int>(key[19]), wObj->path.pos[0],
                wObj->path.pos[1], wObj->path.pos[2]);
        const std::uint32_t n = key[2] < 20u ? key[2] : 20u;
        for (std::uint32_t i = 0; i < n; ++i) {
            const ::gamecore::PassageWork& e = wObj->path.passages[i];
            SDL_Log("[path-trace]   p%u (%.2f,%.2f,%.2f) flag=%d pt=%d conn=%d area=%d", i, e.pos[0], e.pos[1],
                    e.pos[2], static_cast<int>(e.routeEnd), static_cast<int>(e.pointIdx), static_cast<int>(e.lineIdx),
                    static_cast<int>(e.areaIdx));
        }
    } else if (frame % every == 0) {
        SDL_Log("[path-trace] f=%ld pos=(%.2f,%.2f,%.2f)", frame, wObj->path.pos[0], wObj->path.pos[1],
                wObj->path.pos[2]);
    }
}

// AOM_SIGIL_CAM=<i>,<dist>,<up>: with AOM_FREE_CAM on, the free camera looks at co-op extra sigil i from <dist>
// out from the colossus's root axis and <up> above it, every frame.
inline void sigilCamTick() {
    static const char* const e = std::getenv("AOM_SIGIL_CAM");
    if (e == nullptr || !::aom::freeCam().enabled)
        return;
    int i = 0;
    float dist = 6.0f, up = 1.0f;
    std::sscanf(e, "%d,%f,%f", &i, &dist, &up);
    float c[3];
    const std::uint32_t boss = static_cast<std::uint32_t>(::gamecore::GAMEUTIL_get_boss_obj());
    if (!ok(boss) || !::gamecore::coopSigilCentre(i, c))
        return;
    const std::uint32_t blc = static_cast<std::uint32_t>(static_cast<std::int32_t>(
        reinterpret_cast<std::uintptr_t>(::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<std::uint8_t>(boss)))));
    if (!ok(blc))
        return;
    float d[2] = {c[0] - ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(static_cast<std::uint32_t>(blc))->pos[0],
                  c[2] - ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(static_cast<std::uint32_t>(blc))->pos[2]};
    const float len = std::sqrt(d[0] * d[0] + d[1] * d[1]);
    if (len < 1e-3f)
        return;
    d[0] /= len;
    d[1] /= len;
    ::aom::FreeCam& fc = ::aom::freeCam();
    fc.x = c[0] + d[0] * dist;
    fc.y = c[1] + up;
    fc.z = c[2] + d[1] * dist;
    const float dx = c[0] - fc.x, dy = c[1] - fc.y, dz = c[2] - fc.z;
    fc.yaw = std::atan2(dx, dz);
    fc.pitch = std::atan2(dy, std::sqrt(dx * dx + dz * dz));
    fc.inited = true;
}

inline void tick(long frame) {
    sigilCamTick();
    // AOM_OMAKE_SELECT=<id>@<frame>: select an omake feature (25: the colossus look-at camera, read at the
    // game-state loop head) for a scripted run.
    static const char* const omake = std::getenv("AOM_OMAKE_SELECT");
    if (omake != nullptr) {
        const char* at = std::strchr(omake, '@');
        if (at != nullptr && frame == std::strtol(at + 1, nullptr, 10)) {
            const int id = static_cast<int>(std::strtol(omake, nullptr, 10));
            ::gamecore::_omakeSelectFlagSet(id);
            SDL_Log("[grab-probe] f=%ld omake select %d", frame, id);
        }
    }
    tickModeTrace(frame, static_cast<std::uint32_t>(::gamecore::GAMEUTIL_get_boss_obj()));
    static const long weakAt = envL("AOM_WEAK_DUMP", -1);
    if (frame == weakAt)
        dumpWeakSurfaces();
    static const long at0 = envL("AOM_GRAB_AT", -1);
    static std::uint32_t lastFlow = 0;
    if (at0 >= 0 && frame >= at0 && rd(cell::gamecore::gameflowState) != lastFlow) {  // st_gameflow's state, .bss+0xC70
        lastFlow = rd(cell::gamecore::gameflowState);
        SDL_Log("[grab-probe] f=%ld gameflow state %u", frame, lastFlow);
    }
    tickPathTrace(frame, static_cast<std::uint32_t>(::gamecore::GAMEUTIL_get_boss_obj()));
    static const long at = envL("AOM_GRAB_AT", -1);
    if (at < 0 || frame < at)
        return;
    static const long span = envL("AOM_GRAB_LOG", 900);
    static const long every = envL("AOM_GRAB_EVERY", 10);
    if (frame > at + span)
        return;
    // AOM_GRAB_PLAYER=2: place and log co-op player 2 instead.
    static const long grabPlayer = envL("AOM_GRAB_PLAYER", 1);
    const std::uint32_t player =
        grabPlayer == 2 ? ::kernel::platform::coop::playerObject(1)
                        : static_cast<std::uint32_t>(::gamecore::SCRGetFirstObj(
                              static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->playerGroup))));
    const std::uint32_t boss = static_cast<std::uint32_t>(::gamecore::GAMEUTIL_get_boss_obj());
    if (!ok(player))
        return;
    const std::uint32_t plc = static_cast<std::uint32_t>(static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(player))))));
    ::manager::LayoutClass* const plcObj = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(plc);
    const std::uint32_t pp = ok(plc) ? plcObj->posPtr.addr : 0u;
    float bpos[3] = {0, 0, 0};
    float bq[4] = {0, 0, 0, 1};
    std::uint32_t bwork = 0;
    if (ok(boss)) {
        const std::uint32_t blc = static_cast<std::uint32_t>(static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(boss))))));
        ::manager::LayoutClass* const blcObj = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(blc);
        if (ok(blc))
            for (int i = 0; i < 3; ++i)
                bpos[i] = rf(blc + 0x10u + 4u * i);
        if (ok(blc) && ok(blcObj->quatPtr.addr))
            for (int i = 0; i < 4; ++i)
                bq[i] = rf(blcObj->quatPtr.addr + 4u * i);
        bwork = static_cast<std::uint32_t>(
            ::gamecore::SCRGetBossWork(reinterpret_cast<const char*>(static_cast<std::uintptr_t>(boss))));
    }
    static const long step = envL("AOM_GRAB_STEP", 0);
    static const char* const offs = std::getenv("AOM_GRAB_OFFS");
    long placeIdx = -1;
    if (frame == at)
        placeIdx = 0;
    else if (step > 0 && offs && (frame - at) % step == 0)
        placeIdx = (frame - at) / step;
    float off[5] = {0.0f, 8.0f, 0.0f, 0.0f, 0.0f};
    if (placeIdx >= 0) {
        if (const char* e = std::getenv("AOM_GRAB_OFF"))
            std::sscanf(e, "%f,%f,%f,%f,%f", &off[0], &off[1], &off[2], &off[3], &off[4]);
        if (offs) {
            const char* q = offs;
            static const long cycle = envL("AOM_GRAB_CYCLE", 0);  // 1: AOM_GRAB_OFFS repeats
            long n = 1;
            for (const char* c = offs; (c = std::strchr(c, ';')) != nullptr; ++c)
                ++n;
            const long idx = cycle ? placeIdx % n : placeIdx;
            for (long k = 0; k < idx && q; ++k) {
                q = std::strchr(q, ';');
                if (q)
                    ++q;
            }
            if (q)
                std::sscanf(q, "%f,%f,%f,%f,%f", &off[0], &off[1], &off[2], &off[3], &off[4]);
            else
                placeIdx = -1;
        }
    }
    static const long noPlace = envL("AOM_GRAB_NOPLACE", 0);  // 1: log only, never move the player
    if (noPlace)
        placeIdx = -1;
    if (ok(bwork) && rf(bwork + 0x44u) <= 0.0f)
        placeIdx = -1;  // the colossus is dead: leave the player alone
    if (placeIdx >= 0) {
        const float half = off[3] * 0.00872664626f;  // optional 4th component: yaw in degrees
        alignas(16) float quat[4] = {0, std::sin(half), 0, std::cos(half)};
        static const long local = envL("AOM_GRAB_LOCAL", 0);  // 1: the offset is in the boss root's frame
        if (local && off[4] <= 0.0f) {
            const float* q = bq;
            const float t[3] = {2.0f * (q[1] * off[2] - q[2] * off[1]), 2.0f * (q[2] * off[0] - q[0] * off[2]),
                                2.0f * (q[0] * off[1] - q[1] * off[0])};
            const float r[3] = {off[0] + q[3] * t[0] + (q[1] * t[2] - q[2] * t[1]),
                                off[1] + q[3] * t[1] + (q[2] * t[0] - q[0] * t[2]),
                                off[2] + q[3] * t[2] + (q[0] * t[1] - q[1] * t[0])};
            off[0] = r[0];
            off[1] = r[1];
            off[2] = r[2];
        }
        // optional 5th component: a weak-point attribute bit (54, 55, ...); the offset is then
        // world-space from the mean centre of the surfaces that carry it, not from the root.
        float anchor[3] = {bpos[0], bpos[1], bpos[2]};
        // 5th component 100 + i: co-op extra sigil i's centre instead (gamecore/boss/coop_sigils_backend.h).
        // (Its table centre while no triangle carries it.) The placement names the sigil the log follows.
        if (off[4] >= 100.0f) {
            trackSigil() = static_cast<int>(off[4]) - 100;
            if (!::gamecore::coopSigilCentre(trackSigil(), anchor) &&
                !::gamecore::coopSigilAnchor(trackSigil(), anchor)) {
                SDL_Log("[grab-probe] place frame=%ld: no extra sigil %d, not placed", frame,
                        static_cast<int>(off[4]) - 100);
                return;
            }
        } else if (off[4] > 0.0f && !dumpWeakSurfaces(1ull << static_cast<int>(off[4]), anchor))
            SDL_Log("[grab-probe] place frame=%ld: no surface carries weak bit %d", frame, static_cast<int>(off[4]));
        static const long radial =
            envL("AOM_GRAB_RADIAL", 0);  // 1: a weak-bit or sigil offset is (out, up, side) from the root axis
        if (radial && off[4] > 0.0f) {
            float d[2] = {anchor[0] - bpos[0], anchor[2] - bpos[2]};
            const float len = std::sqrt(d[0] * d[0] + d[1] * d[1]);
            if (len > 1e-3f) {
                d[0] /= len;
                d[1] /= len;
            }
            const float out = off[0], side = off[2];
            off[0] = out * d[0] - side * d[1];
            off[2] = out * d[1] + side * d[0];
        }
        alignas(16) float pos[4] = {anchor[0] + off[0], anchor[1] + off[1], anchor[2] + off[2], 1.0f};
        // AOM_GRAB_FACE=1: the player faces the anchor (the yaw component is ignored).
        static const long face = envL("AOM_GRAB_FACE", 0);
        if (face && (off[0] != 0.0f || off[2] != 0.0f)) {
            const float h = 0.5f * std::atan2(-off[0], -off[2]);
            quat[1] = std::sin(h);
            quat[3] = std::cos(h);
        }
        SDL_Log(
            "[grab-probe] place frame=%ld boss=0x%08x root=(%.2f,%.2f,%.2f) q=(%.3f,%.3f,%.3f,%.3f) -> player (%.2f,%.2f,%.2f)",
            frame, boss, bpos[0], bpos[1], bpos[2], bq[0], bq[1], bq[2], bq[3], pos[0], pos[1], pos[2]);
        DebugSetObjectGeometry(player, quat, pos);
    }
    if (ok(boss)) {
        const std::uint32_t bdc = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(
            ::manager::GetDamageClass(::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(boss)))));
        static std::uint32_t lastMode = 0;
        const std::uint32_t m = ok(bdc) ? rd(bdc) : 0u;
        if (m != lastMode) {
            std::uint64_t attr[2] = {0, 0};
            if (ok(bdc))
                ::manager::GetGeometryPointerSurfaceAttribute(
                    attr, reinterpret_cast<const ::manager::GeometryPointer*>(static_cast<std::uintptr_t>(bdc + 16u)));
            SDL_Log("[grab-probe] f=%ld boss damage class mode %u -> %u (+0x5c=%08x +0x60=%08x attr=0x%llx) life=%.2f",
                    frame, lastMode, m, ok(bdc) ? rd(bdc + 0x5cu) : 0u, ok(bdc) ? rd(bdc + 0x60u) : 0u,
                    static_cast<unsigned long long>(attr[0]), ok(bwork) ? rf(bwork + 0x44u) : -1.0f);
            lastMode = m;
        }
    }
    if ((frame - at) % every != 0)
        return;
    const std::uint32_t cc = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(player)))));
    ::manager::CharacterClass* const ccObj = ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(cc);
    const std::uint32_t mode = ok(cc) ? ccObj->controlMode : 0u;
    float p[3] = {0, 0, 0};
    if (ok(pp))
        for (int i = 0; i < 3; ++i)
            p[i] = rf(pp + 4u * i);
    const std::uint64_t parentAttr =
        ok(plc) ? ::manager::GetGeometryPointerCharColAttr(reinterpret_cast<const void*>(&plcObj->geometryPointer))
                : 0u;
    char anim[33];
    animName(ok(cc) ? ccObj->animation.curAnimation.addr : 0u, anim);
    SDL_Log("[grab-probe] f=%ld pos=(%.2f,%.2f,%.2f) mode=0x%08x %s motion=0x%08x '%s' boss=(%.2f,%.2f,%.2f) "
            "life=%.2f php=%.1f pgrip=%.1f parentAttr=0x%llx weapon=%d gauge=(%.3f,%.3f,%.3f,%.3f) hud=%u dt=%.4f",
            frame, p[0], p[1], p[2], mode, modeName(mode), ok(cc) ? ccObj->animation.curAnimation.addr : 0u, anim,
            bpos[0], bpos[1], bpos[2], ok(bwork) ? rf(bwork + 0x44u) : -1.0f,
            static_cast<double>(::gamecore::getPlayerHp()), static_cast<double>(::gamecore::getPlayerGrip()),
            static_cast<unsigned long long>(parentAttr), ::gamecore::getSelectWeapon(),
            rf(cell::gamecore::playerLifebarTarget), rf(cell::gamecore::playerLifebarPrev),
            rf(cell::gamecore::playerLifebarValue), rf(cell::gamecore::playerLifebarAux),
            rd(cell::gamecore::playerStatusSwitch),
            rf(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->gameDelta))));
    // The triangle the player holds (its parent geometry pointer, types 2..5 name {object, surface}), in the
    // tracked sigil's node frame: where a sigil centre can go.
    float sl[3];
    const std::uint32_t geo = ok(plc) ? plc + offsetof(::manager::LayoutClass, geometryPointer) : 0u;
    if (trackSigil() >= 0 && geo != 0 && rd(geo) == boss && rd(geo + 0x30u) - 2u <= 3u) {
        alignas(16) float b[4] = {0, 0, 0, 0};
        ::manager::GetCollisionDBSurfBoundary(b, ::kernel::ps2mem::ps2ptr<const std::int32_t>(geo));
        if (::gamecore::coopSigilLocal(trackSigil(), b, sl))
            SDL_Log("[grab-probe] f=%ld sigil %d held triangle node-local (%.2f,%.2f,%.2f) parentAttr=0x%llx", frame,
                    trackSigil(), sl[0], sl[1], sl[2], static_cast<unsigned long long>(parentAttr));
    }
    static const long track = envL("AOM_GRAB_WEAKTRACK", 0);  // weak bit N: log the player's offset from it
    float w[3] = {0, 0, 0};
    if (track > 0 && dumpWeakSurfaces(1ull << track, w))
        SDL_Log("[grab-probe] f=%ld weak%ld=(%.2f,%.2f,%.2f) player-weak=(%.2f,%.2f,%.2f)", frame, track, w[0], w[1],
                w[2], p[0] - w[0], p[1] - w[1], p[2] - w[2]);
}

}  // namespace grab_probe_detail
}  // namespace manager
#endif
