#pragma once
#include "../script/scr_mode_status_struct.h"

#include <cstdint>
#include <cmath>
#include <cstring>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/math/ios_math.h"  // ::kernel::iosGetRandom (KERNEL 0x400117F8)
#include "../script/character_work_retail_layout.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "../script/scr_data_ctrl_work_struct.h"
#include "../../manager/character/script_class_struct.h"
#include "../../manager/character/script_class_header_struct.h"
#include "../../manager/character/script_class_header_struct.h"
#include "../../kernel/isys/sheet_header_struct.h"
#include "../../kernel/memory/ps2_memory.h"
#include "missile_work_struct.h"

namespace gamecore {

// Forward declarations for functions defined elsewhere
extern void* GetSCRCharaAIWorkPtr(void* obj);
extern void SCRSetupMissile1(uint64_t obj, float* pos, float* orient, int32_t type);

extern void SCRGetCharNodePos(void* out, uint64_t obj, void* nodeDef);

// Canonical extern declarations
extern int32_t DldSysUndefSymbol;

// Exact port of nico_setPlayerDemoAdditionClothCollisionEvisFloor (RETAIL GAMECORE 0x4017EE68)
// UPGRADED: mods -- nico_setPlayerDemoAdditionClothCollisionEvisFloor is hookable
inline void nico_setPlayerDemoAdditionClothCollisionEvisFloor() {
    AOM_MOD_HOOK(nico_setPlayerDemoAdditionClothCollisionEvisFloor);
    uint32_t collisionData =
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::demoClothEvisFloorCollision);

    fringeDemoCollision() = collisionData;
    mantleDemoCollisionPos() = collisionData;
    mantleDemoCollisionPosArg() = 0;
    mantleDemoCollisionNeg() = collisionData;
    mantleDemoCollisionNegArg() = 0;
    fringeDemoCollisionArg() = 0;
}

// Exact port of nico_setPlayerDemoAdditionClothCollisionLastBattleEvisFloor (RETAIL GAMECORE 0x4017EFA8)
// UPGRADED: mods -- nico_setPlayerDemoAdditionClothCollisionLastBattleEvisFloor is hookable
inline void nico_setPlayerDemoAdditionClothCollisionLastBattleEvisFloor() {
    AOM_MOD_HOOK(nico_setPlayerDemoAdditionClothCollisionLastBattleEvisFloor);
    uint32_t collisionData =
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::demoClothLastBattleEvisFloorCollision);

    fringeDemoCollision() = collisionData;
    mantleDemoCollisionPos() = collisionData;
    mantleDemoCollisionPosArg() = 0;
    mantleDemoCollisionNeg() = collisionData;
    mantleDemoCollisionNegArg() = 0;
    fringeDemoCollisionArg() = 0;
}

// Exact port of nico_setPlayerDemoAdditionClothCollisionLastBattleEvisFloor2 (RETAIL GAMECORE 0x4017EFE8)
// UPGRADED: mods -- nico_setPlayerDemoAdditionClothCollisionLastBattleEvisFloor2 is hookable
inline void nico_setPlayerDemoAdditionClothCollisionLastBattleEvisFloor2(int posArg) {
    AOM_MOD_HOOK(nico_setPlayerDemoAdditionClothCollisionLastBattleEvisFloor2, posArg);
    uint32_t collisionData1 = ::kernel::name_registry::handleOf(
        ::kernel::name_registry::fn::gamecore::demoClothLastBattleEvisFloor2FootCollision);
    uint32_t collisionData2 = ::kernel::name_registry::handleOf(
        ::kernel::name_registry::fn::gamecore::demoClothLastBattleEvisFloor2Collision);

    mantleDemoCollisionPos() = collisionData1;
    mantleDemoCollisionPosArg() = static_cast<uint32_t>(posArg);
    fringeDemoCollision() = collisionData2;
    mantleDemoCollisionNeg() = collisionData2;
    mantleDemoCollisionNegArg() = 0;
    fringeDemoCollisionArg() = 0;
}

