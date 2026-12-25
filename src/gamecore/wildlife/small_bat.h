#pragma once

#include "../ios/isys_accessors.h"
#include "../../kernel/math/vu0_intrinsics.h"
#include <cstdint>
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32
#include <cstring>
#include <cmath>
#include <malloc.h>                                // alloca: the host form of `subu sp,sp,v0`
#include "../../kernel/math/ios_math.h"            // ::kernel::iosGetRandom (KERNEL 0x400117F8)
#include "../../kernel/math/ios_math_constants.h"  // ::YUnitVector (KERNEL 0x40033050)
#include "../../manager/geometry/layout_class_struct.h"
#include "../ai/ai_util/animal_work_struct.h"
#include "../../manager/character/script_class_struct.h"
#include "../../manager/character/script_class_header_struct.h"
#include "../ai/small_manager_work_struct.h"
#include "../../kernel/isys/sheet_header_struct.h"

namespace gamecore {
// Exact port of BatInitFunc (RETAIL GAMECORE 0x4019D5A0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4018F458 -- small animal type entries 0x30 -> 0x34
// UPGRADED: mods -- BatInitFunc is hookable
inline uintptr_t BatInitFunc(float (*posInOut)[4], uintptr_t quat, uintptr_t geoOut, uintptr_t layoutPointAddr,
                             uintptr_t loadedCount) {
    AOM_MOD_HOOK(BatInitFunc, posInOut, quat, geoOut, layoutPointAddr, loadedCount);
    const std::uint32_t tableBase = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(
                                        ::kernel::xff_import::resolveImport("SH_SmallAnimalTypeDEFAULT"))
                                        ->dataAdrs;

    if (layoutPointAddr == 0)
        return 0;
    if (tableBase == 0)
        return 0;

    const ::gamecore::LayoutPoint* const p4 = reinterpret_cast<const ::gamecore::LayoutPoint*>(layoutPointAddr);
    int16_t index;
    float innerVal, outerVal;

    if ((p4->flags & 1) != 0 && loadedCount == 0) {
        outerVal = 0.0f;
        index = p4->animalType;
        innerVal = 0.0f;
    } else {
        innerVal = p4->radius;
        index = p4->animalType;
        outerVal = ::kernel::ps2mem::ps2ptr<::gamecore::SmallAnimalType>(
                       static_cast<std::uint32_t>(index * static_cast<int32_t>(sizeof(::gamecore::SmallAnimalType)) +
                                                  tableBase))
                       ->scatterRadius;
        if (outerVal < innerVal)
            innerVal = outerVal;
        if (p4->halfHeight <= outerVal) {
            outerVal = p4->halfHeight;
        }
    }

    float spread =
        ::kernel::ps2mem::ps2ptr<::gamecore::SmallAnimalType>(
            static_cast<std::uint32_t>(index * static_cast<int32_t>(sizeof(::gamecore::SmallAnimalType)) + tableBase))
            ->scatterInnerScale;
    float offset[4];
    ::gamecore::AI_GetRandomCylinderOfs(innerVal * spread, innerVal, outerVal * spread, outerVal, offset);

    (*posInOut)[0] += offset[0];
    (*posInOut)[1] += offset[1];
    (*posInOut)[2] += offset[2];  // vadd.xyz: w is kept
    return 0;
}

// Exact port of nico_SmallBatStart (RETAIL GAMECORE 0x4019D2B8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4018F1A8 -- 0x5A0 work without an embedded user path work; installs the SmallBat_FreeUserPathWork delete callback
// UPGRADED: mods -- nico_SmallBatStart is hookable
inline void nico_SmallBatStart() {
    AOM_MOD_HOOK(nico_SmallBatStart);
    const std::int32_t self = ::kernel::isysGetThisSubThread();
    const std::uintptr_t partition =
        static_cast<std::uintptr_t>(::kernel::iosCreatePartition(static_cast<int32_t>(::kernel::rootPtn), 1491));
    ::manager::GetScriptCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(self)))->ownedMemory =
        static_cast<std::uint32_t>(partition);
    ::manager::CharaCtrlResetCtrlStatus(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(self)));
    ::manager::CharaCtrlResetAllScriptCtrlStatus(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(self)));

    ::manager::ScriptCharacterClass* const container =
        ::manager::GetScriptCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(self)));
    const std::uintptr_t work =
        reinterpret_cast<std::uintptr_t>(_SCRMallocAlign(reinterpret_cast<void*>(partition), 0x5A0, 0x10));
    ::gamecore::BatWork* const workObj = reinterpret_cast<::gamecore::BatWork*>(work);
    container->aiWork.addr = static_cast<std::uint32_t>(work);
    ::manager::CharaCtrlResetCtrlStatus(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(self)));

    const std::uintptr_t scriptClass = reinterpret_cast<std::uintptr_t>(
        ::manager::GetScriptClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(self))));
    workObj->editWorkInitData.addr =
        getEditWorkInitData(reinterpret_cast<const ::manager::ScriptClassHeader*>(scriptClass)->editWorkDef);
    for (;;) {
        const uint64_t obj = ::gamecore::SCRGetFirstObj(
            static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->playerGroup)));
        workObj->playerObj = static_cast<uint32_t>(obj);
        if (obj != 0)
            break;
        scrRun();
    }

    AI_InitAnimalWork(work, ::gamecore::kAnimalBat);
    AI_InitAnimalOptimize(reinterpret_cast<uintptr_t>(&workObj->optimize));
    workObj->prevMode = 0xFFFFFFFFu;
    workObj->prevState = 0xFFFFFFFFu;
    workObj->ctrlRequest = kBatRequestNone;
    workObj->mode = ::gamecore::kBatModeSelectNext;
    workObj->flockRole = 1;
    workObj->state = ::gamecore::kBatStateRest;
    workObj->prevRequest = ::gamecore::kBatStateRest;
    workObj->request = ::gamecore::kBatStateRest;
    workObj->leaderObj = 0;
    workObj->leaderWork.addr = 0;
    workObj->isLeader = 0;
    reinterpret_cast<std::uint32_t&>(workObj->turnRate) = 0;
    workObj->stateDuration = 0.0f;
    workObj->stateTime = 0.0f;
    workObj->modeDuration = 0.0f;
    workObj->modeTimer = 0.0f;
    workObj->wanderRerollPeriod = 0.0f;
    workObj->wanderRerollTimer = 0.0f;
    workObj->wanderTargetTime = 0.0f;
    vu0::store(workObj->forwardAxis, vu0::load(::ZUnitVector));
    vu0::store(workObj->targetVelocity, vu0::load(::ZeroVector));
    vu0::store(workObj->velocity, vu0::load(::ZeroVector));
    vu0::store(workObj->wanderTarget, vu0::load(::ZeroVector));
    workObj->wanderTargetActive = 0;
    vu0::store(workObj->prevWanderTarget, vu0::load(::ZeroVector));

    Kite_InitKitePathPoint(&workObj->curPathPoint.pos[0]);
    Kite_InitKitePathPoint(&workObj->nextPathPoint.pos[0]);
    Kite_InitKitePathPoint(&workObj->prevPathPoint.pos[0]);
    Kite_InitKitePathPoint(&workObj->pendingPathPoint.pos[0]);
    Kite_InitKitePathPoint(&workObj->pendingNextPathPoint.pos[0]);
    Kite_InitEventCheck(reinterpret_cast<int32_t*>(&workObj->eventCheck));
    workObj->hasPathPoint = 0;
    workObj->leftFlock = 0;
    vu0::store(workObj->wanderOffset, vu0::VF00);

    ::manager::LayoutClass* const layout =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(self)));
    const vu0::vec4f geom =
        vu0::load(::kernel::ps2mem::ps2ptr<const void>(static_cast<std::uint32_t>(layout->posPtr.addr)));
    vu0::store(workObj->homePos, geom);
    vu0::store(workObj->goalPos, geom);
    vu0::store(workObj->goalNextPos, geom);
    vu0::store(workObj->goalFromPos, geom);
    vu0::store(workObj->curPathPoint.pos, geom);
    vu0::store(workObj->prevPathPoint.pos, vu0::load(workObj->homePos));
    workObj->checkImpact = 1;
    workObj->hasPathPoint = 0;
    workObj->leftFlock = 0;
    workObj->playerNearPoint = 0;
    workObj->playerNearPointLatch = 0;
    const float* const init =
        ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(workObj->editWorkInitData.addr));
    vu0::store(workObj->turnAxis, vu0::load(::XUnitVector));
    reinterpret_cast<std::uint32_t&>(workObj->turnAngle) = 0;
    vu0::store(workObj->upAxis, vu0::load(::YUnitVector));
    workObj->userPathWork.addr = 0;

    std::int32_t* const kitePathWork = &workObj->kitePathWork.animalId;
    Kite_InitKitePathWork(init[0x48 / 4], init[0x4C / 4], kitePathWork, self);
    Kite_SetAnimalID_KitePathWork(kitePathWork, 4);
    initKiteAnimalLayout(work);

    ::manager::SetScriptObjDeleteCallBackFunc(
        reinterpret_cast<uint8_t*>(
            static_cast<std::uintptr_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread()))),
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::SmallBat_FreeUserPathWork),
        static_cast<std::uint32_t>(work));
    ::kernel::isysJumpSubThread(reinterpret_cast<void*>(static_cast<std::uintptr_t>(::kernel::name_registry::handleOf(
                                    ::kernel::name_registry::fn::gamecore::characterAIMainLoop))),
                                reinterpret_cast<void*>(work));
}

