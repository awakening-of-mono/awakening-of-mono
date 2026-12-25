#pragma once
#include "../ai/small_manager_work_struct.h"
#include "../script/scr_mode_status_struct.h"
#include "../../manager/collision/collision_point_struct.h"
#include "horse_common_decls.h"
#include <cstdint>
#include "../../kernel/isys/xff_import_backend.h"
#include "../path/user_path_work_retail.h"
#include "../../manager/character/character_class_struct.h"
#include "../script/scr_data_ctrl_work_struct.h"
#include "../script/character_work_struct.h"
#include "../../kernel/isys/sheet_header_struct.h"
#include "../script/scr_interest_struct.h"
#include "../path/path_info_struct.h"

// getPathInfo (GAMECORE 0x401DA258) -- GLOBAL scope, the only scope with a body.
extern intptr_t getPathInfo(void* work);

int* getPathDataAddr(int pathWork, int areaType);

namespace gamecore {

inline uint32_t _sendStopKeyMoveWork(void* charaObj, int baseMoveWorkAddr, std::int32_t slowDown);
inline uint64_t SCRGetFirstObj(uint32_t listAddr);  // 0x4013C3A0

// Exact port of SCRConditionHorseRiddenOn (RETAIL GAMECORE 0x4015B1E8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40154238 -- character class offsets
// UPGRADED: mods -- SCRConditionHorseRiddenOn is hookable
inline bool SCRConditionHorseRiddenOn(int32_t obj) {
    AOM_MOD_HOOK(SCRConditionHorseRiddenOn, obj);
    ::manager::CharacterClass* charClass =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));  // 40154244/48
    int32_t controlledTarget = charClass->controlledTarget;
    return (obj ^ controlledTarget) != 0;  // 40154254/58
}

bool getWayFinish(int scrWork);

std::int32_t perceptionExec(std::uint64_t objectId, void* paramStruct, void* outResult, void* posTransform);

extern "C" std::int32_t (*aomcc_clip_ccdRecFn(std::uint32_t ps2CodeWord))(void*, void*);
inline uint8_t* getNearInterestSmallAnimal(uint8_t* searchParam1,
                                           uint8_t* searchParam2);  // ai/near_interest_small_animal.h

