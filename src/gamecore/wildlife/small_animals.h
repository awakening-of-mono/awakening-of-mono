#pragma once

#include "../ios/isys_accessors.h"
#include "../../kernel/kernel.h"                   // ::kernel::iosCreatePartition(Partition parent, size_t size)
#include "../../kernel/math/ios_math_constants.h"  // XUnitVector, ZUnitVector (KERNEL constant symbols)
#include "../ai/gex_data_struct.h"
#include <cstdint>
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32
#include "../../manager/character/character_class_struct.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "../ai/ai_util/animal_work_struct.h"
#include "../ai/small_manager_work_struct.h"
#include "../../manager/character/script_class_struct.h"
#include "../../manager/character/script_class_header_struct.h"
#include "../../kernel/isys/sheet_header_struct.h"

// UNRECOVERABLE: their per-mode integer VALUES. Same class and same tie-breaker as the
// ControlMode_BAT_* / ControlMode_KITE_* blocks (ai/ai_util/small_animal_ai_param.h,
// ai/ai_util/kite_ai_params.h): every ControlMode_* entry in all three preview symbol tables
// is addr=0 size=0 sect=0, so no binary this project has defines them.  CHOICE, not a derived
// fact: zero-initialised in link_globals.cpp, whose consequence is that each sequential chain
// below always falls through to its all-mismatch arm.

void runFrameScriptLoop(std::uintptr_t workAddr);
inline void initAnimalWorkObject(std::uintptr_t workAddr);  // 0x4019F908, global scope
inline void updateEntityCollisionProbe(void* s2);           // 0x4019EE60, global scope

namespace gamecore {

extern "C" {
void GAMEUTIL_get_object_scale(float* out, std::uintptr_t obj);
}

// Exact port of nico_SmallKameStart (RETAIL GAMECORE 0x401B1540)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4019FA98 -- a 0x243 partition and a 0x210 animal work (preview 0x223 / 0x1F0); container tail offsets
// UPGRADED: mods -- nico_SmallKameStart is hookable
inline void nico_SmallKameStart() {
    AOM_MOD_HOOK(nico_SmallKameStart);
    std::uintptr_t obj = ::kernel::isysGetThisSubThread();
    std::uintptr_t handle =
        static_cast<std::uintptr_t>(static_cast<uint32_t>(::kernel::iosCreatePartition(::kernel::rootPtn, 0x243)));

    ::manager::ScriptCharacterClass* objWork =
        ::manager::GetScriptCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
    objWork->ownedMemory = static_cast<uint32_t>(handle);

    ::manager::CharaCtrlResetCtrlStatus(reinterpret_cast<void*>(obj));
    ::manager::CharaCtrlResetAllScriptCtrlStatus(reinterpret_cast<void*>(obj));

    objWork = ::manager::GetScriptCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
    std::uintptr_t animalWork =
        reinterpret_cast<std::uintptr_t>(::gamecore::_SCRMallocAlign(reinterpret_cast<void*>(handle), 0x210, 0x10));
    ::gamecore::GexWork* const animalWorkObj = reinterpret_cast<::gamecore::GexWork*>(animalWork);
    objWork->aiWork.addr = static_cast<std::uint32_t>(animalWork);

    ::manager::CharaCtrlResetCtrlStatus(reinterpret_cast<void*>(obj));

    std::uintptr_t data = reinterpret_cast<std::uintptr_t>(
        ::manager::GetScriptClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj))));
    uint32_t regionInfo = getEditWorkInitData(reinterpret_cast<const ::manager::ScriptClassHeader*>(data)->editWorkDef);
    animalWorkObj->editWorkInitData.addr = regionInfo;

    while (true) {
        std::uintptr_t firstObj =
            ::gamecore::SCRGetFirstObj(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(
                &gcGlobal()->playerGroup)));  // reloc @0x4019fb3c -> gcGlobalVar+0x2B0 (player group)
        animalWorkObj->playerObj = static_cast<std::uint32_t>(firstObj);
        if (firstObj != 0)
            break;
        ::gamecore::scrRun();
    }

    AI_InitAnimalWork(animalWork, ::gamecore::kAnimalKame);

    ::initAnimalWorkObject(animalWork);
    ::kernel::isysJumpSubThread(reinterpret_cast<void*>(&::updateEntityCollisionProbe),
                                reinterpret_cast<void*>(animalWork));  // 4019fb78 j isysJumpSubThread(0x4019EE60)
}