// Exact port of SmallBat_CreatePathWork (RETAIL GAMECORE 0x4019C1B0)
// Name invented: not in the binary
// UPGRADED: mods -- SmallBat_CreatePathWork is hookable
inline void SmallBat_CreatePathWork(std::uintptr_t workRaw) {
    AOM_MOD_HOOK(SmallBat_CreatePathWork, workRaw);
    ::gamecore::BatWork* const work = reinterpret_cast<::gamecore::BatWork*>(workRaw);
    const std::uintptr_t thread = static_cast<std::uintptr_t>(::kernel::isysGetThisSubThread());
    const std::uintptr_t kitePathWork = reinterpret_cast<uintptr_t>(&work->kitePathWork);

    if (work->kitePathWork.userPathId >= 0) {
        std::uint32_t path = work->userPathWork.addr;
        if (path == 0) {
            path = static_cast<std::uint32_t>(
                reinterpret_cast<std::uintptr_t>(::kernel::iosMallocAlign(::kernel::rootPtn, 0x3C60, 16)));
            work->userPathWork.addr = path;
        }
        ::gamecore::BatEditWorkInitData* init = work->editWorkInitData.get();
        createUserPathWork(init->pathCheckRadius, init->pathCheckHeight, thread, path, 2);
        setStabilizeYPathWork(static_cast<int>(work->userPathWork.addr), 1);
        setUserPathMode(static_cast<int>(work->userPathWork.addr), 1);
    }

    ::gamecore::BatEditWorkInitData* init = work->editWorkInitData.get();
    Kite_InitKitePathWork(init->pathCheckRadius, init->pathCheckHeight, reinterpret_cast<std::int32_t*>(kitePathWork),
                          static_cast<std::int32_t>(thread));
    Kite_SetAnimalID_KitePathWork(reinterpret_cast<std::int32_t*>(kitePathWork), 4);
}