inline bool getWayFinish(int scrWork);
inline std::int32_t perceptionExec(std::uint64_t objectId, void* paramStruct, void* outResult, void* posTransform);
inline void setAttainmentPos(intptr_t pathInfo, const void* pos);
inline void _setExecBaseMoveWork(void* baseMoveWork, std::uint32_t value);
// Exact port of updateInterestWork (RETAIL GAMECORE 0x40222AB0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401FFDA8 -- searches only while idle; falls back to the nearest small animal, flagged at +0xC
// UPGRADED: mods -- updateInterestWork is hookable
inline void updateInterestWork(uint32_t obj, int interestPtr, uint32_t* interestMeta) {
    AOM_MOD_HOOK(updateInterestWork, obj, interestPtr, interestMeta);
    InterestWork* const interest = ::kernel::ps2mem::ps2ptr<InterestWork>(static_cast<std::uint32_t>(interestPtr));
    // Spelled exactly as its one definition, gamecore::_setExecBaseMoveWork(void*,
    // std::uint32_t) (`jr ra` / `sw a1,4(a0)` --
    // a0 is a pointer, a1 a 32-bit word).
    extern int32_t DldSysUndefSymbol;
    const float& interestRadiusSeed = ::interestRadiusSeed();

    // `lw a3,0(a2)` -- loaded ONCE into a3 and reused for the second unpack.
    const uint32_t metaWord = *interestMeta;

    uint32_t packed = metaWord & ::kernel::ps2mem::kBackRefOffsetMask;
    int base = (packed == 0) ? 0 : *reinterpret_cast<int*>(reinterpret_cast<char*>(interestMeta) - packed);

    int typeId = 0;
    if (base != 0 && base != static_cast<int>(DldSysUndefSymbol)) {
        typeId = static_cast<int>(
            ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(base))->dataAdrs);
    }

    packed = metaWord & ::kernel::ps2mem::kBackRefOffsetMask;
    int countBase = (packed == 0) ? 0 : *reinterpret_cast<int*>(reinterpret_cast<char*>(interestMeta) - packed);

    int count = 0;
    if (countBase != 0 && countBase != static_cast<int>(DldSysUndefSymbol)) {
        count = static_cast<int>(
            ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(countBase))->count);
    }

    int matchedIdx = 0;        // sp+0x88
    int matchedPathId = -1;    // sp+0x8C
    bool smallAnimal = false;  // sp+0x90

    int scrWork = static_cast<int>(reinterpret_cast<intptr_t>(getSCRDataCtrlWork(::kernel::ps2mem::ps2ptr<void>(obj))));
    ::gamecore::SCRDataCtrlWork* const scrWorkObj =
        ::kernel::ps2mem::ps2ptr<::gamecore::SCRDataCtrlWork>(static_cast<std::uint32_t>(scrWork));
    int* pathInfo = reinterpret_cast<int*>(::getPathInfo(reinterpret_cast<void*>(static_cast<intptr_t>(scrWork))));

    // The seed cell holds 0xFFFFFFFF: -FLT_MAX on the R5900 (no NaN), so the first c.olt.s
    // accepts any entry radius.  A host float reads it as NaN and accepts none.
    float interestRadius = interestRadiusSeed;
    {
        std::uint32_t u;
        std::memcpy(&u, &interestRadius, 4);
        if ((u & 0x7F800000u) == 0x7F800000u)
            u = (u & 0x80000000u) | 0x7F7FFFFFu;
        std::memcpy(&interestRadius, &u, 4);
    }
    if (interest->interestRec != 0) {
        interestRadius =
            ::kernel::ps2mem::ps2ptr<::gamecore::SCRInterest>(static_cast<std::uint32_t>(interest->interestRec))
                ->radius;
        bool live = true;
        if (interest->isSmallAnimal == 0) {
            int* pathData = ::getPathDataAddr(scrWork, interest->pathId);
            if (pathData == nullptr) {
                interest->interestRec = 0;
                live = false;
            }
        }
        if (live && getWayFinish(scrWork)) {
            int interestWork = interest->interestRec;
            float timer = interest->elapsedTime + gcGlobal()->animeDelta;
            interest->elapsedTime = timer;
            if (::kernel::ps2mem::ps2ptr<::gamecore::SCRInterest>(static_cast<std::uint32_t>(interestWork))->duration <=
                timer) {
                *::kernel::ps2mem::ps2ptr<uint32_t>(
                    static_cast<std::uint32_t>(interestWork + offsetof(::gamecore::SCRInterest, cooldown))) =
                    ::kernel::ps2mem::ps2ptr<::gamecore::SCRInterest>(static_cast<std::uint32_t>(interestWork))
                        ->cooldownInit;
                interest->interestRec = 0;
            } else {
                uint32_t stagePacked =
                    ::kernel::ps2mem::ps2ptr<::gamecore::SCRInterest>(static_cast<std::uint32_t>(interestWork))
                        ->scriptRef;
                uint32_t stageLow = stagePacked & ::kernel::ps2mem::kBackRefOffsetMask;
                int stageBase =
                    (stageLow == 0)
                        ? 0
                        : *reinterpret_cast<int*>(
                              reinterpret_cast<char*>(interestWork + offsetof(::gamecore::SCRInterest, scriptRef)) -
                              stageLow);
                int stageObj = 0;
                if (stageBase != 0 && stageBase != static_cast<int>(DldSysUndefSymbol)) {
                    int stageTbl = static_cast<int>(
                        ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(stageBase))
                            ->type.addr);
                    int stageStride = static_cast<int>(
                        ::kernel::ps2mem::ps2ptr<::kernel::SheetType>(static_cast<std::uint32_t>(stageTbl))
                            ->recordSize);
                    stageObj =
                        static_cast<int>(
                            ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(stageBase))
                                ->dataAdrs) +
                        ((stagePacked >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                            stageStride;
                }
                if (stageObj != 0) {
                    ::manager::CharaCtrlSetScriptCtrlStatus(
                        ::kernel::ps2mem::ps2ptr<void>(obj),
                        ::kernel::ps2mem::ps2ptr<const ::gamecore::ScriptCtrlDef>(static_cast<std::uint32_t>(stageObj))
                            ->statusBit);
                }
            }
        }
    }

    int remaining = count;
    int entryPtr = typeId;
    if (0 < count) {
        do {
            if (0.0f <
                ::kernel::ps2mem::ps2ptr<::gamecore::SCRInterest>(static_cast<std::uint32_t>(entryPtr))->cooldown) {
                float timer =
                    ::kernel::ps2mem::ps2ptr<::gamecore::SCRInterest>(static_cast<std::uint32_t>(entryPtr))->cooldown -
                    gcGlobal()->animeDelta;
                ::kernel::ps2mem::ps2ptr<::gamecore::SCRInterest>(static_cast<std::uint32_t>(entryPtr))->cooldown =
                    timer;
                if (timer <= 0.0f) {
                    *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(
                        entryPtr + offsetof(::gamecore::SCRInterest, cooldown))) = 0xbf800000;
                }
            }
            remaining--;
            entryPtr += 0x18;
        } while (remaining != 0);
    }

    // sp+0x10: the attainment target.  Written only on a match; read only when matchedIdx != 0.
    alignas(16) uint8_t matchedPos[16] = {};
    if (interest->interestRec == 0) {
        int pathCount = pathInfo[0x24];
        int pathIdx = 0;
        int* pathIter = pathInfo;
        if (0 < pathCount) {
            do {
                uintptr_t nodeAddr = static_cast<uintptr_t>(static_cast<uint32_t>(pathIter[6]));
                uint32_t* nodeData = reinterpret_cast<uint32_t*>(nodeAddr);
                if (nodeData != nullptr && *nodeData != 0) {
                    uint32_t nodeIdx = 0;
                    for (;;) {
                        uint32_t nextIdx = nodeIdx + 1;
                        // getInterestPointData's `bltz a1` -- the index is SIGNED in its bounds check.
                        uint64_t entry = reinterpret_cast<uint64_t>(
                            ::manager::getInterestPointData(nodeData, static_cast<int32_t>(nodeIdx)));
                        uint64_t* entryPtr2 = reinterpret_cast<uint64_t*>(entry);
                        int16_t countIdx = *reinterpret_cast<int16_t*>(entryPtr2 + 2);
                        if (countIdx < count && countIdx >= 0) {
                            int entryOff = countIdx * 0x18 + typeId;
                            if (interestRadius < ::kernel::ps2mem::ps2ptr<::gamecore::SCRInterest>(
                                                     static_cast<std::uint32_t>(entryOff))
                                                     ->radius &&
                                ::kernel::ps2mem::ps2ptr<::gamecore::SCRInterest>(static_cast<std::uint32_t>(entryOff))
                                        ->cooldown <= 0.0f) {
                                alignas(16) uint8_t outPos[16];  // sp+0x20
                                std::int32_t perc =
                                    perceptionExec(static_cast<std::uint64_t>(obj),
                                                   reinterpret_cast<void*>(scrWorkObj->perceptionWork), outPos,
                                                   reinterpret_cast<void*>(static_cast<std::uintptr_t>(entry)));
                                if (perc != 0) {
                                    matchedPathId = reinterpret_cast<::gamecore::PathDataHead*>(
                                                        static_cast<std::intptr_t>(*pathIter))
                                                        ->areaType;
                                    matchedIdx = countIdx * 0x18 + typeId;
                                    interestRadius = ::kernel::ps2mem::ps2ptr<::gamecore::SCRInterest>(
                                                         static_cast<std::uint32_t>(matchedIdx))
                                                         ->radius;
                                    vu0::store(matchedPos,
                                               vu0::load(reinterpret_cast<const void*>(static_cast<uintptr_t>(entry))));
                                }
                            }
                        }
                        if (nextIdx >= *nodeData)
                            break;
                        nodeIdx = nextIdx;
                    }
                    pathCount = pathInfo[0x24];
                }
                pathIdx++;
                pathIter += 9;
            } while (pathIdx < pathCount);
        }

        // SCRInterest_SMALLANIMAL: a sect=0 DATA import, one deref to its record.
        const int animalRecord = static_cast<int>(
            ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SCRInterest_SMALLANIMAL")));
        if (interestRadius <
                ::kernel::ps2mem::ps2ptr<::gamecore::SCRInterest>(static_cast<std::uint32_t>(animalRecord))->radius &&
            ::kernel::ps2mem::ps2ptr<::gamecore::SCRInterest>(static_cast<std::uint32_t>(animalRecord))->cooldown <=
                0.0f) {
            uint8_t* const animal = ::gamecore::getNearInterestSmallAnimal(
                reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(obj)), scrWorkObj->perceptionWork);
            if (animal != nullptr) {
                alignas(16) float raised[4];        // sp+0x20
                alignas(16) uint8_t clipOut[0x50];  // sp+0x30
                std::memcpy(raised, animal + 0x20, 16);
                std::memcpy(matchedPos, animal + 0x20, 16);
                raised[1] =
                    raised[1] + reinterpret_cast<const ::gamecore::SmallManagerNode*>(animal)->point20.halfHeight;
                matchedPathId = -1;
                matchedIdx = animalRecord;
                smallAnimal = true;
                const std::int32_t hit = static_cast<std::int32_t>(::manager::ClipCollisionDirectCallBack(
                    reinterpret_cast<int32_t*>(clipOut), raised, reinterpret_cast<float*>(matchedPos),
                    static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->horsePathColiGroup)), nullptr,
                    nullptr, nullptr,
                    aomcc_clip_ccdRecFn(
                        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::playerPlaneJudgeFunc)),
                    nullptr));
                if (hit != 0) {
                    reinterpret_cast<float*>(matchedPos)[1] =
                        reinterpret_cast<const ::manager::CollisionPoint*>(clipOut)->hitPoint[1] +
                        __builtin_bit_cast(float, 0x3DCCCCCCu);
                }
            }
        }
    }

    if (matchedIdx != 0) {
        interest->interestRec = matchedIdx;
        interest->pathId = matchedPathId;
        interest->elapsedTime = 0.0f;
        interest->isSmallAnimal = smallAnimal;
        setAttainmentPos(static_cast<std::intptr_t>(scrWork), matchedPos);
    }

    if (interest->interestRec == 0) {
        _setExecBaseMoveWork(reinterpret_cast<void*>(scrWorkObj->moveCtrlWork), 0u);
        // a0 = the saved obj, a1 = the move ctrl work, a2 = 0 in the delay slot.  The uint32_t
        // return is discarded.
        _sendStopKeyMoveWork(reinterpret_cast<void*>(static_cast<uintptr_t>(obj)),
                             scrWork + offsetof(::gamecore::SCRDataCtrlWork, moveCtrlWork), 0);
    } else {
        _setExecBaseMoveWork(reinterpret_cast<void*>(scrWorkObj->moveCtrlWork), 1u);
    }
}