// Exact port of nico_buddhaStart (RETAIL GAMECORE 0x4013EE60)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401395B0 -- character work size and tail; container tail offsets
// UPGRADED: mods -- nico_buddhaStart is hookable
inline void nico_buddhaStart() {
    AOM_MOD_HOOK(nico_buddhaStart);
    void* scriptContext = reinterpret_cast<void*>(
        static_cast<std::uintptr_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread())));

    int bossWorkSize = SCRGetSizeOfBossWork(scriptContext);
    void* bossMemory =
        reinterpret_cast<void*>(static_cast<uintptr_t>(static_cast<uint32_t>(::kernel::iosCreatePartition(
            ::kernel::rootPtn, static_cast<size_t>(bossWorkSize + sizeof(::gamecore::BuddhaWork) + 0x33)))));

    ::manager::ScriptCharacterClass* workPtr1 =
        ::manager::GetScriptCharacterClass(reinterpret_cast<uint8_t*>(scriptContext));
    workPtr1->ownedMemory = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(bossMemory));

    ::manager::CharaCtrlResetCtrlStatus(scriptContext);
    ::manager::CharaCtrlResetAllScriptCtrlStatus(scriptContext);

    ::manager::ScriptCharacterClass* workPtr2 =
        ::manager::GetScriptCharacterClass(reinterpret_cast<uint8_t*>(scriptContext));
    void* characterWork = _SCRMallocAlign(bossMemory, sizeof(::gamecore::BuddhaWork), 0x10);
    workPtr2->aiWork.addr = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(characterWork));

    void* bossWork = SCRCharaInitBossWork(bossMemory, scriptContext);
    static_cast<::gamecore::BuddhaWork*>(characterWork)->hdr.charaDef.addr =
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(bossWork));

    SetScriptCharacterObjReleaseCallBackFunc(scriptContext,
                                             ::kernel::ps2mem::ps2ptr<void>(::kernel::name_registry::handleOf(
                                                 ::kernel::name_registry::fn::gamecore::SCRReleaseBossWork)),
                                             bossWork);

    void* dataPtr = reinterpret_cast<void*>(::manager::GetScriptClass(reinterpret_cast<uint8_t*>(scriptContext)));
    uint32_t entityObj = static_cast<uint32_t>(static_cast<const ::manager::ScriptClassHeader*>(dataPtr)->editWorkDef);
    uint32_t entityData = static_cast<uint32_t>(getEditWorkInitData(entityObj));

    ::gamecore::BuddhaWork* const charWork = static_cast<::gamecore::BuddhaWork*>(characterWork);
    charWork->editWorkInitData.addr = entityData;

    ::manager::CharaCtrlResetCtrlStatus(scriptContext);

    void* dataPtr2 = reinterpret_cast<void*>(::manager::GetScriptClass(reinterpret_cast<uint8_t*>(scriptContext)));
    uint32_t scriptData = reinterpret_cast<const ::manager::ScriptClassHeader*>(dataPtr2)->scriptDataRef;
    initScriptDataSystem(scriptContext, scriptData);

    charWork->missileTimer = 0;
    charWork->shotTimer = 0;
    charWork->aimMode = ::gamecore::kMissileBuddha;
    charWork->volleyOn = 0;
    charWork->shotCount = 0;
    charWork->aimHeightOffset = 0;
    ::kernel::isysJumpSubThread(reinterpret_cast<void*>(static_cast<uintptr_t>(::kernel::name_registry::handleOf(
                                    ::kernel::name_registry::fn::gamecore::runBossScriptLoop))),
                                characterWork);
}

