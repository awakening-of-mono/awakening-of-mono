#pragma once
#include "../nico/nico_common_decls.h"
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32
#include "../../manager/character/character_class_struct.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "ai_util/animal_work_struct.h"
#include "../../manager/character/script_class_struct.h"
#include "../../manager/character/script_class_header_struct.h"
#include "small_manager_work_struct.h"
#include "../../kernel/isys/sheet_header_struct.h"

namespace gamecore {

// Exact port of Kite_CmpPathPoint (PREVIEW GAMECORE 0x4019BE28)
// UPGRADED: mods -- Kite_CmpPathPoint is hookable
inline int32_t Kite_CmpPathPoint(const int32_t* a, const int32_t* b) {
    AOM_MOD_HOOK(Kite_CmpPathPoint, a, b);
    const KitePathPoint* const pa = reinterpret_cast<const KitePathPoint*>(a);
    const KitePathPoint* const pb = reinterpret_cast<const KitePathPoint*>(b);
    if (pa->areaType != pb->areaType)
        return 0;
    if (pa->pointIdx != pb->pointIdx)
        return 0;
    return 1;
}

// Exact port of Kite_InitKitePathPoint (PREVIEW GAMECORE 0x4019BE58)
// UPGRADED: mods -- Kite_InitKitePathPoint is hookable
inline void Kite_InitKitePathPoint(float* work) {
    AOM_MOD_HOOK(Kite_InitKitePathPoint, work);
    KitePathPoint* const point = reinterpret_cast<KitePathPoint*>(work);
    point->pos[0] = 0.0f;
    point->pos[1] = 0.0f;
    point->pos[2] = 0.0f;
    point->pos[3] = 1.0f;
    point->action = 0;
    point->areaType = -1;
    point->pointIdx = -1;
}

// Exact port of Kite_SetAnimalID_KitePathWork (PREVIEW GAMECORE 0x4019C058)
// UPGRADED: mods -- Kite_SetAnimalID_KitePathWork is hookable
inline void Kite_SetAnimalID_KitePathWork(int32_t* workRaw, int32_t id) {
    AOM_MOD_HOOK(Kite_SetAnimalID_KitePathWork, workRaw, id);
    ::gamecore::KitePathWork* const work = reinterpret_cast<::gamecore::KitePathWork*>(workRaw);
    work->animalId = id;
}

// Exact port of Kite_SetEventIDList (PREVIEW GAMECORE 0x4019C060):
// UPGRADED: mods -- Kite_SetEventIDList is hookable
inline void Kite_SetEventIDList(::gamecore::KitePathWork* kiteWork, int32_t eventId, uint32_t idx) {
    AOM_MOD_HOOK(Kite_SetEventIDList, kiteWork, eventId, idx);
    if (idx < 10) {
        kiteWork->eventIds[idx] = eventId;
    }
}

// Exact port of Kite_InitEventCheck (PREVIEW GAMECORE 0x4019C080).
// UPGRADED: mods -- Kite_InitEventCheck is hookable
inline void Kite_InitEventCheck(int32_t* work) {
    AOM_MOD_HOOK(Kite_InitEventCheck, work);
    KiteEventCheck* const check = reinterpret_cast<KiteEventCheck*>(work);
    check->endedThisFrame = 0;
    check->eventId = -1;
    check->ended = 0;
    check->started = 0;
}

// Exact port of Kite_ResetEventFrameCheck (PREVIEW GAMECORE 0x4019C098):
// UPGRADED: mods -- Kite_ResetEventFrameCheck is hookable
inline void Kite_ResetEventFrameCheck(KiteEventCheck* kiteWork) {
    AOM_MOD_HOOK(Kite_ResetEventFrameCheck, kiteWork);
    kiteWork->endedThisFrame = 0;
    kiteWork->started = 0;
}

// Exact port of Kite_StartEventCheck (PREVIEW GAMECORE 0x4019C0A8):
// UPGRADED: mods -- Kite_StartEventCheck is hookable
inline void Kite_StartEventCheck(int32_t* work, int32_t eventId) {
    AOM_MOD_HOOK(Kite_StartEventCheck, work, eventId);
    KiteEventCheck* const check = reinterpret_cast<KiteEventCheck*>(work);
    check->eventId = eventId;
    check->started = 1;
    check->ended = 0;
}

// Exact port of Kite_EndEventCheck (PREVIEW GAMECORE 0x4019C0C0):
// UPGRADED: mods -- Kite_EndEventCheck is hookable
inline void Kite_EndEventCheck(KiteEventCheck* kiteWork) {
    AOM_MOD_HOOK(Kite_EndEventCheck, kiteWork);
    kiteWork->endedThisFrame = 1;
    kiteWork->ended = 1;
}

// Exact port of Kite_SetAnimalLayout (PREVIEW GAMECORE 0x4019C0D0)
// UPGRADED: mods -- Kite_SetAnimalLayout is hookable
inline void Kite_SetAnimalLayout(float param1, float param2, float param3, float* outWork, const float* posVec) {
    AOM_MOD_HOOK(Kite_SetAnimalLayout, param1, param2, param3, outWork, posVec);
    AnimalLayout* const layout = reinterpret_cast<AnimalLayout*>(outWork);
    std::memcpy(layout->pos, posVec, 16);
    float d1 = param1 - param3;
    if (d1 <= 0.0f)
        d1 = param1;
    layout->radius = d1;
    float d2 = param2 - param3;
    if (d2 <= 0.0f)
        d2 = param2;
    layout->halfHeight = d2;
}

// Exact port of Kite_SetKiteObj (PREVIEW GAMECORE 0x4019C110)
// UPGRADED: mods -- Kite_SetKiteObj is hookable
inline void Kite_SetKiteObj(::gamecore::KitePathWork* kiteWork, int32_t obj) {
    AOM_MOD_HOOK(Kite_SetKiteObj, kiteWork, obj);
    kiteWork->leaderObj = obj;
    kiteWork->childObj = obj;
}

}  // namespace gamecore (closed briefly to declare kernel:: below without nesting gamecore::kernel)