// Exact port of SCRFuncHorseInterestMain (RETAIL GAMECORE 0x4015B248)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40154298 -- character work offsets
// UPGRADED: mods -- SCRFuncHorseInterestMain is hookable
//   UNRECOVERABLE: t1 ($9) is read at entry and never written, so it IS an incoming argument,
//   but its source-level PARAMETER INDEX is undecidable -- PS2 EABI passes the 6th integer
//   argument in $9, yet this thunk consumes only two values.  CHOICE: modelled as the 2nd
//   parameter.  Tie-breaker: it is the only other value the function uses, and there are no
//   call sites to keep consistent.
inline void SCRFuncHorseInterestMain(uint32_t obj, uint32_t* interestMeta) {
    AOM_MOD_HOOK(SCRFuncHorseInterestMain, obj, interestMeta);
    HorseWork* const horse = static_cast<HorseWork*>(::gamecore::GetSCRCharaAIWorkPtr(
        ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(static_cast<int32_t>(obj)))));
    updateInterestWork(obj, static_cast<int>(reinterpret_cast<intptr_t>(&horse->interest)), interestMeta);
}

// Exact port of SCRConditionHorseInterestExec (RETAIL GAMECORE 0x4015B288)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401542D8 -- character work offsets
// UPGRADED: mods -- SCRConditionHorseInterestExec is hookable
inline bool SCRConditionHorseInterestExec(uint32_t obj) {
    AOM_MOD_HOOK(SCRConditionHorseInterestExec, obj);
    // 401542e0/e4: GetSCRCharaAIWorkPtr(obj) -- ARITY 1, empty delay slot, same spelling the
    // sibling SCRFuncHorseInterestMain uses.
    const HorseWork* const horse = static_cast<const HorseWork*>(
        ::gamecore::GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(obj))));
    // the folded getInterestExec: interest work +0 != 0.
    return horse->interest.interestRec != 0;
}