// Exact port of SCRFuncBuddhaMissileInit (RETAIL GAMECORE 0x4013F018)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40139768 -- character work offsets
// UPGRADED: mods -- SCRFuncBuddhaMissileInit is hookable
inline void SCRFuncBuddhaMissileInit(void* obj) {
    AOM_MOD_HOOK(SCRFuncBuddhaMissileInit, obj);
    ::gamecore::BuddhaWork* const aiWork =
        static_cast<::gamecore::BuddhaWork*>(GetSCRCharaAIWorkPtr(obj));  // 4013f020: a0 forwarded
    const std::uint32_t seedBits = 0x7FFFFFFFu;                           // swc1 of the rodata word: bits, not a value
    std::memcpy(&aiWork->missileTimer, &seedBits, 4);
}

// Exact port of SCRFuncBuddhaMissileInit2 (RETAIL GAMECORE 0x4013F1B8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40139908 -- character work offsets
// UPGRADED: mods -- SCRFuncBuddhaMissileInit2 is hookable
inline void SCRFuncBuddhaMissileInit2(void* obj) {
    AOM_MOD_HOOK(SCRFuncBuddhaMissileInit2, obj);
    ::gamecore::BuddhaWork* const aiWork =
        static_cast<::gamecore::BuddhaWork*>(GetSCRCharaAIWorkPtr(obj));  // 4013f1c0: a0 forwarded
    aiWork->volleyOn = 1;
    aiWork->shotCount = 0;
    const std::uint32_t seedBits = 0x7FFFFFFFu;  // swc1 of the rodata word: bits, not a value
    std::memcpy(&aiWork->missileTimer, &seedBits, 4);
    aiWork->shotTimer = 0;
}

