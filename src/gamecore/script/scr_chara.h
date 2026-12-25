#pragma once

#include "../ios/isys_accessors.h"

#include <cstdint>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls

namespace manager {
void* CreateScriptAnimationSequence(uint8_t* seqParams);
inline uint32_t ExecObjectAnimation(int64_t obj, uint32_t param2, float f12, float f13);
}

namespace gamecore {

// Forward declarations
extern std::int32_t getGameHardMode();
inline void MotSpdCtrl_Init(char* motWork, int32_t configPtr);  // 0x401581B8
extern int backStageGetBossSaveArea();
bool backStageGobjCheckEntry(int32_t objPtr, int32_t checkBoss);
struct FadeParam;
inline void initFadeParam(FadeParam& fp, float initialValue);  // 0x40112038
// REAL ABI (retail 0x4014D538): (partition, count, f12..f17). Canonical body in
// effects/blood_effect.h.
extern int effect_blood_init(int a0_partition, int a1_count, float f12, float f13, float f14, float f15, float f16,
                             float f17);
inline void effectClearDamageWork();  // 0x40148010
extern void init_weakpoint_effect();
extern void initLayoutCharObj(int* bossWork, std::int32_t checkEntry);
extern void bosslifebar_resethp(float maxHP, float currentHP);
extern void bosslifebar_sethp(float hp);  // f12, not a0 -- preview 0x401AAA08 `c.eq.s f12,f0`
extern void end_weakpoint_effect();
extern void* get_main_cameraman_camera_obj();  // Get main camera object
extern float& gcGameTime;                      // Global time value
extern uint32_t gcGameDelta;                   // Global parameter 1
extern void resetAttackPower();                // Reset attack power calculation state

// --- Bird AI Functions ---

extern void setAttainmentPosAndDir(intptr_t pathInfo, const void* pos, const void* dir);

// --- Character Motion Control Functions ---

// Exact port of _SCRSetupLWSSetScriptSetStackSize (RETAIL GAMECORE 0x401429B0):
// UPGRADED: mods -- _SCRSetupLWSSetScriptSetStackSize is hookable
//   Builds an LWS descriptor on the stack with the provided arguments (a0-a3 + t0-t2),
//   sets followCollisionSurface (+0x24) to 1, and calls CreateScriptAnimationSequence.
inline uint32_t _SCRSetupLWSSetScriptSetStackSize(uint32_t p1, uint32_t p2, uint32_t p3, uint32_t p4, uint32_t p5,
                                                  uint32_t p6, uint32_t p7) {
    AOM_MOD_HOOK(_SCRSetupLWSSetScriptSetStackSize, p1, p2, p3, p4, p5, p6, p7);
    struct LWSDesc {
        uint32_t animDefSegElement;
        uint32_t partition;
        uint32_t geometryPointer;
        uint32_t offsetPosPtr;
        uint32_t quatPtr;
        uint32_t scalePtr;
        uint32_t parentObj;
        uint32_t threadEntry;
        uint32_t playWorkArg;
        uint32_t followCollisionSurface;
        uint32_t stackSize;
    } desc;

    desc.animDefSegElement = p1;
    desc.partition = ::kernel::rootPtn;
    desc.geometryPointer = p2;
    desc.offsetPosPtr = p3;
    desc.quatPtr = p4;
    desc.scalePtr = 0;
    desc.parentObj = p5;
    desc.threadEntry = p6;
    desc.playWorkArg = 0;
    desc.followCollisionSurface = 1;
    desc.stackSize = p7;

    return static_cast<uint32_t>(  // 401429f0 jal: its v0 is the return value
        reinterpret_cast<uintptr_t>(::manager::CreateScriptAnimationSequence(reinterpret_cast<uint8_t*>(&desc))));
}

// Exact port of _SCRSetupLWSIgnorePauseSetStackSize (RETAIL GAMECORE 0x401428F0):
// UPGRADED: mods -- _SCRSetupLWSIgnorePauseSetStackSize is hookable
//   Like _SCRSetupLWSSetScriptSetStackSize but sets threadEntry to 0x40143a88
//   and takes 6 args (a0-a3 + t0-t1).
inline uint32_t _SCRSetupLWSIgnorePauseSetStackSize(uint32_t p1, uint32_t p2, uint32_t p3, uint32_t p4, uint32_t p5,
                                                    uint32_t p6) {
    AOM_MOD_HOOK(_SCRSetupLWSIgnorePauseSetStackSize, p1, p2, p3, p4, p5, p6);
    struct LWSDesc {
        uint32_t animDefSegElement;
        uint32_t partition;
        uint32_t geometryPointer;
        uint32_t offsetPosPtr;
        uint32_t quatPtr;
        uint32_t scalePtr;
        uint32_t parentObj;
        uint32_t threadEntry;
        uint32_t playWorkArg;
        uint32_t followCollisionSurface;
        uint32_t stackSize;
    } desc;

    desc.animDefSegElement = p1;
    desc.partition = ::kernel::rootPtn;
    desc.geometryPointer = p2;
    desc.offsetPosPtr = p3;
    desc.quatPtr = p4;
    desc.scalePtr = 0;
    desc.parentObj = p5;
    desc.threadEntry = ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::lwsIgnorePauseScript);
    desc.playWorkArg = 0;
    desc.followCollisionSurface = 1;
    desc.stackSize = p6;