// Exact port of SRCConditionHorseBossChackAll (PREVIEW GAMECORE 0x40154878).
// UPGRADED: mods -- SRCConditionHorseBossChackAll is hookable
inline bool SRCConditionHorseBossChackAll() {
    AOM_MOD_HOOK(SRCConditionHorseBossChackAll);
    return ::gamecore::SCRGetFirstObj(static_cast<std::uint32_t>(
               reinterpret_cast<std::uintptr_t>(&gcGlobal()->bossGroup))) != 0;  // gcGlobalVar+0x2B8
}

int32_t IsHorseCalled_withFlgOff(void* obj);

inline int32_t IsHorseCalled_withFlgOff(void* obj);

// Exact port of SCRFuncHorseForceScriptKey (RETAIL GAMECORE 0x4015B318)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40154658 -- character work offsets
// UPGRADED: mods -- SCRFuncHorseForceScriptKey is hookable
inline void SCRFuncHorseForceScriptKey(void* scriptObj, uint32_t* packedRef) {
    AOM_MOD_HOOK(SCRFuncHorseForceScriptKey, scriptObj, packedRef);
    // block scope for the same C2668 reason as SCRFuncHorseInterestMain above.
    extern int32_t DldSysUndefSymbol;

    // 40154668/6c: GetSCRCharaAIWorkPtr(scriptObj) -- arity 1, a0 forwarded past the NOP slot.
    // 40154670: t0 = v0, kept live to the store at 0x401546DC.
    HorseWork* const horse = static_cast<HorseWork*>(::gamecore::GetSCRCharaAIWorkPtr(scriptObj));
    int ctrlDef = 0;  // 40154680: a0 = 0
    int sheet = 0;    // 40154684: a2 = 0

    // 40154678/74/7c/88: v0 = word[0] & 0x3FFFF
    uint32_t relOffset = *packedRef & ::kernel::ps2mem::kBackRefOffsetMask;
    // 4015468c/90/94: plain beq, the `subu s0,s0,v0` slot runs either way; the load does not.
    if (relOffset != 0) {
        sheet = *reinterpret_cast<int*>(reinterpret_cast<char*>(packedRef) - relOffset);
    }

    if ((sheet != 0) && (sheet != DldSysUndefSymbol)) {
        int objBase = static_cast<int>(
            ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(sheet))->dataAdrs);  // 401546b4
        int objTable =
            static_cast<int>(::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(sheet))
                                 ->type->recordSize);  // 401546ac/b8
        uint32_t index =
            (*packedRef >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask;  // 401546a8/b0
        ctrlDef = objBase + index * objTable;                                                            // 401546bc/c0
    }

    if (ctrlDef != 0) {
        int keyIndex = static_cast<int>(
            ::kernel::ps2mem::ps2ptr<const ::gamecore::ScriptCtrlDef>(static_cast<std::uint32_t>(ctrlDef))
                ->statusBit);  // 401546cc
        // 401546d0/d4/d8/dc: 64-bit ld / dsllv (count & 63) / or / 64-bit sd.
        horse->forceScriptKey |= (1ULL << (keyIndex & 63));
    }
}

