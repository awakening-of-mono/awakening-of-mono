#pragma once
#include "game_util_decls.h"
#include "../effects/death_tentacle_work_struct.h"
#include "look_at_vs_offset_struct.h"

namespace gamecore {

// Exact port of GAMEUTIL_cleanup_object_array (PREVIEW GAMECORE 0x40144AE8)
// Name invented: not in the binary
// UPGRADED: mods -- GAMEUTIL_cleanup_object_array is hookable
inline void GAMEUTIL_cleanup_object_array(void* context, uint8_t* objectArrayRaw) {
    AOM_MOD_HOOK(GAMEUTIL_cleanup_object_array, context, objectArrayRaw);
    ::gamecore::DeathTentacleNodeWork* const objectArray =
        reinterpret_cast<::gamecore::DeathTentacleNodeWork*>(objectArrayRaw);
    int32_t count = objectArray->owner->segmentMeshCount;

    if (count > 0) {
        int32_t* objects = &objectArray->segmentMeshes[0];
        for (int i = 0; i < count; i++) {
            if (objects[i] != 0) {
                ::manager::meshObjectFree(objects[i]);
                count = objectArray->owner->segmentMeshCount;
            }
        }
    }
}

// Exact port of GAMEUTIL_reset_look_at_vs_offset (PREVIEW GAMECORE 0x401095A8):
// UPGRADED: mods -- GAMEUTIL_reset_look_at_vs_offset is hookable
inline void GAMEUTIL_reset_look_at_vs_offset(float* param) {
    AOM_MOD_HOOK(GAMEUTIL_reset_look_at_vs_offset, param);
    LookAtVsOffset* const work = reinterpret_cast<LookAtVsOffset*>(param);
    bool condition;

    if (work->angle == 0.0f) {
        condition = false;
    } else {
        float product = work->angle * 0.0f;
        condition = (product > 0.0f);  // NaN/Inf detection
    }

    if (condition) {
        work->signChanged = 1;
    } else {
        work->signChanged = 0;
    }

    work->angle = 0.0f;
    work->dirRatio = 1.0f;
    work->aimLength = 0.0f;
    work->lookAngle = 0.0f;
    work->sideChangeOn = 0;

    ::manager::GAMEUTIL_reset_interp_ratio_cntrl(reinterpret_cast<int32_t*>(&work->ratioCntrl));

    // Tail call
    ::manager::GAMEUTIL_set_param_interp_ratio_cntrl(reinterpret_cast<uint8_t*>(&work->ratioCntrl), 0.0f, 1.0f);
}

inline void aom_coopCollisionFrame();  // link/bridges/coop_collision.h
inline void aom_coopPillionFrame();    // link/bridges/coop_pillion.h

// Exact port of gameMainLoop (PREVIEW GAMECORE 0x4010AA10)
// Name invented: not in the binary
// UPGRADED: coop -- the riders of one horse are told apart, a driver and a passenger
// UPGRADED: coop -- the two Wanders and the two horses are pushed apart after every character has moved
// UPGRADED: mods -- gameMainLoop is hookable
[[noreturn]] inline void gameMainLoop() {
    AOM_MOD_HOOK(gameMainLoop);
    // Timer cell 0x40209078 (gcGlobalVar+0x78, reloc), 64-bit `sd`.
    while (true) {
        gcGlobal()->mainTaskTick = static_cast<uint64_t>(::kernel::platform::iosGetTCountExtension());
        aom_coopPillionFrame();
        aom_coopCollisionFrame();
        ::gamecore::scrRun();  // NICO script VM tick
    }
}

// Exact port of updateGlobalTimestamp (PREVIEW GAMECORE 0x4010B9F8)
// Name invented: not in the binary
// UPGRADED: mods -- updateGlobalTimestamp is hookable
inline void updateGlobalTimestamp() {
    AOM_MOD_HOOK(updateGlobalTimestamp);
    // *(gcGlobalVar+0x20) = *(0x402093B0)  (frame-start stamp captured pre-call)
    gcGlobal()->gpTaskStartTick = globalTimestamp();
    // *(gcGlobalVar+0x28) = now
    gcGlobal()->gpTaskEndTick = static_cast<uint64_t>(::kernel::platform::iosGetTCountExtension());
    // (*gpfinishctr)++
    ++*::kernel::ps2mem::ps2ptr<uint64_t>(static_cast<std::uint32_t>(cell::gamecore::gpfinishctr));
}

// Exact port of storeCurrentClock (PREVIEW GAMECORE 0x4010BA48)
// Name invented: not in the binary
// UPGRADED: mods -- storeCurrentClock is hookable
inline void storeCurrentClock() {
    AOM_MOD_HOOK(storeCurrentClock);
    globalTimestamp() =
        static_cast<uint64_t>(::kernel::platform::iosGetTCountExtension());
}

// Exact port of initScriptAndPauseGame (PREVIEW GAMECORE 0x40115B60)
// Name invented: not in the binary
// UPGRADED: mods -- initScriptAndPauseGame is hookable
inline void initScriptAndPauseGame() {
    AOM_MOD_HOOK(initScriptAndPauseGame);
    // ::kernel:: fully qualified: some gamecore fragments open `namespace kernel` inside `namespace gamecore`.
    int32_t thread = ::kernel::isysGetThisSubThread();
    ::gamecore::scrInit(
        ::kernel::ps2mem::ps2ptr<void>(static_cast<uint32_t>(thread)));  // 40115b70 jal 0x401874e8, a0 = v0
    PauseGame(1);
}

// Exact port of initScriptAndReleaseGameTwin (PREVIEW GAMECORE 0x40115BD8)
// Name invented: not in the binary
// UPGRADED: mods -- initScriptAndReleaseGameTwin is hookable
inline void initScriptAndReleaseGameTwin() {
    AOM_MOD_HOOK(initScriptAndReleaseGameTwin);
    int32_t thread = ::kernel::isysGetThisSubThread();
    ::gamecore::scrInit(
        ::kernel::ps2mem::ps2ptr<void>(static_cast<uint32_t>(thread)));  // 40115be8 jal 0x401874e8, a0 = v0
    ReleaseGame(1);
}

// Exact port of initScriptAndPauseGameTwin (PREVIEW GAMECORE 0x40115BB0)
// Name invented: not in the binary
// UPGRADED: mods -- initScriptAndPauseGameTwin is hookable
// the SECOND pause entry point.
//   Byte-identical twin of initScriptAndPauseGame (0x40115B60): a distinct PS2 entry point, not a duplicate port.
//   No symbol table names 0x40115BB0, so the address-suffix name is used.
inline void initScriptAndPauseGameTwin() {
    AOM_MOD_HOOK(initScriptAndPauseGameTwin);
    int32_t thread = ::kernel::isysGetThisSubThread();
    ::gamecore::scrInit(
        ::kernel::ps2mem::ps2ptr<void>(static_cast<uint32_t>(thread)));  // 40115bc0 jal 0x401874e8, a0 = v0
    PauseGame(1);
}

// Exact port of select_closer_value (PREVIEW GAMECORE 0x401C34C0)
// (file-local; no export for this address in the PREVIEW GAMECORE
// Name invented: not in the binary
// UPGRADED: mods -- select_closer_value is hookable
inline float select_closer_value(float val1, float val2, float ref, const int32_t* mode) {
    AOM_MOD_HOOK(select_closer_value, val1, val2, ref, mode);
    float dist1, dist2;
    if (*mode == 0) {
        dist1 = ::manager::GAMEUTIL_get_difference_yaw_and_yaw(ref, val1);
        dist2 = ::manager::GAMEUTIL_get_difference_yaw_and_yaw(ref, val2);
    } else {
        dist1 = ::manager::GAMEUTIL_get_difference_pitch_and_pitch(ref, val1);
        dist2 = ::manager::GAMEUTIL_get_difference_pitch_and_pitch(ref, val2);
    }
    return (dist1 < dist2) ? val1 : val2;
}

// Exact port of update_direction_state (PREVIEW GAMECORE 0x401C3558)
// (file-local; no export for this address in the PREVIEW GAMECORE
// Name invented: not in the binary
// UPGRADED: mods -- update_direction_state is hookable
inline void update_direction_state(float val1, float val2, int32_t* work, bool forceUpdate) {
    AOM_MOD_HOOK(update_direction_state, val1, val2, work, forceUpdate);
    if (work[0] == 1 || work[4] == 1) {
        work[1] = 1;
    } else if (work[1] == 1 || forceUpdate) {
        // 0x3f800000 = 1.0f
        int32_t result = ::manager::GAMEUTIL_inc_or_dec_for_near_to_aim_yaw(val1, 1.0f, val2, nullptr);
        if (result == 1) {
            work[1] = 2;
        } else if (result == -1) {
            work[1] = 3;
        } else {
            work[1] = 0;
        }
    }
}

// Exact port of getPlayerAliveInPauseFlag (PREVIEW GAMECORE 0x4010A8A8)
// UPGRADED: mods -- getPlayerAliveInPauseFlag is hookable
//   Returns gcGlobalVar + 0x388 (retail 0x4010B2F0 adds the same offset to its own base).
inline void* getPlayerAliveInPauseFlag() {
    AOM_MOD_HOOK(getPlayerAliveInPauseFlag);
    return ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(cell::gamecore::playerAliveInPauseFlag));
}
}  // namespace gamecore
