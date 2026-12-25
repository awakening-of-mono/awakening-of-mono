#pragma once
#include "../../debug/debug_hooks_backend.h"
#include <cstdint>
#include <cstring>
#include "gcmaingp_task_decl.h"
#include "../../kernel/math/ios_math_constants.h"  // IdentityQuaternion and other unit vectors
#include "../../manager/character/character_class_struct.h"
#include "../script/character_work_struct.h"
#include "../../manager/character/script_class_header_struct.h"

// MANAGER 0x40242D00, body in manager/character/character_obj_config.h.
namespace manager {
inline void SetCharacterObjControlCallBackFunc(uint8_t* obj, uint32_t funcPtr);
inline void SetCharacterObjAfterMotOrientCallBackFunc(uint8_t* obj, uint32_t funcPtr);
struct DoubleSpringInterpCntrl;
inline void constructor_double_spring_interp_cntrl(float epsilon, float* ctrl);
inline void set_param_double_spring_interp_common(float springK_A, float maxSpeed_A, float springK_B, float maxSpeed_B,
                                                  float* params);
inline float* reset_double_spring_interp_cntrl(DoubleSpringInterpCntrl* ctrl, float val);
}
// MANAGER 0x40243850, body in the same file.
namespace manager {
inline void SetCharacterObjParentPlaneDiscontinuousJudgeFunc(uint32_t charObj, uint32_t func);
inline void SetCharacterObjParentPointXZFitGpChangeJudgeFunc(std::uint8_t* charObj, std::uint32_t func,
                                                             std::uint8_t flag);  // MANAGER 0x40243880
struct MotionIkInterest;
inline void constructor_motion_ik_interest(::manager::MotionIkInterest* ik);  // MANAGER 0x4023B238
}
namespace gamecore::weaponfx_re {
inline std::int32_t SCRSetupWeaponPlayer(std::int32_t playerObj, std::uint32_t weaponId);  // 0x401B4390
}

namespace gamecore {

uintptr_t getEditWorkInitData(uint32_t obj);
void SetScriptCharacterObjReleaseCallBackFunc(void* ctx, void* data, void* work);
inline float getPlayerMaxHp();         // 0x4011B4A8
inline float getPlayerMaxGrip();       // 0x4011B748
inline void setPlayerHp(float hp);     // 0x4011B2C8
inline void setPlayerGrip(float val);  // 0x4011B5E8, player/player_vitals.h
void initPowerWork();
void ColCont_Reset(char* p);
void ColCont2_Init(ColCont2* p);
void constructor_nico_sight_on(::gamecore::SightOnWork* work);
inline void SCRPlayerGetWeapon(std::int32_t weaponId);  // 0x401707B0

// Exact port of initializePlayerState (RETAIL GAMECORE 0x40176710)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4016E828 -- installs the +0xCC0 hide and +0x9BC after-motion-orient callbacks, a double-spring interp at +0x470, the complete-alert flags; no grip reset to 100
// UPGRADED: mods -- initializePlayerState is hookable
inline void initializePlayerState(int workAddr) {
    AOM_MOD_HOOK(initializePlayerState, workAddr);
    ::gamecore::PlayerWork* const work =
        ::kernel::ps2mem::ps2ptr<::gamecore::PlayerWork>(static_cast<std::uint32_t>(workAddr));
    namespace fn = ::kernel::name_registry::fn;
    using ::kernel::name_registry::handleOf;
    const uint32_t obj = static_cast<uint32_t>(::kernel::isysGetThisSubThread());
    uint8_t* const objp = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(obj));

    setPlayerHp(getPlayerMaxHp());
    setPlayerGrip(getPlayerMaxGrip());

    work->arrowInfo = 0;
    work->lwsEnd2 = 1;
    work->lwsEnd = 1;
    work->lwsHold = 0;
    work->lwsHold2 = 0;
    work->lwsHandle = 0;
    work->lwsHandle2 = 0;
    work->weaponType = 1;
    work->weaponSet = 1;
    work->weaponChangeIconMax = 0;

    work->weaponObj.addr =
        static_cast<uint32_t>(::gamecore::weaponfx_re::SCRSetupWeaponPlayer(static_cast<std::int32_t>(obj), 1u));

    ::manager::SetCharacterObjParentPointXZFitGpChangeJudgeFunc(
        objp, handleOf(fn::gamecore::playerXZFitGpChangeJudgeFunc), 2);
    ::manager::SetCharacterObjParentPlaneDiscontinuousJudgeFunc(obj,
                                                                handleOf(fn::gamecore::isCollisionAttrKind1OrBit2));