// -- additions for nico_SmallKiteSpecialStart (GAMECORE 0x40198B28) below --------------------
namespace kernel {
int32_t isysGetThisSubThread();
}

void initKiteAnimalWorkStructure(std::uintptr_t kiteAddr);
std::uint32_t resolveSetupRecordScale(std::uintptr_t kite);
void setupAnimalLayout(std::uintptr_t kite);

namespace gamecore {
std::uintptr_t getEditWorkInitData(uint32_t param);
void AI_InitAnimalWork(std::uintptr_t work, uint32_t animalType);
void Kite_InitKitePathWork(float startRange, float endRange, int32_t* work, int32_t objHandle);
void setStabilizeYPathWork(int pathWork, int stabilizeY);
inline std::int32_t AI_PlayerParentFlag(std::uintptr_t parentObj, std::uintptr_t obj);  // ai/ai_judge_predicates.h
inline void
Kite_SucceedKitePathWork(::gamecore::KitePathWork* destPathWork,
                         const ::gamecore::KitePathWork* srcPathWork);  // wildlife/small_kite_special_path.h
inline void deleteUserPathWork(int pathWorkAddr);                       // path/path_work_ops.h

bool canProceedState(std::uintptr_t bat);
}  // namespace gamecore
inline bool checkObjectProximity(int bat);  // 0x4018CA78, stage/check_object_proximity.h
inline int32_t checkPlayerProximityAndCollision(const ::gamecore::BatWork* playerState);  // 0x4018CC50
namespace gamecore {

// Exact port of updateKiteEventGateState (RETAIL GAMECORE 0x4019BB70)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4018DBD0 -- bat work tail moved into the 0x5A0 layout
// UPGRADED: mods -- updateKiteEventGateState is hookable
inline void updateKiteEventGateState(uint8_t* obj) {
    AOM_MOD_HOOK(updateKiteEventGateState, obj);
    ::gamecore::BatWork* const objObj = reinterpret_cast<::gamecore::BatWork*>(obj);
    const int32_t dispatchIndex = objObj->prevMode;  // 424
    if (static_cast<uint32_t>(dispatchIndex) >= 8u)
        return;

    switch (dispatchIndex) {
    case ::gamecore::kBatModePass:
        (objObj->mode = ::gamecore::kBatModeSelectNext, Kite_EndEventCheck(&objObj->eventCheck));
        break;
    case ::gamecore::kBatModeRest:
    case ::gamecore::kBatModeFlyEvent:
        if (canProceedState(reinterpret_cast<std::uintptr_t>(obj)))
            (objObj->mode = ::gamecore::kBatModeSelectNext, Kite_EndEventCheck(&objObj->eventCheck));
        break;
    case ::gamecore::kBatModeWaitAmbush:
    case ::gamecore::kBatModeFlyAmbush:
        if (::checkObjectProximity(static_cast<int>(reinterpret_cast<intptr_t>(obj))))
            (objObj->mode = ::gamecore::kBatModeSelectNext, Kite_EndEventCheck(&objObj->eventCheck));
        break;
    case ::gamecore::kBatModeWaitAttack:
    case ::gamecore::kBatModeAttack:
        if (::checkPlayerProximityAndCollision(objObj))
            (objObj->mode = ::gamecore::kBatModeSelectNext, Kite_EndEventCheck(&objObj->eventCheck));
        break;
    case ::gamecore::kBatModeWaitDefault: {
        const int32_t tag = objObj->controlMode;  // 400
        if (tag == kBatCtrlDefault) {
            objObj->mode = objObj->curPathPoint.action;
            Kite_StartEventCheck(reinterpret_cast<int32_t*>(&objObj->eventCheck), objObj->curPathPoint.pointIdx);
        }
        break;
    }
    default:
        break;
    }
}

// Exact port of nico_SmallKiteSpecialStart (RETAIL GAMECORE 0x401A8FB0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40198B28 -- 0x920 kite work, no user path work (+0x360 cleared), Kite_FreeUserPathWork delete callback
// UPGRADED: mods -- nico_SmallKiteSpecialStart is hookable
inline void nico_SmallKiteSpecialStart() {
    AOM_MOD_HOOK(nico_SmallKiteSpecialStart);
    const std::int32_t self = ::kernel::isysGetThisSubThread();
    void* const selfp = ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(self));
    void* const handle = reinterpret_cast<void*>(static_cast<std::uintptr_t>(
        static_cast<std::uint32_t>(::kernel::iosCreatePartition(::kernel::rootPtn, 0x953))));
    ::manager::GetScriptCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(self)))->ownedMemory =
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(handle));
    ::manager::CharaCtrlResetCtrlStatus(selfp);
    ::manager::CharaCtrlResetAllScriptCtrlStatus(selfp);
    ::manager::ScriptCharacterClass* const container =
        ::manager::GetScriptCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(self)));
    const std::uintptr_t work = reinterpret_cast<std::uintptr_t>(_SCRMallocAlign(handle, 0x920, 0x10));
    ::gamecore::KiteWork* const workObj = reinterpret_cast<::gamecore::KiteWork*>(work);
    container->aiWork.addr = static_cast<std::uint32_t>(work);
    ::manager::CharaCtrlResetCtrlStatus(selfp);
    std::int32_t* const kitePathWork = &workObj->kitePathWork.animalId;
    ::gamecore::KitePathWork* const kitePathWorkObj = reinterpret_cast<::gamecore::KitePathWork*>(kitePathWork);
    const std::uintptr_t scriptClass = reinterpret_cast<std::uintptr_t>(
        ::manager::GetScriptClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(self))));
    const std::uint32_t initData = static_cast<std::uint32_t>(
        getEditWorkInitData(reinterpret_cast<const ::manager::ScriptClassHeader*>(scriptClass)->editWorkDef));
    workObj->editWorkInitData.addr = initData;
    AI_InitAnimalWork(work, ::gamecore::kAnimalKiteSpecial);
    ::initKiteAnimalWorkStructure(work);
    const std::int32_t obj = ::kernel::isysGetThisSubThread();
    const float* const init =
        ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(workObj->editWorkInitData.addr));
    Kite_InitKitePathWork(init[0xE8 / 4], init[0xE4 / 4], kitePathWork, obj);
    Kite_SetAnimalID_KitePathWork(kitePathWork, ::gamecore::kAnimalKiteSpecial);
    ::resolveSetupRecordScale(work);
    workObj->userPathWork.addr = 0;
    ::setupAnimalLayout(work);
    for (std::int32_t i = 0; i < 10; ++i)
        Kite_SetEventIDList(kitePathWorkObj, 7, static_cast<uint32_t>(i));
    ::manager::SetScriptObjDeleteCallBackFunc(
        reinterpret_cast<uint8_t*>(
            static_cast<std::uintptr_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread()))),
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::Kite_FreeUserPathWork),
        static_cast<std::uint32_t>(work));
    ::kernel::isysJumpSubThread(reinterpret_cast<void*>(static_cast<uintptr_t>(::kernel::name_registry::handleOf(
                                    ::kernel::name_registry::fn::gamecore::smallKiteFrameBody))),
                                reinterpret_cast<void*>(work));
}

