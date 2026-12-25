#pragma once

#include <cstdint>
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls
#include "../../kernel/isys/xff_import_backend.h"

// Unknown GAMECORE functions in 0x40162xxx range

namespace gamecore {
inline int gcCreateScriptObj(void* entry, void* parent, int pool, int stackSize, int extraSize, int priority,
                             void* ctx);  // 0x4010B770
}

namespace manager {
inline uint32_t ExecObjectAnimation(int64_t obj, uint32_t param2, float arg_f12, float arg_f13);
inline void* texSearchMopByName(const char* name);
inline float texAnimationOne(int32_t texObj, float startTime, float deltaTime);
}  // namespace manager
namespace gamecore {
inline void* get_main_cameraman_camera_obj();
inline void fadeOut(float duration, int wait, int releaseGame);
inline uint32_t _SCRSetupLWSSetScriptSetStackSize(uint32_t p1, uint32_t p2, uint32_t p3, uint32_t p4, uint32_t p5,
                                                  uint32_t p6, uint32_t p7);
inline void scrRun();
}  // namespace gamecore
extern "C" inline void _SCRStartLWSIgnorePause(std::uint64_t handle, std::int32_t frame, std::int32_t mode,
                                               std::int32_t flags);

// The now-loading effect's cells (GAMECORE .data): the running effect's id, the LWS-built flag, the
// shrine-return display flag and the sequence state.
inline constexpr std::uintptr_t kNowLoadingId = cell::gamecore::nowLoadingId;
inline constexpr std::uintptr_t kNowLoadingBuilt = cell::gamecore::nowLoadingBuilt;
inline constexpr std::uintptr_t kNowLoadingHokoraBack = cell::gamecore::nowLoadingHokoraBack;
inline constexpr std::uintptr_t kNowLoadingState = cell::gamecore::nowLoadingState;

enum NowLoadingPhase : std::int32_t {    // guess
    kNowLoadingPhaseInit = 0,            // guess
    kNowLoadingPhaseStartRequest = 1,    // guess
    kNowLoadingPhaseStart = 2,           // guess
    kNowLoadingPhaseLoopRequest = 3,     // guess
    kNowLoadingPhaseLoop = 4,            // guess
    kNowLoadingPhaseLoopEndRequest = 5,  // guess
    kNowLoadingPhaseLoopEnd = 6,         // guess
    kNowLoadingPhaseEndRequest = 7,      // guess
    kNowLoadingPhaseEnd = 8,             // guess
    kNowLoadingPhaseDone = 9,            // guess
};

// Exact port of nowLoadingEffectLwsScript (RETAIL GAMECORE 0x401626A0), unnamed FUN_401626a0
// Name invented: not in the binary
// The script of each of the three effect LWS: advances the sequence state as its animation ends.
inline void nowLoadingEffectLwsScript() {
    int32_t* const state = reinterpret_cast<int32_t*>(kNowLoadingState);
    auto* const gc = gcGlobal();
    const int64_t self = static_cast<int64_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread()));
    for (;;) {
        const uint32_t cam =
            static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(::gamecore::get_main_cameraman_camera_obj()));
        const float delta = gc->systemDelta;
        const float deltaInv = gc->systemDeltaInv;
        switch (static_cast<uint32_t>(*state)) {  // table at 0x4022FD30
        case kNowLoadingPhaseStartRequest:
        case kNowLoadingPhaseStart:
            if (::manager::ExecObjectAnimation(self, cam, delta, deltaInv) != 0) {
                *state = kNowLoadingPhaseLoopRequest;
                return;
            }
            break;
        case kNowLoadingPhaseLoopRequest:
        case kNowLoadingPhaseLoop:
            ::manager::ExecObjectAnimation(self, cam, delta, deltaInv);
            break;
        case kNowLoadingPhaseLoopEndRequest:
        case kNowLoadingPhaseLoopEnd:
            if (::manager::ExecObjectAnimation(self, cam, delta, deltaInv) != 0) {
                if (*reinterpret_cast<const int32_t*>(kNowLoadingHokoraBack) != 0)
                    ::gamecore::fadeOut(2.0f, 0, 0);  // 4016275c
                *state = kNowLoadingPhaseEndRequest;
                return;
            }
            break;
        case kNowLoadingPhaseEndRequest:
        case kNowLoadingPhaseEnd:
            if (::manager::ExecObjectAnimation(self, cam, delta, deltaInv) != 0) {
                *state = kNowLoadingPhaseDone;
                return;
            }
            break;
        default:
            break;
        }
        ::kernel::isysSleepSubThread();  // 40162788
    }
}