// Exact port of SCRConditionOverHorseLife (RETAIL GAMECORE 0x4015B3E8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40154718 -- character work offsets
// UPGRADED: mods -- SCRConditionOverHorseLife is hookable
// UNRECOVERABLE: the host parameter ORDER between `threshold` and `scriptObj` is undecidable
// from the disassembly.  PS2 EABI draws GPR (a0 = the object) and FP (f12 = the threshold)
// argument registers from independent pools, so (float, void*) and (void*, float) compile to
// byte-identical PS2 code.  CHOICE: float first.  Tie-breaker: it keeps the order this body
// already carried and matches the sibling SCRCondition*AngryValue pair repaired the same way;
// there are no call sites to disagree with it.
inline bool SCRConditionOverHorseLife(float threshold, void* scriptObj) {
    AOM_MOD_HOOK(SCRConditionOverHorseLife, threshold, scriptObj);
    // 40154724/28: GetSCRCharaAIWorkPtr(scriptObj) -- arity 1, a0 forwarded past the FP delay slot.
    const HorseWork* const horse = static_cast<const HorseWork*>(::gamecore::GetSCRCharaAIWorkPtr(scriptObj));
    return threshold <= horse->life;
}

uint32_t nico_playerCheckNippingWithHorseAndWall(uint32_t obj);