    ::manager::CharacterClass* const cc = ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(obj));
    cc->hideFunc = handleOf(fn::gamecore::nico_hydePlayerByNearClip);

    work->weaponRayHit = 0;
    work->weaponHitAttr = 0;
    reinterpret_cast<uint32_t&>(work->avoidTimer) = 0;
    reinterpret_cast<uint32_t&>(work->damageTimer) = 0;
    work->unused_144 = 0;
    work->itemCurrent = 0;
    work->itemPrevious = 0;
    work->torchObj.addr = 0;
    reinterpret_cast<uint32_t&>(work->damageCooldown) = 0;
    work->damageCooldownArmed = 0;
    work->actionDamageFlag = 0;
    reinterpret_cast<uint32_t&>(work->gripDamage) = 0;
    work->deathLatched = 0;

    reinterpret_cast<uint32_t&>(dispCompleteAlertHard()) = 0;                    // dispCompleteAlertHard
    *::kernel::ps2mem::ps2ptr<uint32_t>(cell::gamecore::playerEnableDeath) = 1;  // playerEnableDeath
    reinterpret_cast<uint32_t&>(dispCompleteAlertNormal()) = 0;                  // dispCompleteAlertNormal

    work->lwsEnd = 0;
    work->lwsEnd2 = 0;
    initWeapon();
    SCRPlayerGetWeapon(1);

    uint8_t* const sc = ::manager::GetScriptClass(::kernel::ps2mem::ps2ptr<uint8_t>(obj));
    const uint32_t editInit = static_cast<uint32_t>(
        getEditWorkInitData(reinterpret_cast<const ::manager::ScriptClassHeader*>(sc)->editWorkDef));
    AOM_DBG_ERR("[player1] initializePlayerState: scriptClass=0x%08x "
                "editWorkRes(*+0x40)=0x%08x -> pd(aiwork+0x124)=0x%08x\n",
                static_cast<uint32_t>(reinterpret_cast<uintptr_t>(sc)),
                reinterpret_cast<const ::manager::ScriptClassHeader*>(sc)->editWorkDef, editInit);
    work->player1State = 0;
    work->editWorkInitData.addr = editInit;

    constructor_nico_sight_on(&work->sightOn190);

    float* const spring = reinterpret_cast<float*>(&work->sightAimSpring[0]);
    ::manager::constructor_double_spring_interp_cntrl(0.0001f, spring);  // 0x38D1B717
    ::manager::set_param_double_spring_interp_common(4.0f, -1.0f, 2.0f, -1.0f, spring);
    ::manager::reset_double_spring_interp_cntrl(reinterpret_cast<::manager::DoubleSpringInterpCntrl*>(spring), 1.0f);

    std::memcpy(work->attentionRot, IdentityQuaternion, 16);
    work->attentionHeadActFlag = 0;
    std::memcpy(work->attentionPos, ::ZeroPoint, 16);

    ::manager::constructor_motion_ik_interest(reinterpret_cast<::manager::MotionIkInterest*>(work->attentionHead));
    ::manager::constructor_motion_ik_interest(reinterpret_cast<::manager::MotionIkInterest*>(work->attentionChest));

    init_player_expression(obj);

    work->accumulateAttack = 0;
    DirectTurn_Reset(reinterpret_cast<char*>(&work->directTurn[0]));
    ColCont_Reset(reinterpret_cast<char*>(&work->colContDC0));
    ColCont2_Init(&work->colCont2DD0);

    SetScriptCharacterObjReleaseCallBackFunc(
        objp, reinterpret_cast<void*>(static_cast<uintptr_t>(handleOf(fn::gamecore::checkGeometryForProcessing2))),
        objp);

    work->pickUpObj.addr = 0;
    work->callHorse = 0;
    work->horseAutoControl = 0;
    work->unused_D94 = 0;
    work->prevWeaponTargetMarker = 0;
    work->weaponTargetMarker = 0;
    work->weaponCollisionBusy = 0;
    work->torchLwsEnd = 0;
    work->torchLit = 0;
    reinterpret_cast<uint32_t&>(work->torchStartTime) = 0;
    reinterpret_cast<uint32_t&>(work->torchDuration) = 0;
    work->torchExtinguished = 0;
    work->torchLwsHandle = 0;

    reinterpret_cast<uint32_t&>(playerAutoHorseCtrlOff()) = 0;
    initPowerWork();
    ::manager::SetCharacterObjControlCallBackFunc(objp, handleOf(fn::gamecore::processCharacterActionDamage));
    ::manager::SetCharacterObjAfterMotOrientCallBackFunc(objp,
                                                         handleOf(fn::gamecore::afterMotOrientWeaponSelectionChange));
    work->groundGeometry = 0;
    work->groundColAttr = 0;
}

inline void simpleExecCharaGeometry(int32_t obj);  // ai/ai_judge_predicates.h

// Exact port of execCharaGeometryOnSubStack (RETAIL GAMECORE 0x40194C10)
// Name invented: not in the binary
// Runs simpleExecCharaGeometry on the .bss stack at sect 11 + 0x17D40: saves sp in that cell, points
// sp at it, calls, and reloads sp. The sp swap is a CPU-register operation with no host form; the
// host body runs on the calling fiber's stack.
inline void execCharaGeometryOnSubStack() {
    simpleExecCharaGeometry(charaGeometryObj());
}

// Exact port of SCRSimpleExecCharaGeometry (RETAIL GAMECORE 0x40194770)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40187338 -- the body moved to simpleExecCharaGeometry, called through the sub-stack trampoline with the object in 0x4022D934
// UPGRADED: mods -- SCRSimpleExecCharaGeometry is hookable
inline void SCRSimpleExecCharaGeometry(uint64_t charaObj) {
    AOM_MOD_HOOK(SCRSimpleExecCharaGeometry, charaObj);
    int32_t* const cell = &charaGeometryObj();
    *cell = static_cast<int32_t>(static_cast<uint32_t>(charaObj));  // the jal's delay slot
    execCharaGeometryOnSubStack();
    *cell = 0;
}

}  // namespace gamecore