// Exact port of nico_SmallKiteMinoStart (RETAIL GAMECORE 0x401AB410)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4019AE30 -- character class and container tail offsets; the player group gcGlobalVar+0x2B0
// UPGRADED: mods -- nico_SmallKiteMinoStart is hookable
inline void nico_SmallKiteMinoStart() {
    AOM_MOD_HOOK(nico_SmallKiteMinoStart);
    std::uintptr_t obj = ::kernel::isysGetThisSubThread();
    std::uintptr_t handle =
        static_cast<std::uintptr_t>(static_cast<uint32_t>(::kernel::iosCreatePartition(::kernel::rootPtn, 899)));

    ::manager::ScriptCharacterClass* objWork =
        ::manager::GetScriptCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
    objWork->ownedMemory = static_cast<uint32_t>(handle);

    ::manager::CharaCtrlResetCtrlStatus(reinterpret_cast<void*>(obj));
    ::manager::CharaCtrlResetAllScriptCtrlStatus(reinterpret_cast<void*>(obj));

    objWork = ::manager::GetScriptCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
    std::uintptr_t animalWork =
        reinterpret_cast<std::uintptr_t>(::gamecore::_SCRMallocAlign(reinterpret_cast<void*>(handle), 0x350, 0x10));
    ::gamecore::KiteMinoWork* const animalWorkObj = reinterpret_cast<::gamecore::KiteMinoWork*>(animalWork);
    objWork->aiWork.addr = static_cast<std::uint32_t>(animalWork);

    std::uintptr_t data = reinterpret_cast<std::uintptr_t>(
        ::manager::GetScriptClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj))));
    uint32_t regionInfo = getEditWorkInitData(reinterpret_cast<const ::manager::ScriptClassHeader*>(data)->editWorkDef);
    animalWorkObj->editWorkInitData.addr = regionInfo;

    ::manager::CharaCtrlResetCtrlStatus(reinterpret_cast<void*>(obj));

    while (true) {
        std::uintptr_t firstObj = ::gamecore::SCRGetFirstObj(
            static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->playerGroup)));
        animalWorkObj->playerObj = static_cast<std::uint32_t>(firstObj);
        if (firstObj != 0)
            break;
        ::gamecore::scrRun();
    }

    AI_InitAnimalWork(animalWork, ::gamecore::kAnimalKiteMino);

    std::uintptr_t obj2 = ::kernel::isysGetThisSubThread();
    ::manager::CharacterClass* entData =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj2)));
    uint32_t stageCheck = entData->controlMode;

    uint32_t variant = kMinoKiteCtrlDefault;
    if (stageCheck != static_cast<uint32_t>(::kernel::xff_import::rd32(
                          ::kernel::xff_import::resolveImport("ControlMode_KITE_DEFAULT")))) {
        variant = kMinoKiteCtrlTakeoff;
        if (stageCheck != static_cast<uint32_t>(::kernel::xff_import::rd32(
                              ::kernel::xff_import::resolveImport("ControlMode_KITE_TAKEOFF")))) {
            variant = kMinoKiteCtrlFly;
            if (stageCheck != static_cast<uint32_t>(::kernel::xff_import::rd32(
                                  ::kernel::xff_import::resolveImport("ControlMode_KITE_FLY")))) {
                variant = kMinoKiteCtrlSurfing;
                if (stageCheck != static_cast<uint32_t>(::kernel::xff_import::rd32(
                                      ::kernel::xff_import::resolveImport("ControlMode_KITE_SURFING")))) {
                    variant = kMinoKiteCtrlLanding;
                    if (stageCheck != static_cast<uint32_t>(::kernel::xff_import::rd32(
                                          ::kernel::xff_import::resolveImport("ControlMode_KITE_LANDING")))) {
                        variant = kMinoKiteCtrlSurfing;
                        if (stageCheck !=
                            static_cast<uint32_t>(::kernel::xff_import::rd32(
                                ::kernel::xff_import::resolveImport("ControlMode_MINOTOUR_KITE_SURFING")))) {
                            variant = kMinoKiteCtrlFly;
                            if (stageCheck !=
                                static_cast<uint32_t>(::kernel::xff_import::rd32(
                                    ::kernel::xff_import::resolveImport("ControlMode_MINOTOUR_KITE_FLY")))) {
                                variant = kMinoKiteCtrlDefault;
                            }
                        }
                    }
                }
            }
        }
    }
    animalWorkObj->controlMode = variant;
    animalWorkObj->prevState = kMinoKiteStateFly;

    if (variant == kMinoKiteCtrlFly) {
        animalWorkObj->requestState = kMinoKiteStateFly;
        animalWorkObj->state = kMinoKiteStateFly;
        animalWorkObj->prevRequestState = kMinoKiteStateFly;
    } else if (variant == kMinoKiteCtrlSurfing) {
        animalWorkObj->requestState = kMinoKiteStateSurf;
        animalWorkObj->state = kMinoKiteStateSurf;
        animalWorkObj->prevState = kMinoKiteStateSurf;
        animalWorkObj->prevRequestState = kMinoKiteStateSurf;
    } else {
        animalWorkObj->requestState = kMinoKiteStateFly;
        animalWorkObj->state = kMinoKiteStateFly;
        animalWorkObj->prevState = kMinoKiteStateFly;
        animalWorkObj->prevRequestState = kMinoKiteStateFly;
    }

    animalWorkObj->scriptRequest = kMinoKiteRequestFly;
    animalWorkObj->stateDuration = 10.0f;     // 0x41200000
    animalWorkObj->partnerAvoidScale = 1.0f;  // 0x3f800000
    animalWorkObj->targetAIParam.addr =
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&animalWorkObj->playerAIParam));
    reinterpret_cast<uint32_t&>(animalWorkObj->verticalAccel) = 0;
    reinterpret_cast<uint32_t&>(animalWorkObj->forwardAccel) = 0;
    reinterpret_cast<uint32_t&>(animalWorkObj->partnerAvoidTurn) = 0;
    reinterpret_cast<uint32_t&>(animalWorkObj->turn) = 0;
    reinterpret_cast<uint32_t&>(animalWorkObj->targetTurn) = 0;
    reinterpret_cast<uint32_t&>(animalWorkObj->pitch) = 0;
    reinterpret_cast<uint32_t&>(animalWorkObj->targetPitch) = 0;
    animalWorkObj->motionSpeedRatio = 1.0f;    // 0x3f800000
    animalWorkObj->targetSpeedRatio = 1.0f;    // 0x3f800000
    animalWorkObj->forwardSpeedRatio = 1.0f;   // 0x3f800000
    animalWorkObj->targetForwardRatio = 1.0f;  // 0x3f800000
    animalWorkObj->wingAngle = 1.0f;           // 0x3f800000
    reinterpret_cast<uint32_t&>(animalWorkObj->stateTime) = 0;
    reinterpret_cast<uint32_t&>(animalWorkObj->pitchRerollElapsed) = 0;
    reinterpret_cast<uint32_t&>(animalWorkObj->unused_modeElapsed) = 0;
    reinterpret_cast<uint32_t&>(animalWorkObj->speedRerollElapsed) = 0;
    reinterpret_cast<uint32_t&>(animalWorkObj->bossDeathTime) = 0;
    reinterpret_cast<uint32_t&>(animalWorkObj->pitchRerollTimer) = 0;
    animalWorkObj->unused_278 = 0;
    reinterpret_cast<uint32_t&>(animalWorkObj->speedRerollTimer) = 0;
    animalWorkObj->deathPointSel = 0;

    // Copy region position 0x33070 (64-bit)
    reinterpret_cast<uint32_t&>(animalWorkObj->forwardAxis[0]) = reinterpret_cast<const uint32_t*>(ZUnitVector)[0];
    reinterpret_cast<uint32_t&>(animalWorkObj->forwardAxis[1]) = reinterpret_cast<const uint32_t*>(ZUnitVector)[1];
    reinterpret_cast<uint32_t&>(animalWorkObj->forwardAxis[2]) = reinterpret_cast<const uint32_t*>(ZUnitVector)[2];
    reinterpret_cast<uint32_t&>(animalWorkObj->forwardAxis[3]) = reinterpret_cast<const uint32_t*>(ZUnitVector)[3];

    // Copy region position 0x33040 (64-bit)
    reinterpret_cast<uint32_t&>(animalWorkObj->partnerAvoidOffset[0]) = ZeroVector[0];
    reinterpret_cast<uint32_t&>(animalWorkObj->partnerAvoidOffset[1]) = ZeroVector[1];
    reinterpret_cast<uint32_t&>(animalWorkObj->partnerAvoidOffset[2]) = ZeroVector[2];
    reinterpret_cast<uint32_t&>(animalWorkObj->partnerAvoidOffset[3]) = ZeroVector[3];

    // Copy region position 0x33040 again to 0x2f0
    reinterpret_cast<uint32_t&>(animalWorkObj->localVelocity[0]) = ZeroVector[0];
    reinterpret_cast<uint32_t&>(animalWorkObj->localVelocity[1]) = ZeroVector[1];
    reinterpret_cast<uint32_t&>(animalWorkObj->localVelocity[2]) = ZeroVector[2];
    reinterpret_cast<uint32_t&>(animalWorkObj->localVelocity[3]) = ZeroVector[3];

    // Override +0x2f8 with region data + 0xc
    animalWorkObj->localVelocity[2] = animalWorkObj->editWorkInitData->baseForwardSpeed;

    // Copy region position 0x33000 (64-bit) - IdentityQuaternion
    reinterpret_cast<uint32_t&>(animalWorkObj->quat[0]) = reinterpret_cast<const uint32_t*>(IdentityQuaternion)[0];
    reinterpret_cast<uint32_t&>(animalWorkObj->quat[1]) = reinterpret_cast<const uint32_t*>(IdentityQuaternion)[1];
    reinterpret_cast<uint32_t&>(animalWorkObj->quat[2]) = reinterpret_cast<const uint32_t*>(IdentityQuaternion)[2];
    reinterpret_cast<uint32_t&>(animalWorkObj->quat[3]) = reinterpret_cast<const uint32_t*>(IdentityQuaternion)[3];
    ::kernel::isysJumpSubThread(reinterpret_cast<void*>(static_cast<std::uintptr_t>(::kernel::name_registry::handleOf(
                                    ::kernel::name_registry::fn::gamecore::minoKiteFrameBody))),
                                reinterpret_cast<void*>(animalWork));
}