// Exact port of SCRFuncBuddhaMissileMain (RETAIL GAMECORE 0x4013F040)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40139790 -- script control work and character work offsets
// UPGRADED: mods -- SCRFuncBuddhaMissileMain is hookable
inline void SCRFuncBuddhaMissileMain(uint8_t* scrWork, uint32_t unreadA1, uint32_t unreadA2, uint8_t* paramPtr) {
    AOM_MOD_HOOK(SCRFuncBuddhaMissileMain, scrWork, unreadA1, unreadA2, paramPtr);
    using namespace vu0;

    // 0x401397AC jal; delay slot 0x401397B0 is `lw s3,48(sp)` -- a0 is unwritten from the
    // entry (saved to s2 at 0x40139798) to the call, so a0 is scrWork, which 0x401397B4
    // then re-feeds to getSCRDataCtrlWork.
    ::gamecore::BuddhaWork* const entityWork = static_cast<::gamecore::BuddhaWork*>(GetSCRCharaAIWorkPtr(
        ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(reinterpret_cast<uintptr_t>(scrWork)))));

    ::gamecore::SCRDataCtrlWork* entity = getSCRDataCtrlWork(
        ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(reinterpret_cast<uintptr_t>(scrWork))));

    ::manager::LayoutClass* player = ::manager::GetLayoutClass(scrWork);

    // 401397cc `lw a1,16460(s0)` -- 4 bytes, like the +0x134 pair just below.
    ::manager::LayoutClass* boss = entity->playerLayout.get();

    // +0x134/+0x138 are 4-byte PS2 pointer fields (`lw`): a host 8-byte read
    // would carry the neighbouring field in its upper word.
    uint8_t* playerPos = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(player->posPtr.addr));
    uint8_t* bossPos = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(boss->posPtr.addr));

    vec4f pos1 = load(playerPos);
    vec4f pos2 = load(bossPos);
    vec4f diff = vsub(pos1, pos2);

    const vec4f sq = vmul(diff, diff);  // vmul.xz, then vaddbc.x.z
    float distance = vsqrt(vaddbc_z(sq, sq).x);

    const ::gamecore::BuddhaEditWorkInitData* rangeData = ::kernel::ps2mem::ps2ptr<::gamecore::BuddhaEditWorkInitData>(
        static_cast<std::uint32_t>(entityWork->editWorkInitData.addr));
    float minRange = rangeData->missileRangeMin;
    float maxRange = rangeData->missileRangeMax;

    if (distance < minRange || distance > maxRange) {
        float currentTimer = entityWork->missileTimer;
        float newTimer = currentTimer + (gcGlobal()->gameDelta);
        entityWork->missileTimer = newTimer;
        return;
    }

    float overMin = distance - minRange;
    float range = maxRange - minRange;
    float t = ::vu0::ps2_div(overMin, range);

    float yMin = rangeData->missileWaitNear;
    float yMax = rangeData->missileWaitFar;
    float yDiff = yMax - yMin;
    float yThreshold = yMin + (yDiff * t);

    float currentTimer = entityWork->missileTimer;
    if (yThreshold > currentTimer) {
        float newTimer = currentTimer + (gcGlobal()->gameDelta);
        entityWork->missileTimer = newTimer;
        return;
    }

    // 40139854..401398b0: paramPtr holds a self-relative handle -- the object word sits
    // (handle & 0x3FFFF) bytes BELOW paramPtr, and bits 18..29 index that object's table.
    // `lui v0,0x0003 / ori v0,v0,0xffff` is the mask literal, not an address.
    const uint32_t handle = reinterpret_cast<const ::kernel::ps2mem::BackRef<void>*>(paramPtr)->word;
    const uint32_t back = handle & ::kernel::ps2mem::kBackRefOffsetMask;
    const uint32_t obj = (back != 0) ? *reinterpret_cast<uint32_t*>(paramPtr - back) : 0u;
    uint32_t effectEntry = 0;
    if (obj != 0 && obj != static_cast<uint32_t>(DldSysUndefSymbol)) {
        const uint32_t cls =
            ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(obj))->type.addr;
        const uint32_t stride =
            ::kernel::ps2mem::ps2ptr<::kernel::SheetType>(static_cast<std::uint32_t>(cls))->recordSize;
        effectEntry = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(obj))->dataAdrs +
                      ((handle >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) * stride;
    }
    if (effectEntry != 0) {
        ::manager::CharaCtrlSetScriptCtrlStatus(
            reinterpret_cast<void*>(reinterpret_cast<std::uintptr_t>(scrWork)),
            ::kernel::ps2mem::ps2ptr<const ::gamecore::ScriptCtrlDef>(static_cast<std::uint32_t>(effectEntry))
                ->statusBit);
    }

    entityWork->missileTimer = 0.0f;
    entityWork->aimMode = ::gamecore::kMissileBuddha;
    // 401398d4 falls into the shared tail at 401398d8: the timer restarts at one frame step.
    entityWork->missileTimer = entityWork->missileTimer + (gcGlobal()->gameDelta);
}