void AI_GetRandomCylinderOfs(float minR, float maxR, float minH, float maxH, float* out);

// Exact port of KiteInitFunc (RETAIL GAMECORE 0x401A94E0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40198FB8 -- small animal type entries 0x30 -> 0x34; type 17's near radius is 50
// UPGRADED: mods -- KiteInitFunc is hookable
inline std::uintptr_t KiteInitFunc(float* posInOut, std::uintptr_t quat, std::uintptr_t geoOut,
                                   std::uintptr_t layoutPointAddr, std::uintptr_t loadedCount) {
    AOM_MOD_HOOK(KiteInitFunc, posInOut, quat, geoOut, layoutPointAddr, loadedCount);
    using namespace vu0;

    const std::uint32_t tableBase = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(
                                        ::kernel::xff_import::resolveImport("SH_SmallAnimalTypeDEFAULT"))
                                        ->dataAdrs;  // 0x401a94e8
    if (tableBase == 0)
        return 0;  // 0x401a94f8
    if (layoutPointAddr == 0)
        return 0;  // 0x401a9500

    const uint8_t* rec = reinterpret_cast<const uint8_t*>(layoutPointAddr);

    float scatterR, scatterH;
    const int16_t typeIdx = reinterpret_cast<const LayoutPoint*>(rec)->animalType;

    if ((reinterpret_cast<const LayoutPoint*>(rec)->flags & 1) != 0 && loadedCount == 0) {
        // 0x401a9524-952c: skip the table lookup and the type-17 test entirely.
        scatterH = 0.0f;
        scatterR = 0.0f;
    } else {
        scatterR = reinterpret_cast<const LayoutPoint*>(rec)->radius;
        scatterH = reinterpret_cast<const SmallAnimalType*>(static_cast<uintptr_t>(tableBase))[typeIdx].scatterRadius;
        if (scatterH < scatterR)
            scatterR = scatterH;                                                  // 0x401a9560-956c
        if (reinterpret_cast<const LayoutPoint*>(rec)->halfHeight <= scatterH) {  // 0x401a9574-957c
            scatterH = reinterpret_cast<const LayoutPoint*>(rec)->halfHeight;
        }
        if (typeIdx == 17)
            scatterR = 50.0f;  // 0x401a958c-9598
    }

    const float innerScale =
        reinterpret_cast<const SmallAnimalType*>(static_cast<uintptr_t>(tableBase))[typeIdx].scatterInnerScale;

    alignas(16) float ofs[4];
    AI_GetRandomCylinderOfs(scatterR * innerScale, scatterR, scatterH * innerScale, scatterH, ofs);

    vec4f pos = load(posInOut);
    const vec4f delta = load(ofs);
    pos = vadd_xyz(pos, delta);  // vadd.xyz vf5,vf5,vf6 -- .w preserved from pos
    store(posInOut, pos);
    return 0;  // 0x40199094
}