// Exact port of SmallBat_UpdateLeader (RETAIL GAMECORE 0x4019C270)
// Name invented: not in the binary
// UPGRADED: mods -- SmallBat_UpdateLeader is hookable
inline void SmallBat_UpdateLeader(std::uintptr_t work) {
    AOM_MOD_HOOK(SmallBat_UpdateLeader, work);
    ::gamecore::BatWork* const workObj = reinterpret_cast<::gamecore::BatWork*>(work);
    const std::int32_t self = ::kernel::isysGetThisSubThread();
    const std::int32_t wasLeader = workObj->isLeader;
    std::int32_t leader = ::kernel::isysGetThisSubThread();

    if (workObj->animal.group08 != -1) {
        std::int32_t obj = 0;
        for (std::int32_t it = ::kernel::isysGroupForFirst(
                 static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->animalGroup)));
             it != 0; it = ::kernel::isysGroupForNext(it)) {
            obj = it;
            const std::uintptr_t other = ::manager::GetScriptCharacterClass(
                                             ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(obj)))
                                             ->aiWork.addr;
            ::gamecore::BatWork* const otherObj = reinterpret_cast<::gamecore::BatWork*>(other);
            if (other == 0 || otherObj->animal.type != ::gamecore::kAnimalBat)
                continue;
            if (otherObj->animal.group08 != workObj->animal.group08)
                continue;
            if (otherObj->animal.group04 != workObj->animal.group04)
                continue;
            if (otherObj->flockRole == 2)
                continue;
            if (otherObj->state >= ::gamecore::kBatStateDamage)
                continue;
            leader = obj;
            break;
        }
        if (obj != 0)
            ::kernel::isysGroupForExit(obj);
    }
    workObj->leaderObj = leader;

    const std::uint32_t leaderWork =
        ::manager::GetScriptCharacterClass(::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(leader)))
            ->aiWork.addr;
    workObj->leaderWork.addr = leaderWork;

    const std::int32_t leaderId = workObj->leaderObj;
    if (workObj->state < ::gamecore::kBatStateDamage && (leaderId == self || leaderId == 0 || leaderWork == 0)) {
        workObj->flockRole = 0;
        workObj->leftFlock = 1;
        workObj->isLeader = 1;
        if (wasLeader == 0)
            SmallBat_CreatePathWork(work);
    } else {
        workObj->isLeader = 0;
        workObj->flockRole = 1;
        if (wasLeader != 0 && workObj->kitePathWork.userPathId >= 0 && workObj->userPathWork.addr != 0) {
            deleteUserPathWork(static_cast<int>(workObj->userPathWork.addr));
            ::kernel::iosFree(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(workObj->userPathWork.addr)));
            workObj->userPathWork.addr = 0;
        }
    }

    if (workObj->leftFlock != 0)
        return;
    const std::uintptr_t src = workObj->leaderWork.addr;
    ::gamecore::BatWork* const srcObj = reinterpret_cast<::gamecore::BatWork*>(src);
    if (src == 0)
        return;
    std::memcpy(workObj->pathPoints, srcObj->pathPoints, 0xA0);
    workObj->mode = srcObj->mode;
    Kite_SucceedKitePathWork(&workObj->kitePathWork, &srcObj->kitePathWork);
}

// Exact port of SmallBat_FreeUserPathWork (RETAIL GAMECORE 0x4019D550)
// Name invented: not in the binary
// UPGRADED: mods -- SmallBat_FreeUserPathWork is hookable
inline void SmallBat_FreeUserPathWork(std::uint32_t obj, std::uint32_t work) {
    AOM_MOD_HOOK(SmallBat_FreeUserPathWork, obj, work);
    ::gamecore::BatWork* const workObj = ::kernel::ps2mem::ps2ptr<::gamecore::BatWork>(work);
    if (work == 0)
        return;
    const std::uint32_t path = workObj->userPathWork.addr;
    if (path == 0)
        return;
    deleteUserPathWork(static_cast<int>(path));
    ::kernel::iosFree(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(workObj->userPathWork.addr)));
}

}  // namespace gamecore

#include "../ai/ai_debug.h"
#include "../motion/land_motion_offset.h"

#include "../boss/boss_common.h"
#include "../nico/nico_script_funcs.h"

#include "../boss/bird.h"
// === end transitional wrapper ===