    return static_cast<uint32_t>(
        reinterpret_cast<uintptr_t>(::manager::CreateScriptAnimationSequence(reinterpret_cast<uint8_t*>(&desc))));
}

// Exact port of _SCRSetupLWSIgnorePause (RETAIL GAMECORE 0x40142950):
// UPGRADED: mods -- _SCRSetupLWSIgnorePause is hookable
//   Like _SCRSetupLWSIgnorePauseSetStackSize but sets followCollisionSurface=1, stackSize=-1,
//   taking 5 args (a0-a3 + t0).
inline uint32_t _SCRSetupLWSIgnorePause(uint32_t p1, uint32_t p2, uint32_t p3, uint32_t p4, uint32_t p5) {
    AOM_MOD_HOOK(_SCRSetupLWSIgnorePause, p1, p2, p3, p4, p5);
    struct LWSDesc {
        uint32_t animDefSegElement;
        uint32_t partition;
        uint32_t geometryPointer;
        uint32_t offsetPosPtr;
        uint32_t quatPtr;
        uint32_t scalePtr;
        uint32_t parentObj;
        uint32_t threadEntry;
        uint32_t playWorkArg;
        uint32_t followCollisionSurface;
        uint32_t stackSize;
    } desc;

    desc.animDefSegElement = p1;
    desc.partition = ::kernel::rootPtn;
    desc.geometryPointer = p2;
    desc.offsetPosPtr = p3;
    desc.quatPtr = p4;
    desc.scalePtr = 0;
    desc.parentObj = p5;
    desc.threadEntry = ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::lwsIgnorePauseScript);
    desc.playWorkArg = 0;
    desc.followCollisionSurface = 1;
    desc.stackSize = 0xFFFFFFFF;

    return static_cast<uint32_t>(
        reinterpret_cast<uintptr_t>(::manager::CreateScriptAnimationSequence(reinterpret_cast<uint8_t*>(&desc))));
}

inline void* get_main_cameraman_camera_obj();  // camera/cameraman_manager.h

// Exact port of lwsIgnorePauseScript (RETAIL GAMECORE 0x40143A88)
// Name invented: not in the binary
// UPGRADED: mods -- lwsIgnorePauseScript is hookable
// The script both _SCRSetupLWSIgnorePause* give the sequence: it steps the animation itself, so it plays while paused.
inline void lwsIgnorePauseScript() {
    AOM_MOD_HOOK(lwsIgnorePauseScript);
    const std::int64_t self = static_cast<std::int64_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread()));
    while (::manager::ExecObjectAnimation(
               self, static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(get_main_cameraman_camera_obj())),
               gcGlobal()->systemDelta, gcGlobal()->systemDeltaInv) == 0)
        ::kernel::isysSleepSubThread();
}

// --- Effect Damage Work ---

extern uint32_t& g_effectDamageWork;  // GAMECORE .bss 0x402160BC

// Exact port of SCRConditionHardMode (RETAIL GAMECORE 0x40220938)
// UPGRADED: mods -- SCRConditionHardMode is hookable
inline int SCRConditionHardMode() {
    AOM_MOD_HOOK(SCRConditionHardMode);
    return getGameHardMode();
}

}  // namespace gamecore

#include "../nico/nico_common.h"
#include "scr_func.h"
#include "scr_get.h"
#include "scr_get_collision.h"
#include "scr_request_damage_reaction.h"
#include "../nico/nico_boxtest.h"
#include "../boss/scr_exec_boss_post_process.h"
#include "scr_chara_cmds.h"
#include "scr_play_lws.h"
#include "scr_set.h"
#include "../effects/blood_effect.h"
#include "../debug/debug_disp_type_accessors.h"

#include "../boss/boss_common.h"

#include "../boss/bird.h"

#include "../boss/evis.h"
// === end transitional wrapper ===