// Exact port of Kite_CreatePathWork (RETAIL GAMECORE 0x401A5F30)
// Name invented: not in the binary
// UPGRADED: mods -- Kite_CreatePathWork is hookable
inline void Kite_CreatePathWork(std::uintptr_t workRaw) {
    AOM_MOD_HOOK(Kite_CreatePathWork, workRaw);
    ::gamecore::KiteWork* const work = reinterpret_cast<::gamecore::KiteWork*>(workRaw);
    const std::uintptr_t thread = static_cast<std::uintptr_t>(::kernel::isysGetThisSubThread());
    const std::uintptr_t kitePathWork = reinterpret_cast<uintptr_t>(&work->kitePathWork);

    if (work->kitePathWork.userPathId >= 0) {
        std::uint32_t path = work->userPathWork.addr;
        if (path == 0) {
            path = static_cast<std::uint32_t>(
                reinterpret_cast<std::uintptr_t>(::kernel::iosMallocAlign(::kernel::rootPtn, 0x3C60, 16)));
            work->userPathWork.addr = path;
        }
        ::gamecore::KiteEditWorkInitData* init = work->editWorkInitData.get();
        createUserPathWork(init->pathCheckRadius, init->pathCheckHeight, thread, path, 2);
        setStabilizeYPathWork(static_cast<int>(work->userPathWork.addr), 1);
        setUserPathMode(static_cast<int>(work->userPathWork.addr), 1);
    }

    ::gamecore::KiteEditWorkInitData* init = work->editWorkInitData.get();
    Kite_InitKitePathWork(init->pathCheckRadius, init->pathCheckHeight, reinterpret_cast<std::int32_t*>(kitePathWork),
                          static_cast<std::int32_t>(thread));
    Kite_SetAnimalID_KitePathWork(reinterpret_cast<std::int32_t*>(kitePathWork), work->animal.type);
}