// Exact port of nowLoadingEffectTask (RETAIL GAMECORE 0x401627B8), unnamed FUN_401627b8
// Name invented: not in the binary
// a0: the request word (0x4022FD98) whose non-zero value ends the loop phase (state 4 -> 5).
inline void nowLoadingEffectTask(const int32_t* request) {
    auto* const gc = gcGlobal();
    int32_t* const state = reinterpret_cast<int32_t*>(kNowLoadingState);
    int32_t* const id = reinterpret_cast<int32_t*>(kNowLoadingId);
    uint32_t* const lws = &nowLoadingLws();  // .bss+0x7468
    const uint32_t self = static_cast<uint32_t>(::kernel::isysGetThisSubThread());
    void* const mop = ::manager::texSearchMopByName(::kernel::ps2mem::ps2ptr<const char>(
        static_cast<std::uint32_t>(cell::gamecore::strLoadBossWorm)));  // "load_boss_worm"
    float texTime = gc->systemTime;
    if (*reinterpret_cast<const int32_t*>(kNowLoadingBuilt) == 0) {
        const char* const defs[3] = {"ScriptAnimationObjDef_LOAD_EFF_START", "ScriptAnimationObjDef_LOAD_EFF_LOOP",
                                     "ScriptAnimationObjDef_LOAD_EFF_END"};
        for (int i = 0; i < 3; ++i)
            lws[i] = ::gamecore::_SCRSetupLWSSetScriptSetStackSize(
                ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport(defs[i])), 0,
                cell::kernel::ZeroPoint /* ZeroPoint */, cell::kernel::IdentityQuaternion /* IdentityQuaternion */,
                self,
                ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::nowLoadingEffectLwsScript),
                6144);
    }
    for (int i = 0; i < 3; ++i)
        _SCRStartLWSIgnorePause(lws[i], -1, 1, 0);  // 401628d0..fc
    *state = kNowLoadingPhaseInit;
    if (*id == 0)
        return;
    do {
        if (gc->pauseGame != 0)
            texTime = ::manager::texAnimationOne(
                static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(mop))), texTime,
                gc->systemDelta);                 // 40162928
        switch (static_cast<uint32_t>(*state)) {  // table at 0x4022FD70
        case kNowLoadingPhaseInit:
            *state = kNowLoadingPhaseStartRequest;
            break;
        case kNowLoadingPhaseStartRequest:
            _SCRStartLWSIgnorePause(lws[0], -1, 3, 0);
            *state = kNowLoadingPhaseStart;
            break;
        case kNowLoadingPhaseLoopRequest:
            _SCRStartLWSIgnorePause(lws[1], -1, 5, 0);
            *state = kNowLoadingPhaseLoop;
            if (request != nullptr && *request != 0)
                *state = kNowLoadingPhaseLoopEndRequest;
            break;
        case kNowLoadingPhaseLoop:
            if (request != nullptr && *request != 0)
                *state = kNowLoadingPhaseLoopEndRequest;
            break;
        case kNowLoadingPhaseLoopEndRequest:
            _SCRStartLWSIgnorePause(lws[1], -1, 3, 0);
            *state = kNowLoadingPhaseLoopEnd;
            break;
        case kNowLoadingPhaseEndRequest:
            _SCRStartLWSIgnorePause(lws[2], -1, 3, 0);
            *state = kNowLoadingPhaseEnd;
            break;
        case kNowLoadingPhaseDone:
            *id = 0;
            break;
        default:
            break;
        }
        ::gamecore::scrRun();
    } while (*id != 0);
}

// Exact port of inInNowLoadingEffect (RETAIL GAMECORE 0x40162B78)
// UPGRADED: mods -- inInNowLoadingEffect is hookable
inline int32_t inInNowLoadingEffect() {
    AOM_MOD_HOOK(inInNowLoadingEffect);
    return nowLoadingId();
}

// Exact port of setNowLoadingEffectDisplayFlagHokoraBack (RETAIL GAMECORE 0x40162B88).
// UPGRADED: mods -- setNowLoadingEffectDisplayFlagHokoraBack is hookable
// The display-flag and current-id stores sit in branch delay slots (0x40162BBC, 0x40162BC4), so
// they run on the early-return paths too. a1 is never written: the incoming a1 is the parent.
inline void setNowLoadingEffectDisplayFlagHokoraBack(int32_t newObjId, int32_t parent, int32_t waitForComplete) {
    AOM_MOD_HOOK(setNowLoadingEffectDisplayFlagHokoraBack, newObjId, parent, waitForComplete);
    int32_t* const currentObjId = &nowLoadingId();
    int32_t* const progress = &nowLoadingState();
    const int32_t current = *currentObjId;
    nowLoadingHokoraBack() = 1;  // 40162bbc (delay slot)
    if (current == newObjId)
        return;                // 40162bb8
    *currentObjId = newObjId;  // 40162bc4 (delay slot)
    if (newObjId == 0)
        return;                        // 40162bc0
    nowLoadingBuilt() = 0;             // 40162bf8
    *progress = kNowLoadingPhaseInit;  // 40162c00 (delay slot)
    // a2 = &rootPtn: retail 0x40034E48 is rootPtn 0x40034E18 plus the retail DATA-import skew.
    ::gamecore::gcCreateScriptObj(
        ::kernel::ps2mem::ps2ptr<void>(
            ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::nowLoadingEffectTask)),
        reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(parent))),
        static_cast<int>(::kernel::rootPtn), 0x1200, 0, 8,
        ::kernel::ps2mem::ps2ptr<void>(
            static_cast<std::uint32_t>(cell::gamecore::strStDrawNowLoadingEffect)));  // 40162bfc
    if (waitForComplete == 0)
        return;              // 40162c04
    while (*progress < 4) {  // 40162c0c..40162c30
        ::gamecore::scrRun();
    }
}