inline uint32_t nico_playerCheckNippingWithHorseAndWall(uint32_t obj);
// Exact port of SCRConditionPlayerNippingHorseAndWall (RETAIL GAMECORE 0x4015B420)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40154750 -- script control work offsets
// UPGRADED: mods -- SCRConditionPlayerNippingHorseAndWall is hookable
inline bool SCRConditionPlayerNippingHorseAndWall(void* scriptObj) {
    AOM_MOD_HOOK(SCRConditionPlayerNippingHorseAndWall, scriptObj);
    // definition: horse/player_horse_riding_control.h (gamecore::), 1-arg
    // 40154758/5c: getSCRDataCtrlWork(scriptObj) -- arity 1, a0 forwarded past the NOP slot.
    ::gamecore::SCRDataCtrlWork* work = getSCRDataCtrlWork(scriptObj);
    std::int32_t hitObj = nico_playerCheckNippingWithHorseAndWall(work->playerObj.addr);
    return hitObj != 0;
}

// Exact port of SCRConditionHorseNeighPermission (RETAIL GAMECORE 0x4015B448)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40154818 -- script control work offsets
// UPGRADED: mods -- SCRConditionHorseNeighPermission is hookable
// UNRECOVERABLE: the host parameter ORDER between `interval` and `scriptObj` is undecidable from
// the disassembly.  PS2 EABI draws GPR (a0 = the object) and FP (f12 = the interval) argument
// registers from independent pools, so (float, void*) and (void*, float) compile to
// byte-identical PS2 code.  CHOICE: float first.  Tie-breaker: it keeps the position the float
// already occupied in this body and matches the rest of this repaired family
// (SCRConditionOverHorseLife above, SCRFuncSetAngryValue, SCRConditionLessAngryValue); there are
// no call sites to disagree with it.
inline bool SCRConditionHorseNeighPermission(float interval, void* scriptObj) {
    AOM_MOD_HOOK(SCRConditionHorseNeighPermission, interval, scriptObj);
    // 40154824/28: getSCRDataCtrlWork(scriptObj) -- arity 1, a0 forwarded past the FP delay slot.
    ::gamecore::SCRDataCtrlWork* ctrl = getSCRDataCtrlWork(scriptObj);
    float timer = ctrl->modeTime;
    // 40154838/40/44: v1 = (int)(interval * 10.0f)
    int divisor = static_cast<int>(interval * 10.0f);
    // 4015483c/48/4c: a0 = (int)(timer * 10.0f)
    int timerInt = static_cast<int>(timer * 10.0f);
    // 40154850/54: `beql v1,zero / break 7` -- the host's own idiv raises the same trap, so no
    // guard is written here.  4015485c/64/68: (a0 % v1) == 0.
    return (timerInt % divisor) == 0;
}

extern void setHorseForceScriptKey(uintptr_t obj, uintptr_t keyData);

inline std::int32_t gameflowGetJumpSekiban();
inline void gameflowSetJumpSekiban(uint32_t value);
// Exact port of SCRConditionHorseForceStandby (RETAIL GAMECORE 0x4015BDD8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40154F00 -- returns the jump-sekiban latch itself; the active-boss table test is gone
// UPGRADED: mods -- SCRConditionHorseForceStandby is hookable
inline uint32_t SCRConditionHorseForceStandby() {
    AOM_MOD_HOOK(SCRConditionHorseForceStandby);
    const std::int32_t pending = gameflowGetJumpSekiban();
    gameflowSetJumpSekiban(0);
    return static_cast<uint32_t>(pending);
}

// Exact port of SRCConditionHorseHitColChack (RETAIL GAMECORE 0x4015B908)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40154CF8 -- character work offsets
// UPGRADED: mods -- SRCConditionHorseHitColChack is hookable
inline bool SRCConditionHorseHitColChack(uint32_t obj) {
    AOM_MOD_HOOK(SRCConditionHorseHitColChack, obj);
    // Same call spelling as SCRFuncHorseInterestMain above (canonical void*(void*) form).
    HorseWork* const horse = static_cast<HorseWork*>(
        ::gamecore::GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(obj))));
    return horse->rayHitColAttr != 0;
}

