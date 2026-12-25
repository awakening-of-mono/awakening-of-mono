#pragma once
#include "boss_demo_decls.h"
#include "../../manager/character/character_class_struct.h"
#include "../script/scr_data_ctrl_work_struct.h"

namespace gamecore {
inline std::intptr_t CheckSCRCharaAIWorkPtr(void* obj);  // script/scr_condition.h
extern SCRDataCtrlWork* getSCRDataCtrlWork(void* obj);
}

// Exact port of SCRConditionBossDeathLoopMotion (RETAIL GAMECORE 0x40220D20)
// UPGRADED: mods -- SCRConditionBossDeathLoopMotion is hookable
inline int32_t SCRConditionBossDeathLoopMotion() {
    AOM_MOD_HOOK(SCRConditionBossDeathLoopMotion);
    // 0x40220D20/0x40220D38: retail gcGlobalVar+0x2B8 (reloc truetarget) — see the note above.
    void* bossObj = reinterpret_cast<void*>(static_cast<uintptr_t>(::gamecore::SCRGetFirstObj(
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->bossGroup)))));

    if (bossObj == nullptr) {
        return 0;
    }

    // Check if boss is in death state
    int32_t isInDeathState = ::gamecore::CheckSCRCharaAIWorkPtr(bossObj);
    if (!isInDeathState) {
        return 0;
    }

    // Get entity from boss object
    ::gamecore::SCRDataCtrlWork* entity = ::gamecore::getSCRDataCtrlWork(bossObj);

    ::manager::AnimationClass* const animClass = ::kernel::ps2mem::ps2ptr<::manager::AnimationClass>(
        reinterpret_cast<uintptr_t>(::manager::GetAnimationClass(static_cast<uint8_t*>(bossObj))));
    int32_t currentMotionID = static_cast<int32_t>(animClass->curAnimation.addr);  // lw v1,0(v0)

    // Get expected death loop motion ID from entity offset 0x4160
    int32_t deathLoopMotionID = entity->deathLoopMotion;

    // Return 1 if current motion matches death loop motion, 0 otherwise
    return (currentMotionID == deathLoopMotionID) ? 1 : 0;
}

// Exact port of SCRConditionBossDeathStartMotion (RETAIL GAMECORE 0x40220C90)
// UPGRADED: mods -- SCRConditionBossDeathStartMotion is hookable
inline int32_t SCRConditionBossDeathStartMotion() {
    AOM_MOD_HOOK(SCRConditionBossDeathStartMotion);
    // 0x40220C90/0x40220CA8: retail gcGlobalVar+0x2B8 (reloc truetarget).
    void* bossObj = reinterpret_cast<void*>(static_cast<uintptr_t>(::gamecore::SCRGetFirstObj(
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->bossGroup)))));

    if (bossObj == nullptr) {
        return 0;
    }

    // Check if boss is in death state
    int32_t isInDeathState = ::gamecore::CheckSCRCharaAIWorkPtr(bossObj);
    if (!isInDeathState) {
        return 0;
    }

    // Get entity from boss object
    ::gamecore::SCRDataCtrlWork* entity = ::gamecore::getSCRDataCtrlWork(bossObj);

    // Get route info
    ::manager::CharacterClass* route =
        ::manager::GetCharacterClass(reinterpret_cast<uint8_t*>(bossObj));  // jal 0x00045e38
    int32_t routeField = static_cast<int32_t>(route->controlMode);          // lw v1,1872(v0)

    // Get expected death start motion ID from entity offset 0x4170
    int32_t deathStartMotionID = entity->deathStartMotion;

    // First check: route field must match death start motion
    if (routeField != deathStartMotionID) {
        return 0;
    }

    ::manager::AnimationClass* const animClass = ::kernel::ps2mem::ps2ptr<::manager::AnimationClass>(
        reinterpret_cast<uintptr_t>(::manager::GetAnimationClass(static_cast<uint8_t*>(bossObj))));
    int32_t currentMotionID = static_cast<int32_t>(animClass->curAnimation.addr);

    // Get death loop motion ID from entity offset 0x4160
    int32_t deathLoopMotionID = entity->deathLoopMotion;

    // Return 1 if current motion matches death loop motion, 0 otherwise
    return (currentMotionID == deathLoopMotionID) ? 1 : 0;
}

// Exact port of getWeakGlowTime (PREVIEW GAMECORE 0x401480B8)
// UPGRADED: mods -- getWeakGlowTime is hookable
inline void* getWeakGlowTime() {
    AOM_MOD_HOOK(getWeakGlowTime);
    return reinterpret_cast<void*>(&weakGlowTime());
}