// Exact port of nico_SmallNamazuStart (RETAIL GAMECORE 0x401BA1A8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401A6088 -- no NAMAZU_FALL variant (0x24); class, container, animal-type and stage-object offsets
// UPGRADED: mods -- nico_SmallNamazuStart is hookable
inline void nico_SmallNamazuStart() {
    AOM_MOD_HOOK(nico_SmallNamazuStart);
    std::uintptr_t obj = ::kernel::isysGetThisSubThread();
    std::uintptr_t handle =
        static_cast<std::uintptr_t>(static_cast<uint32_t>(::kernel::iosCreatePartition(::kernel::rootPtn, 0x343)));

    ::manager::ScriptCharacterClass* objWork =
        ::manager::GetScriptCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
    objWork->ownedMemory = static_cast<uint32_t>(handle);

    ::manager::CharaCtrlResetCtrlStatus(reinterpret_cast<void*>(obj));
    ::manager::CharaCtrlResetAllScriptCtrlStatus(reinterpret_cast<void*>(obj));

    objWork = ::manager::GetScriptCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
    std::uintptr_t animalWork =
        reinterpret_cast<std::uintptr_t>(::gamecore::_SCRMallocAlign(reinterpret_cast<void*>(handle), 0x310, 0x10));
    ::gamecore::NamazuWork* const animalWorkObj = reinterpret_cast<::gamecore::NamazuWork*>(animalWork);
    objWork->aiWork.addr = static_cast<std::uint32_t>(animalWork);

    std::uintptr_t data = reinterpret_cast<std::uintptr_t>(
        ::manager::GetScriptClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj))));
    uint32_t regionInfo = getEditWorkInitData(reinterpret_cast<const ::manager::ScriptClassHeader*>(data)->editWorkDef);
    animalWorkObj->editWorkInitData.addr = regionInfo;

    ::manager::CharaCtrlResetCtrlStatus(reinterpret_cast<void*>(obj));

    while (true) {
        std::uintptr_t firstObj = ::gamecore::SCRGetFirstObj(static_cast<std::uint32_t>(
            reinterpret_cast<std::uintptr_t>(&gcGlobal()->playerGroup)));  // gcGlobalVar+0x2B0, the player group
        animalWorkObj->playerObj = static_cast<std::uint32_t>(firstObj);
        if (firstObj != 0)
            break;
        ::gamecore::scrRun();
    }

    AI_InitAnimalWork(animalWork, ::gamecore::kAnimalNamazu);
    AI_InitAnimalOptimize(reinterpret_cast<std::uintptr_t>(&animalWorkObj->optimize));

    animalWorkObj->moveState = 0;
    animalWorkObj->nextMotion = ::gamecore::kNamazuRequestGoF;
    animalWorkObj->motion = ::gamecore::kNamazuRequestGoF;
    animalWorkObj->planeRotState = ::gamecore::kNamazuTurnNone;
    animalWorkObj->moveRequest = ::gamecore::kNamazuMoveSwim;
    animalWorkObj->prevMode = ::gamecore::kNamazuMoveSwim;
    animalWorkObj->mode = ::gamecore::kNamazuMoveSwim;
    animalWorkObj->turnState = ::gamecore::kNamazuTurnNone;

    reinterpret_cast<uint32_t&>(animalWorkObj->speedRate) = 0;

    // Copy region position 0x33040
    reinterpret_cast<uint32_t&>(animalWorkObj->velocity[0]) = ZeroVector[0];
    reinterpret_cast<uint32_t&>(animalWorkObj->velocity[1]) = ZeroVector[1];
    reinterpret_cast<uint32_t&>(animalWorkObj->velocity[2]) = ZeroVector[2];
    reinterpret_cast<uint32_t&>(animalWorkObj->velocity[3]) = ZeroVector[3];

    reinterpret_cast<uint32_t&>(animalWorkObj->sideDampRate) = 0;
    reinterpret_cast<uint32_t&>(animalWorkObj->turnVel) = 0;
    reinterpret_cast<uint32_t&>(animalWorkObj->actTime) = 0;

    float regionFieldB0 = animalWorkObj->editWorkInitData->actTimeBase;
    // 401a6174 lui a3,0x4021 / 401a61a8 lwc1 f2,-5764(a3) / 401a61b8 swc1 f2,588(s2): a LOCAL
    // sect=8 rodata float, reloc symBase 0x4020aba0 + addend 0x3ddc = 0x4020E97C, holding
    // 0x7F7FFFFF.
    animalWorkObj->waterSurfaceY = 0x1.fffffep+127f;  // 0x7F7FFFFF
    animalWorkObj->motionSpeedRatio = 1.0f;           // 0x3f800000
    animalWorkObj->speedScale = 1.0f;                 // 0x3f800000
    animalWorkObj->actTimeLimit = regionFieldB0;
    animalWorkObj->impactDamageOn = 1;
    reinterpret_cast<uint32_t&>(animalWorkObj->moveStateDuration) = 0;
    reinterpret_cast<uint32_t&>(animalWorkObj->moveStateTime) = 0;
    reinterpret_cast<uint32_t&>(animalWorkObj->blendRerollPeriod) = 0;
    reinterpret_cast<uint32_t&>(animalWorkObj->blendRerollTimer) = 0;
    reinterpret_cast<uint32_t&>(animalWorkObj->speedRerollTimer) = 0;
    reinterpret_cast<uint32_t&>(animalWorkObj->speedRerollElapsed) = 0;
    animalWorkObj->unused_240 = 0;
    animalWorkObj->playerParented = 0;
    reinterpret_cast<uint32_t&>(animalWorkObj->planeRotTargetVel) = 0;

    // Copy region position 0x33050
    reinterpret_cast<uint32_t&>(animalWorkObj->forwardDir[0]) = reinterpret_cast<const uint32_t*>(XUnitVector)[0];
    reinterpret_cast<uint32_t&>(animalWorkObj->forwardDir[1]) = reinterpret_cast<const uint32_t*>(XUnitVector)[1];
    reinterpret_cast<uint32_t&>(animalWorkObj->forwardDir[2]) = reinterpret_cast<const uint32_t*>(XUnitVector)[2];
    reinterpret_cast<uint32_t&>(animalWorkObj->forwardDir[3]) = reinterpret_cast<const uint32_t*>(XUnitVector)[3];

    // Copy region position 0x33040 to 0x1e0
    reinterpret_cast<uint32_t&>(animalWorkObj->hitPos[0]) = ZeroVector[0];
    reinterpret_cast<uint32_t&>(animalWorkObj->hitPos[1]) = ZeroVector[1];
    reinterpret_cast<uint32_t&>(animalWorkObj->hitPos[2]) = ZeroVector[2];
    reinterpret_cast<uint32_t&>(animalWorkObj->hitPos[3]) = ZeroVector[3];

    // Copy region position 0x33040 to 0x200
    reinterpret_cast<uint32_t&>(animalWorkObj->motionBasicVelocity[0]) = ZeroVector[0];
    reinterpret_cast<uint32_t&>(animalWorkObj->motionBasicVelocity[1]) = ZeroVector[1];
    reinterpret_cast<uint32_t&>(animalWorkObj->motionBasicVelocity[2]) = ZeroVector[2];
    reinterpret_cast<uint32_t&>(animalWorkObj->motionBasicVelocity[3]) = ZeroVector[3];

    obj = ::kernel::isysGetThisSubThread();
    ::manager::CharacterClass* entData =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
    reinterpret_cast<uint32_t&>(animalWorkObj->swimDepth) = *::kernel::ps2mem::ps2ptr<uint32_t>(
        static_cast<std::uint32_t>(static_cast<std::uintptr_t>(entData->classDef) + 0x88));

    // Copy region position 0x33000 to 0x290 - IdentityQuaternion
    reinterpret_cast<uint32_t&>(animalWorkObj->planeRotQuatInv[0]) =
        reinterpret_cast<const uint32_t*>(IdentityQuaternion)[0];
    reinterpret_cast<uint32_t&>(animalWorkObj->planeRotQuatInv[1]) =
        reinterpret_cast<const uint32_t*>(IdentityQuaternion)[1];
    reinterpret_cast<uint32_t&>(animalWorkObj->planeRotQuatInv[2]) =
        reinterpret_cast<const uint32_t*>(IdentityQuaternion)[2];
    reinterpret_cast<uint32_t&>(animalWorkObj->planeRotQuatInv[3]) =
        reinterpret_cast<const uint32_t*>(IdentityQuaternion)[3];

    // Copy region position 0x33000 to 0x280 - IdentityQuaternion
    reinterpret_cast<uint32_t&>(animalWorkObj->planeRotQuat[0]) =
        reinterpret_cast<const uint32_t*>(IdentityQuaternion)[0];
    reinterpret_cast<uint32_t&>(animalWorkObj->planeRotQuat[1]) =
        reinterpret_cast<const uint32_t*>(IdentityQuaternion)[1];
    reinterpret_cast<uint32_t&>(animalWorkObj->planeRotQuat[2]) =
        reinterpret_cast<const uint32_t*>(IdentityQuaternion)[2];
    reinterpret_cast<uint32_t&>(animalWorkObj->planeRotQuat[3]) =
        reinterpret_cast<const uint32_t*>(IdentityQuaternion)[3];

    reinterpret_cast<uint32_t&>(animalWorkObj->planeRotVel) = 0;

    // Copy region position 0x33050 to 0x270
    reinterpret_cast<uint32_t&>(animalWorkObj->planeRotAxis[0]) = reinterpret_cast<const uint32_t*>(XUnitVector)[0];
    reinterpret_cast<uint32_t&>(animalWorkObj->planeRotAxis[1]) = reinterpret_cast<const uint32_t*>(XUnitVector)[1];
    reinterpret_cast<uint32_t&>(animalWorkObj->planeRotAxis[2]) = reinterpret_cast<const uint32_t*>(XUnitVector)[2];
    reinterpret_cast<uint32_t&>(animalWorkObj->planeRotAxis[3]) = reinterpret_cast<const uint32_t*>(XUnitVector)[3];

    // Stage variant detection
    std::uintptr_t obj3 = ::kernel::isysGetThisSubThread();
    ::manager::CharacterClass* entData2 =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj3)));
    uint32_t stageCheck = entData2->controlMode;

    uint32_t variant = kNamazuCtrlDefault;
    if (stageCheck != static_cast<uint32_t>(::kernel::xff_import::rd32(
                          ::kernel::xff_import::resolveImport("ControlMode_NAMAZU_DEFAULT")))) {
        variant = kNamazuCtrlMove;
        if (stageCheck != static_cast<uint32_t>(::kernel::xff_import::rd32(
                              ::kernel::xff_import::resolveImport("ControlMode_NAMAZU_MOVE")))) {
            variant = kNamazuCtrlTurn;
            if (stageCheck != static_cast<uint32_t>(::kernel::xff_import::rd32(
                                  ::kernel::xff_import::resolveImport("ControlMode_NAMAZU_TURN")))) {
                variant = kNamazuCtrlDeath;  // 401ba3ac: retail has no NAMAZU_FALL test
                if (stageCheck != static_cast<uint32_t>(::kernel::xff_import::rd32(
                                      ::kernel::xff_import::resolveImport("ControlMode_NAMAZU_DEATH")))) {
                    variant = kNamazuCtrlDefault;
                }
            }
        }
    }
    animalWorkObj->controlMode = variant;

    uint32_t motionId = 0x1b;
    if (variant == kNamazuCtrlDefault) {
        motionId = 0x1b;
    } else if (variant == kNamazuCtrlMove) {
        motionId = 0x1a;
    } else {
        motionId = 0x1b;
    }
    animalWorkObj->motion = motionId;
    animalWorkObj->prevMotion = 0x19;

    GAMEUTIL_get_object_scale(&animalWorkObj->objectScale[0], obj);
    animalWorkObj->meanScale =
        ::vu0::ps2_div(::vu0::ps2_fadd(::vu0::ps2_fadd(animalWorkObj->objectScale[0], animalWorkObj->objectScale[1]),
                                       animalWorkObj->objectScale[2]),
                       3.0f);

    ::manager::CharacterClass* entData3 =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
    entData3->hSlideMode = 1;

    obj = ::kernel::isysGetThisSubThread();
    std::int32_t* sObjNode = getSObjNode(static_cast<std::int32_t>(obj));
    ::manager::LayoutClass* ctrl =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));

    if (sObjNode == nullptr) {
        animalWorkObj->animal.group08 = 0;
        animalWorkObj->animal.group04 = 0xffffffff;

        const uint32_t* homePos = ::kernel::ps2mem::ps2ptr<const uint32_t>(ctrl->posPtr.addr);
        reinterpret_cast<uint32_t&>(animalWorkObj->layout.pos[0]) = homePos[0];
        reinterpret_cast<uint32_t&>(animalWorkObj->layout.pos[1]) = homePos[1];
        reinterpret_cast<uint32_t&>(animalWorkObj->layout.pos[2]) = homePos[2];
        reinterpret_cast<uint32_t&>(animalWorkObj->layout.pos[3]) = homePos[3];

        animalWorkObj->layout.radius = 10.0f;     // 0x41200000
        animalWorkObj->layout.halfHeight = 3.0f;  // 0x40400000
    } else {
        const ::gamecore::SmallManagerNode* const sObj =
            reinterpret_cast<const ::gamecore::SmallManagerNode*>(sObjNode);

        const std::uint32_t tableBase = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(
                                            ::kernel::xff_import::resolveImport("SH_SmallAnimalTypeDEFAULT"))
                                            ->dataAdrs;
        if (tableBase == 0) {
            animalWorkObj->animal.group04 = sObj->area;
        } else {
            std::int32_t idx = sObj->point20.animalType;
            animalWorkObj->impactDamageOn = ::kernel::ps2mem::ps2ptr<::gamecore::SmallAnimalType>(
                                                static_cast<std::uint32_t>(idx) * 0x34u + tableBase)
                                                ->impactDamageOn;
            animalWorkObj->animal.group04 = sObj->area;
        }

        animalWorkObj->animal.group08 = sObj->pointIndex;

        // Copy position data (64-bit from SObj node +0x20)
        reinterpret_cast<uint32_t&>(animalWorkObj->layout.pos[0]) =
            reinterpret_cast<const uint32_t*>(sObj->point20.pos)[0];
        reinterpret_cast<uint32_t&>(animalWorkObj->layout.pos[1]) =
            reinterpret_cast<const uint32_t*>(sObj->point20.pos)[1];
        reinterpret_cast<uint32_t&>(animalWorkObj->layout.pos[2]) =
            reinterpret_cast<const uint32_t*>(sObj->point20.pos)[2];
        reinterpret_cast<uint32_t&>(animalWorkObj->layout.pos[3]) =
            reinterpret_cast<const uint32_t*>(sObj->point20.pos)[3];

        animalWorkObj->layout.radius = sObj->point20.radius;
        animalWorkObj->layout.halfHeight = sObj->point20.halfHeight;
    }

    // Resolve geometry reference from data+0x48
    obj = ::kernel::isysGetThisSubThread();
    data = reinterpret_cast<std::uintptr_t>(
        ::manager::GetScriptClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj))));
    uint32_t refValue = *::kernel::ps2mem::ps2ptr<uint32_t>(
        static_cast<std::uint32_t>(reinterpret_cast<const ::manager::ScriptClassHeader*>(data)->scriptDataRef));
    uint32_t delta = refValue & ::kernel::ps2mem::kBackRefOffsetMask;

    std::uintptr_t geoRef = 0;
    if (delta != 0) {
        std::uintptr_t* refPtr = reinterpret_cast<std::uintptr_t*>(
            static_cast<std::uintptr_t>(reinterpret_cast<const ::manager::ScriptClassHeader*>(data)->scriptDataRef));
        geoRef = static_cast<std::uintptr_t>(
            *reinterpret_cast<const std::uint32_t*>(reinterpret_cast<uint8_t*>(refPtr) - delta));
    }

    // 401a641c `lw v1,12180(v0)` reads the 4-byte DldSysUndefSymbol cell's VALUE and 401a6420
    // `beql a0,v1` compares it against geoRef; a host 8-byte read of that cell is wrong.
    if (geoRef == 0 || static_cast<std::uint32_t>(geoRef) == static_cast<std::uint32_t>(DldSysUndefSymbol)) {
        // No valid geo ref
    } else {
        std::uintptr_t parentInfo = static_cast<std::uintptr_t>(
            ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(geoRef))->dataAdrs);
        if (parentInfo != 0) {
            reinterpret_cast<uint32_t&>(animalWorkObj->optimize.distance) = reinterpret_cast<const uint32_t&>(
                reinterpret_cast<const ::gamecore::SmallAnimalData*>(parentInfo)->optimizeDistance);
        }
    }

    ::kernel::isysJumpSubThread(reinterpret_cast<void*>(&::runFrameScriptLoop), reinterpret_cast<void*>(animalWork));
}