// Exact port of nico_setHorseBridleObjToHorseWork (RETAIL GAMECORE 0x4015BE10)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40155420 -- character work offsets
// UPGRADED: mods -- nico_setHorseBridleObjToHorseWork is hookable
inline void nico_setHorseBridleObjToHorseWork(uint32_t obj, uint32_t bridleObj) {
    AOM_MOD_HOOK(nico_setHorseBridleObjToHorseWork, obj, bridleObj);
    const std::uint32_t aiWork = static_cast<std::uint32_t>(reinterpret_cast<uintptr_t>(
        ::gamecore::GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(obj)))));
    // aiWork is 0 for a horse with no AI work yet; the store then lands in low RAM, as on the PS2.
    ::kernel::ps2mem::ps2ptr<HorseWork>(aiWork)->bridleObj.addr = bridleObj;
}

// Exact port of SRCConditionHorseHitColAttrChack (RETAIL GAMECORE 0x4015B8C0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40154CB0 -- character work offsets
// UPGRADED: mods -- SRCConditionHorseHitColAttrChack is hookable
// UNRECOVERABLE: the SOURCE-LEVEL PARAMETER INDEX of the two values in t0/t1.  The Sony R5900
// EABI passes integer arguments 5..8 in t0..t3, so t0/t1 being live-in proves they ARE incoming
// arguments, but a1/a2/a3 are never read and nothing in the disassembly says whether they are
// unused parameters 2..4 or absent.  CHOICE: model as (obj, mask, expected) — the three values
// the function actually uses, in register order.  Tie-breaker: it is what
// SCRFuncHorseInterestMain above did for the same $9-live-in situation, there are no call sites
// to keep consistent, and a compact form is
// what the rest of this file's SCRCondition* callbacks use.
inline bool SRCConditionHorseHitColAttrChack(uint32_t obj, uint64_t mask, uint64_t expected) {
    AOM_MOD_HOOK(SRCConditionHorseHitColAttrChack, obj, mask, expected);
    HorseWork* const horse = static_cast<HorseWork*>(
        ::gamecore::GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(obj))));
    uint64_t colResult = horse->rayHitColAttr;
    return (expected ^ (colResult & mask)) == 0;
}

// Exact port of SCRFuncHorseAdvertisFlag (RETAIL GAMECORE 0x4015B3B0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401546F0 -- character work offsets
// UPGRADED: mods -- SCRFuncHorseAdvertisFlag is hookable
inline void SCRFuncHorseAdvertisFlag(uint32_t obj, int32_t flag) {
    AOM_MOD_HOOK(SCRFuncHorseAdvertisFlag, obj, flag);
    void* aiWork = ::gamecore::GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(obj)));
    if (aiWork == nullptr)
        return;  // low-memory guard, see above
    static_cast<HorseWork*>(aiWork)->advertisFlag = flag;
}

extern int getPlayerColCont2(uint32_t param);
extern std::int32_t ColCont2_IsColStatus(int32_t colCont, uint64_t statusA, uint64_t statusB);
inline void setAttainmentPos(intptr_t pathInfo, const void* pos);
extern void setAttainmentObj(intptr_t scrWork, intptr_t obj);