// Exact port of SCRFuncBuddhaMissileMain2 (RETAIL GAMECORE 0x4013F1F0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40139940 -- character work offsets
// UPGRADED: mods -- SCRFuncBuddhaMissileMain2 is hookable
// a0 = the object, a1 = the hold flag, a2 = the shot count, f12/f13/f14 = interval / aim height / trigger,
// sp+0 = the script-ctrl status record (4013f200..4013f234).
inline void SCRFuncBuddhaMissileMain2(void* obj, std::int32_t useAimHeight, int maxShots, float missileTimer,
                                      float aimHeightOffset, float triggerTime, uint32_t* packedRef) {
    AOM_MOD_HOOK(SCRFuncBuddhaMissileMain2, obj, useAimHeight, maxShots, missileTimer, aimHeightOffset, triggerTime,
                 packedRef);
    ::gamecore::BuddhaWork* const aiWork = static_cast<::gamecore::BuddhaWork*>(GetSCRCharaAIWorkPtr(obj));

    if (aiWork->volleyOn == 0) {
        // missileTimer can hold the 0x7FFFFFFF seed of SCRFuncBuddhaMissileInit: FLT_MAX to the EE FPU, NaN on the host.
        const float timer = ::vu0::detail_vu0::flushIn(aiWork->missileTimer);
        if (triggerTime <= timer) {
            aiWork->volleyOn = 1;
        }
        aiWork->missileTimer = ::vu0::ps2_fadd(timer, gcGlobal()->gameDelta);
    } else {
        float nextShotTimer = aiWork->shotTimer;

        if (nextShotTimer <= 0.0) {
            uint32_t relOffset = *packedRef & ::kernel::ps2mem::kBackRefOffsetMask;
            uintptr_t sheet;
            if (relOffset == 0) {
                sheet = 0;
            } else {
                sheet = static_cast<std::uintptr_t>(
                    *reinterpret_cast<const uint32_t*>(reinterpret_cast<char*>(packedRef) - relOffset));
            }

            uintptr_t ctrlDef;
            if ((sheet == 0) || (sheet == static_cast<uintptr_t>(static_cast<uint32_t>(DldSysUndefSymbol)))) {
                ctrlDef = 0;
            } else {
                uintptr_t objBase =
                    static_cast<std::uintptr_t>(reinterpret_cast<const ::kernel::SheetHeader*>(sheet)->dataAdrs);
                uintptr_t objTable = static_cast<std::uintptr_t>(
                    ::kernel::ps2mem::ps2ptr<const ::kernel::SheetType>(
                        static_cast<std::uint32_t>(static_cast<std::uintptr_t>(
                            reinterpret_cast<const ::kernel::SheetHeader*>(sheet)->type.addr)))
                        ->recordSize);
                uint32_t index =
                    (*packedRef >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask;
                ctrlDef = objBase + index * objTable;
            }

            nextShotTimer = missileTimer;
            if (ctrlDef != 0) {
                uint32_t key = reinterpret_cast<const ::gamecore::ScriptCtrlDef*>(ctrlDef)->statusBit;
                ::manager::CharaCtrlSetScriptCtrlStatus(obj, key);
                nextShotTimer = missileTimer;
            }

            uint32_t missileKind;
            if (useAimHeight == 0) {
                missileKind = ::gamecore::kMissileBuddha;
            } else {
                missileKind = ::gamecore::kMissileBuddha2;
                aiWork->aimHeightOffset = aimHeightOffset;  // 4013f2e0
            }
            aiWork->aimMode = missileKind;
            aiWork->shotTimer = nextShotTimer;

            int shotCount = aiWork->shotCount + 1;
            aiWork->shotCount = shotCount;

            if (maxShots <= shotCount) {
                aiWork->missileTimer = 0;
                aiWork->volleyOn = 0;
                aiWork->shotTimer = 0;
                aiWork->shotCount = 0;
                nextShotTimer = aiWork->missileTimer;
            }
        }

        aiWork->shotTimer = nextShotTimer - (gcGlobal()->gameDelta);
    }
}

// Exact port of tortoiseLaunchMissile (RETAIL GAMECORE 0x401CA548)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B1CB0 -- the scatter is random in x and z; state 3 aims at the target itself; script control work and character work offsets
// UPGRADED: mods -- tortoiseLaunchMissile is hookable
inline void tortoiseLaunchMissile(uint64_t selfObj, uint64_t playerPosAddr, uint64_t skelFocus) {
    AOM_MOD_HOOK(tortoiseLaunchMissile, selfObj, playerPosAddr, skelFocus);
    using namespace vu0;

    ::gamecore::TortoiseWork* const aiWork = static_cast<::gamecore::TortoiseWork*>(
        GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(selfObj))));

    vec4f quat = {0.0f, 0.0f, 0.0f, 1.0f};  // memset + swc1 1.0f,12(sp)

    const int32_t* const attackState = reinterpret_cast<const int32_t*>(&aiWork->missileRadiusMode);
    float scatter = 0.0f;  // f20
    bool scattered = true;
    switch (*attackState) {
    case ::gamecore::kTortoiseMissileScatterWide:
        scatter = 3.5f;
        break;
    case ::gamecore::kTortoiseMissileScatterMid:
        scatter = 2.5f;
        break;
    case ::gamecore::kTortoiseMissileScatterNarrow:
        scatter = 1.5f;
        break;
    default:
        scattered = false;
        break;
    }
    if (scattered) {
        quat.x = ::kernel::iosGetRandom() * scatter;
        quat.z = ::kernel::iosGetRandom() * scatter;
    }

    if (*attackState == ::gamecore::kTortoiseMissileAtTarget) {
        // 401ca718..30: the target's position, all 16 bytes.
        ::gamecore::SCRDataCtrlWork* const ctrl =
            getSCRDataCtrlWork(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(selfObj)));
        ::manager::LayoutClass* const target = ctrl->playerLayout.get();
        quat = load(::kernel::ps2mem::ps2ptr<uint8_t>(target->posPtr.addr));
    } else {
        float angle = ::kernel::iosGetRandom() * 0x1.921fb4p+1f;  // 0x40490FDA, one ulp below pi
        angle = angle + angle;

        float rotMat[16];
        ::kernel::iosRotMatrixY(*reinterpret_cast<::kernel::Mat4*>(rotMat), angle);
        quat = mat4_mul_vec4(load(rotMat), load(rotMat + 4), load(rotMat + 8), load(rotMat + 12), quat);

        ::manager::LayoutClass* layoutClass =
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(selfObj)));
        vec4f playerPos = *::kernel::ps2mem::ps2ptr<vec4f>(static_cast<std::uint32_t>(layoutClass->posPtr.addr));
        // 401ca67c `lw a0,16524(s2)`: the control work's target, read through the AI work.
        ::manager::LayoutClass* const targetObj = aiWork->scrDataCtrlWork10.playerLayout.get();
        vec4f targetPos = *::kernel::ps2mem::ps2ptr<vec4f>(static_cast<std::uint32_t>(targetObj->posPtr.addr));

        vec4f dir = vsub(playerPos, targetPos);
        dir.y = 0.0f;  // sw zero,84(sp)
        dir = vmove_xyz(dir, vmulq(dir, vrsqrt(VF00.w, dot3(dir, dir))));
        dir = vmulbc_x(dir, qmtc2(5.0f));
        dir = vmove_xyz(dir, vadd(dir, targetPos));
        quat = vmove_xyz(quat, vadd(quat, dir));
        quat.w = 1.0f;  // swc1 f0,12(sp)
    }

    // 0x401b1e6c/0x401b1e70/0x401b1e74: a0 = sp+112, a1 = s2 (selfObj), a2 = s3 (skelFocus).
    // sp+112 and the orientation matrix live in the low-4GB arena: SCRSetupMissile1 packs both
    // addresses into its params block as 4-byte words.
    static thread_local const std::uintptr_t s_missile = ::kernel::ps2mem::createPartition(0x50, 0x10);
    float* const spawnPos = reinterpret_cast<float*>(s_missile);
    SCRGetCharNodePos(spawnPos, selfObj, reinterpret_cast<void*>(static_cast<uintptr_t>(skelFocus)));

    // 0x401b1e88..0x401b1eb4: vsqrt over vmul.xyz + vaddbc.x.y/.x.z, vdiv Q,vf0w,vf5x, and vmulq.xyz
    // into vf7 = vf0 - vf0, so w is 0.
    const vec4f toTarget = vsub(quat, load(spawnPos));
    vec4f missileDir = vmove_xyz(vsub(VF00, VF00), vmulq(toTarget, vdiv(VF00.w, vsqrt(dot3(toTarget, toTarget)))));

    float* const orientMat = reinterpret_cast<float*>(s_missile + 0x10);
    ::kernel::GetQuaternionByAxisDirZY(orientMat, reinterpret_cast<float*>(&missileDir),
                                       reinterpret_cast<float*>(&missileDir));

    // Setup missile
    SCRSetupMissile1(selfObj, spawnPos, orientMat, 0);
}

}  // namespace gamecore