void AI_GetRandomCylinderOfs(float minR, float maxR, float minH, float maxH, float* out);

// Exact port of NamazuInitFunc (RETAIL GAMECORE 0x401BA580)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401A6468 -- small animal type entries 0x30 -> 0x34
// UPGRADED: mods -- NamazuInitFunc is hookable
inline uintptr_t NamazuInitFunc(float (*posInOut)[4], uintptr_t unusedQuat, uintptr_t unusedGeoOut,
                                uintptr_t layoutPointAddr, uintptr_t loadedCount) {
    AOM_MOD_HOOK(NamazuInitFunc, posInOut, unusedQuat, unusedGeoOut, layoutPointAddr, loadedCount);

    const std::uint32_t tableBase = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(
                                        ::kernel::xff_import::resolveImport("SH_SmallAnimalTypeDEFAULT"))
                                        ->dataAdrs;
    if (layoutPointAddr == 0)
        return 0;
    if (tableBase == 0)
        return 0;

    const ::gamecore::LayoutPoint* const p4 = reinterpret_cast<const ::gamecore::LayoutPoint*>(layoutPointAddr);
    int16_t index;
    float minVal, maxVal;

    if ((p4->flags & 1) != 0 && loadedCount == 0) {
        maxVal = 0.0f;
        index = p4->animalType;
        minVal = 0.0f;
    } else {
        minVal = p4->radius;
        index = p4->animalType;
        float fovClamp = p4->halfHeight * 0x1.333332p-1f;  // 0x3F199999 (~0.6f, 1 ULP below 0.6f's 0x3F19999A)
        float tableInner = ::kernel::ps2mem::ps2ptr<::gamecore::SmallAnimalType>(
                               static_cast<std::uint32_t>(static_cast<std::int32_t>(index)) * 0x34u + tableBase)
                               ->scatterRadius;
        maxVal = tableInner;
        if (tableInner < minVal) {
            minVal = tableInner;
        }
        if (fovClamp <= tableInner) {
            maxVal = fovClamp;
        }
    }

    {
        float scale = ::kernel::ps2mem::ps2ptr<::gamecore::SmallAnimalType>(
                          static_cast<std::uint32_t>(static_cast<std::int32_t>(index)) * 0x34u + tableBase)
                          ->scatterInnerScale;
        float offset[4];
        AI_GetRandomCylinderOfs(minVal * scale, minVal, maxVal * scale, maxVal, offset);

        // vadd.xyz vf5,vf5,vf6: only x/y/z lanes are updated; w is left untouched.
        (*posInOut)[0] += offset[0];
        (*posInOut)[1] += offset[1];
        (*posInOut)[2] += offset[2];
    }

    return 0;
}

}  // namespace gamecore

#include "lizard.h"
// === end transitional wrapper ===