// Exact port of SCRFuncSetPlayerAttainForHorse (RETAIL GAMECORE 0x4015BA78)
// UPGRADED: mods -- SCRFuncSetPlayerAttainForHorse is hookable
// UNRECOVERABLE: the TYPE of the third parameter.  a2 is never read, so nothing in the extent
// constrains it; the slot cannot simply be dropped, because a3 and t0 must land where the binary
// reads them.  CHOICE (a choice, not a derivation): int32_t, unnamed use — the tie-breaker is
// that the immediately preceding symbol SCRFuncFromHorceToPlayerSendKey (0x4015B978, ported in
// script/scr_condition/poseidon_ray_event_volume_and_horse_key_send.h:146) also spells its
// full five-GPR frame out rather than eliding an unused slot.
// RETURN void: both exits are register restores and `jr ra`, with v0 left holding whichever
// callee ran last.
//
// The four fixed probes are `ori reg,zero,IMM / dsll32 reg,reg,6`, i.e. IMM << 38 (dsll32 shifts
// by sa+32) — the same constant idiom SCRFuncCerberusChangedCol documents at boss/cerberus.h:311:
//   mask   0xFE00 << 38 = 0x003F800000000000
//   values 0x9600/0x9800/0x9A00/0x9C00 << 38 = 0x0025800000000000 / 0x0026000000000000 /
//                                              0x0026800000000000 / 0x0027000000000000
// They short-circuit exactly like `||`: each `bnel v0,zero` (0x4015BB00 / BB28 / BB50) jumps
// straight to the shared setup at 0x4015BB84, and only the LAST one is a plain
// `beq v0,zero -> 0x4015BBB8` (0x4015BB78).
//
inline void SCRFuncSetPlayerAttainForHorse(void* obj, int32_t pointTypeId, int32_t unread, uint64_t colStatusMask,
                                           uint64_t colStatusValue) {
    AOM_MOD_HOOK(SCRFuncSetPlayerAttainForHorse, obj, pointTypeId, unread, colStatusMask, colStatusValue);
    void* const dataCtrl = ::gamecore::getSCRDataCtrlWork(obj);
    uint8_t* const work = reinterpret_cast<uint8_t*>(dataCtrl);
    ::gamecore::SCRDataCtrlWork* const workObj = reinterpret_cast<::gamecore::SCRDataCtrlWork*>(work);

    // The 16-byte out position at sp+0 that the point search fills.
    alignas(16) uint8_t outPos[16];

    const int32_t colCont2 = getPlayerColCont2(workObj->playerObj.addr);

    bool search;
    int32_t nearTypeId;
    if (ColCont2_IsColStatus(colCont2, colStatusMask, colStatusValue) != 0) {  // 0x4015BABC
        nearTypeId = pointTypeId;  // 0x4015BAC0 `daddu t0,s3,zero` (plain-branch delay slot)
        search = true;
    } else {
        //   0x4015BAE0..0x4015BB78: the same probe four times, each re-fetching the ColCont2.
        constexpr uint64_t MASK = ::manager::kCollisionAttrDpMask;  // 0xFE00 << 38
        search =
            (ColCont2_IsColStatus(getPlayerColCont2(workObj->playerObj.addr), MASK,
                                  ::manager::kCollisionDpSplGerden) != 0)  // 0x9600 << 38   (0x4015BAF0 / BAF8)
            || (ColCont2_IsColStatus(getPlayerColCont2(workObj->playerObj.addr), MASK,
                                     ::manager::kCollisionDpSplGerdenOutLoadF15) !=
                0)  // 0x9800 << 38   (0x4015BB18 / BB20)
            ||
            (ColCont2_IsColStatus(getPlayerColCont2(workObj->playerObj.addr), MASK,
                                  ::manager::kCollisionDpSplGerdenLoadF15) != 0)  // 0x9A00 << 38   (0x4015BB40 / BB48)
            ||
            (ColCont2_IsColStatus(getPlayerColCont2(workObj->playerObj.addr), MASK,
                                  ::manager::kCollisionDpSplGerdenLoadF2) != 0);  // 0x9C00 << 38   (0x4015BB68 / BB70)
        nearTypeId = 32;                                                          // 0x4015BB94 `addiu t0,zero,32`
    }

    if (search) {
        // 0x4015BAC4 / BB04 / BB2C / BB54 / BB80 `lw v0,16508(s2)`, then `lw a2,308(v0)` --
        // both 4-byte PS2 pointer words.
        ::manager::LayoutClass* const holder = workObj->playerLayout.get();
        const uint8_t* const refPos =
            ::kernel::ps2mem::ps2ptr<const uint8_t>(static_cast<std::uint32_t>(holder->posPtr.addr));

        // a3 = 1 is the point mask, t0 = nearTypeId the area filter.
        if (::gamecore::getNearPointPosUserPathWork(  // 0x4015BBA0
                work, outPos, refPos, 1, nearTypeId) != 0) {
            setAttainmentPos(reinterpret_cast<std::intptr_t>(dataCtrl), outPos);
            return;  // 0x4015BBB0
        }
    }

    setAttainmentObj(reinterpret_cast<intptr_t>(dataCtrl), static_cast<intptr_t>(workObj->playerObj.addr));
}

}  // namespace gamecore