// Exact port of Kite_UpdateParentAndLeader (RETAIL GAMECORE 0x401A6210)
// Name invented: not in the binary
// UPGRADED: mods -- Kite_UpdateParentAndLeader is hookable
inline void Kite_UpdateParentAndLeader(std::uintptr_t work) {
    AOM_MOD_HOOK(Kite_UpdateParentAndLeader, work);
    ::gamecore::KiteWork* const workObj = reinterpret_cast<::gamecore::KiteWork*>(work);
    const std::int32_t self = ::kernel::isysGetThisSubThread();
    if (workObj->animal.type == ::gamecore::kAnimalKiteAdvertise)
        return;

    if (workObj->moveRequest < kKiteMoveDeath &&
        AI_PlayerParentFlag(static_cast<std::uintptr_t>(self), static_cast<std::uint32_t>(workObj->playerObj)) != 0) {
        if (workObj->playerParented == 0) {
            ::manager::LayoutClass* const layout =
                ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(self)));
            std::int32_t* const node = getSObjNode(self);
            if (node != nullptr)
                setSObjNodeLock(node, 1);
            // 0x401A62B0 `ld v1,56(s1)` against 0x8C00<<22: +0x38 == 0 and +0x3C == 35 in one doubleword.
            if (workObj->kitePathWork.userPathId >= 0 && workObj->isLeader == 0 &&
                workObj->flockState == kKiteFlockFollower)
                Kite_CreatePathWork(work);
            ::gamecore::KiteEditWorkInitData* init = workObj->editWorkInitData.get();
            workObj->flockState = kKiteFlockOnPlayer;
            const std::uintptr_t pos = layout->posPtr.addr;
            workObj->groundY = *reinterpret_cast<float*>(pos + 4) - init->pParentPathHeight;
            workObj->heightCap = layout->posPtr.get()[1];
        }
        workObj->wasPlayerParented = 1;
        workObj->playerParented = 1;
    } else {
        ::manager::CharacterClass* const chara =
            ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(self)));
        if (workObj->playerParented != 0) {
            std::int32_t* const node = getSObjNode(self);
            if (node != nullptr)
                setSObjNodeLock(node, 0);
        }
        workObj->playerParented = 0;
        workObj->heightCap = 3.40282347e+38f;  // sect-8 cell 0x40232358 = 0x7F7FFFFF
        if (workObj->wasPlayerParented != 0 && chara->collisionFinderCount == 0)
            workObj->wasPlayerParented = 0;

        if (workObj->flockState == kKiteFlockOnPlayer) {
            if (workObj->leaderObj == 0 || static_cast<std::int32_t>(workObj->leaderWork.addr) == 0) {
                workObj->flockState = kKiteFlockLeader;
            } else if (Kite_CmpPathPoint(reinterpret_cast<const std::int32_t*>(
                                             &reinterpret_cast<const ::gamecore::KiteWork*>(
                                                  static_cast<std::uintptr_t>(static_cast<std::uint32_t>(
                                                      static_cast<std::int32_t>(workObj->leaderWork.addr))))
                                                  ->curPathPoint),
                                         reinterpret_cast<const std::int32_t*>(&workObj->curPathPoint)) != 0) {
                ::gamecore::KiteWork* const prev = ::kernel::ps2mem::ps2ptr<::gamecore::KiteWork>(
                    static_cast<std::uint32_t>(workObj->leaderWork.addr));
                std::memcpy(&workObj->pendingPathPoint, &prev->pendingPathPoint, 0x20);
                std::memcpy(&workObj->pendingNextPathPoint, &prev->pendingNextPathPoint, 0x20);
                workObj->flockState = kKiteFlockFollower;

                std::int32_t leader = ::kernel::isysGetThisSubThread();
                if (workObj->animal.group08 != -1) {
                    std::int32_t obj = 0;
                    for (std::int32_t it = ::kernel::isysGroupForFirst(
                             static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->animalGroup)));
                         it != 0; it = ::kernel::isysGroupForNext(it)) {
                        obj = it;
                        const std::uintptr_t other =
                            ::manager::GetScriptCharacterClass(
                                ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(obj)))
                                ->aiWork.addr;
                        ::gamecore::KiteWork* const otherObj = reinterpret_cast<::gamecore::KiteWork*>(other);
                        if (other == 0 || otherObj->animal.type != ::gamecore::kAnimalKite)
                            continue;
                        if (otherObj->animal.group08 != workObj->animal.group08)
                            continue;
                        if (otherObj->animal.group04 != workObj->animal.group04)
                            continue;
                        if (otherObj->flockState == kKiteFlockOnPlayer)
                            continue;
                        if (otherObj->moveRequest >= kKiteMoveDeath)
                            continue;
                        leader = obj;
                        break;
                    }
                    if (obj != 0)
                        ::kernel::isysGroupForExit(obj);
                }

                if (leader == self) {
                    workObj->leaderObj = self;
                    workObj->flockState = kKiteFlockLeader;
                    workObj->isLeader = 1;
                    workObj->leaderWork.addr = static_cast<std::int32_t>(static_cast<std::uint32_t>(work));
                } else {
                    Kite_SucceedKitePathWork(&workObj->kitePathWork,
                                             &::kernel::ps2mem::ps2ptr<const ::gamecore::KiteWork>(
                                                  static_cast<std::uint32_t>(workObj->leaderWork.addr))
                                                  ->kitePathWork);
                    if (workObj->kitePathWork.userPathId >= 0 &&
                        static_cast<std::int32_t>(workObj->userPathWork.addr) != 0) {
                        deleteUserPathWork(static_cast<std::int32_t>(workObj->userPathWork.addr));
                        ::kernel::iosFree(::kernel::ps2mem::ps2ptr<void>(
                            static_cast<std::uint32_t>(static_cast<std::int32_t>(workObj->userPathWork.addr))));
                        workObj->userPathWork.addr = 0;
                    }
                }
            }
        }
    }

    if (workObj->animal.type == ::gamecore::kAnimalKiteSpecial)
        return;
    if (workObj->ownPath != 0)
        return;
    const std::uintptr_t prev = static_cast<std::uint32_t>(static_cast<std::int32_t>(workObj->leaderWork.addr));
    ::gamecore::KiteWork* const prevObj = reinterpret_cast<::gamecore::KiteWork*>(prev);
    if (prev == 0)
        return;
    std::memcpy(&workObj->pendingPathPoint, &prevObj->pendingPathPoint, 0x20);
    std::memcpy(&workObj->pendingNextPathPoint, &prevObj->pendingNextPathPoint, 0x20);
    Kite_SucceedKitePathWork(&workObj->kitePathWork, &prevObj->kitePathWork);
}

// Exact port of Kite_FreeUserPathWork (RETAIL GAMECORE 0x401A9600)
// Name invented: not in the binary
// UPGRADED: mods -- Kite_FreeUserPathWork is hookable
inline void Kite_FreeUserPathWork(std::uint32_t obj, std::uint32_t work) {
    AOM_MOD_HOOK(Kite_FreeUserPathWork, obj, work);
    ::gamecore::KiteWork* const workObj = ::kernel::ps2mem::ps2ptr<::gamecore::KiteWork>(work);
    if (work == 0)
        return;
    const std::uint32_t path = workObj->userPathWork.addr;
    if (path == 0)
        return;
    deleteUserPathWork(static_cast<int>(path));
    ::kernel::iosFree(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(workObj->userPathWork.addr)));
}

}  // namespace gamecore
