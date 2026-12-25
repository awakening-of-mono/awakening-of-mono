#pragma once
#include "horse_common_decls.h"
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32
#include "../../manager/character/character_class_struct.h"
#include "../../manager/character/script_class_struct.h"
#include "../script/character_work_struct.h"
#include "../../manager/character/script_class_header_struct.h"
#include "../../kernel/isys/sheet_header_struct.h"

namespace manager {
void SetCollisionEdgeLinkDBFinderCollectStatus(uint32_t* finder, uint32_t a1, uint8_t a2, const uint32_t* srcQuad,
                                               uint32_t filterCB, float f12);
}
extern "C" const float YUnitVector[4];

// nico_horseRStart's tail entry, defined at GLOBAL scope in
// ../../collision/task_object_area_loop.h, which gamecore_active.h reaches after this file.
inline void taskObjectAreaLoop(std::uintptr_t aiWork);

namespace gamecore {
extern int32_t g_horseStandByFlag;  // horse/horse.h
inline void setSearchPointMax(::gamecore::UserPathWork* work, int maxValue);
inline void parseHydeObject(void* p1, uint32_t records, int count, void* p4, int mode);

// Exact port of nico_horseRStart (RETAIL GAMECORE 0x40155FC0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401504D8 -- search point max 15, hyde callback, retail AI body and work fields
// UPGRADED: mods -- nico_horseRStart is hookable
inline void nico_horseRStart() {
    AOM_MOD_HOOK(nico_horseRStart);
    using ::kernel::ps2mem::ps2ptr;
    std::uintptr_t obj = static_cast<std::uintptr_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread()));

    std::uintptr_t partition = static_cast<std::uintptr_t>(
        static_cast<uint32_t>(::kernel::iosCreatePartition(::kernel::rootPtn, sizeof(HorseWork) + 0x33)));

    ::manager::ScriptCharacterClass* scc =
        ::manager::GetScriptCharacterClass(ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
    scc->ownedMemory = static_cast<uint32_t>(partition);

    ::manager::CharaCtrlResetCtrlStatus(reinterpret_cast<void*>(obj));
    ::manager::CharaCtrlResetAllScriptCtrlStatus(reinterpret_cast<void*>(obj));

    ::manager::ScriptCharacterClass* scc2 =
        ::manager::GetScriptCharacterClass(ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
    HorseWork* const horse =
        reinterpret_cast<HorseWork*>(_SCRMallocAlign(reinterpret_cast<void*>(partition), sizeof(HorseWork), 0x10));
    scc2->aiWork.addr = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(horse));

    std::uintptr_t scriptClass =
        reinterpret_cast<std::uintptr_t>(::manager::GetScriptClass(ps2ptr<uint8_t>(static_cast<uint32_t>(obj))));
    std::uintptr_t editWork =
        getEditWorkInitData(reinterpret_cast<const ::manager::ScriptClassHeader*>(scriptClass)->editWorkDef);
    horse->bridleObj.addr = 0;
    horse->editData.addr = static_cast<uint32_t>(editWork);

    std::uintptr_t ccls =
        reinterpret_cast<std::uintptr_t>(::manager::GetCharacterClass(ps2ptr<uint8_t>(static_cast<uint32_t>(obj))));
    ::manager::CharacterClass* const cclsObj = reinterpret_cast<::manager::CharacterClass*>(ccls);
    // HOST EQUIV (low-memory boundary): the binary reads *(s0+0xe40) unconditionally, but
    // GetCharacterClass returns 0 for a non-9/0x16 type byte, and a host deref of 0xe40 is in
    // [0,0x10000).  Same guard as the sibling RE in player/player_start.h.
    if (ccls != 0) {
        uint32_t finder = static_cast<uint32_t>(cclsObj->collisionEdgeLinkDB);
        if (finder != 0) {
            ::manager::SetCollisionEdgeLinkDBFinderCollectStatus(
                reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(finder)), 0, 0,
                reinterpret_cast<const uint32_t*>(::YUnitVector),
                ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::scanCollisionGeometryEntries),
                3.0f);
            cclsObj->xzFitVWallFinderEnable = 1;
            cclsObj->xzVWallFinderEnable = 1;
        }
    }

    horse->advertisFlag = 0;

    std::uintptr_t scriptClass2 =
        reinterpret_cast<std::uintptr_t>(::manager::GetScriptClass(ps2ptr<uint8_t>(static_cast<uint32_t>(obj))));
    initScriptDataSystem(reinterpret_cast<void*>(obj),
                         reinterpret_cast<const ::manager::ScriptClassHeader*>(scriptClass2)->scriptDataRef);
    setSearchPointMax(reinterpret_cast<::gamecore::UserPathWork*>(&horse->scrDataCtrlWork10), 15);

    ::manager::CharacterClass* const ccls2 = ::manager::GetCharacterClass(ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
    ccls2->hideFunc = ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::horseHydeObjectCallback);
    g_horseStandByFlag = 0;  // the 0x4022D5A8 cell getHorseStandByMode reads

    // 0x4022FAEC holds 0x7FFFFFFF (no heading), 0x4022FAF0 0xFFFFFFFF (timer unset).
    std::memcpy(&horse->targetHeading, ps2ptr<uint8_t>(cell::gamecore::horseNoHeadingInit), 4);
    horse->angleFromPlayerToHorse = -1.0f;
    horse->standBy = 1;
    horse->unused_422C = 500.0f;
    horse->stillnessTimer = 100.0f;
    horse->life = 100.0f;
    horse->semiAutomaticCtrl = 0;
    horse->runShiftUp = 0;
    horse->walkShiftUp = 0;
    horse->steerDecided = 0;
    horse->rayHitColAttr = 0;
    horse->standSelect = 0;
    horse->prevTurnState = 0;
    horse->turnState = 0;
    horse->turnTime = 0;
    horse->keptSteer = 0;
    for (int i = 0; i < 3; ++i)
        std::memcpy(&horse->accelTimes[i], ps2ptr<uint8_t>(cell::gamecore::horseTimerUnsetInit), 4);
    horse->repeatAccelTime = 0;
    horse->deathTimer = 0;
    horse->forceScriptKey = 0;

    SetCharacterObjControlBypassFunc(
        reinterpret_cast<uint8_t*>(obj),
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::charaAIActionDecision));
    scrRunM(1);

    // Tail `j isysJumpSubThread`: a0 = 0x4015AEF0 (sect1 addend) = taskObjectAreaLoop, a1 = AIWork.
    ::kernel::isysJumpSubThread(reinterpret_cast<void*>(&::taskObjectAreaLoop), horse);
}

// Exact port of horseHydeObjectCallback (RETAIL GAMECORE 0x4015AE90), unnamed FUN_4015ae90
// Name invented: not in the binary
// UPGRADED: mods -- horseHydeObjectCallback is hookable
// The class +0xCC0 callback the retail DispDispObjGroupModel calls with the object and its hide flag.
inline int32_t horseHydeObjectCallback(int32_t obj, int32_t hide) {
    AOM_MOD_HOOK(horseHydeObjectCallback, obj, hide);
    const uint32_t list = ::kernel::xff_import::resolveImport("SH_PlayerHydeObjListHorseHydeList");
    const uint32_t count = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(list)->count;
    if (count != 0) {
        parseHydeObject(reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<uint32_t>(obj))),
                        ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(list)->dataAdrs, static_cast<int>(count),
                        reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<uint32_t>(hide))), 7);
    }
    return 0;
}

// Exact port of nico_blankHorseStart (RETAIL GAMECORE 0x4015B118)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40154170 -- clears the horse stand-by flag
// UPGRADED: mods -- nico_blankHorseStart is hookable
inline void nico_blankHorseStart() {
    AOM_MOD_HOOK(nico_blankHorseStart);
    std::uintptr_t obj = static_cast<std::uintptr_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread()));

    std::uintptr_t partition = static_cast<std::uintptr_t>(
        static_cast<uint32_t>(::kernel::iosCreatePartition(::kernel::rootPtn, sizeof(HorseWork) + 0x33)));

    ::manager::ScriptCharacterClass* scc =
        ::manager::GetScriptCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
    scc->ownedMemory = static_cast<uint32_t>(partition);

    ::manager::CharaCtrlResetCtrlStatus(reinterpret_cast<void*>(obj));           // 401541b0 (a0=s0=obj)
    ::manager::CharaCtrlResetAllScriptCtrlStatus(reinterpret_cast<void*>(obj));  // 401541b8 (a0=s0=obj)

    ::manager::ScriptCharacterClass* scc2 =
        ::manager::GetScriptCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));

    HorseWork* const horse =
        reinterpret_cast<HorseWork*>(_SCRMallocAlign(reinterpret_cast<void*>(partition), sizeof(HorseWork), 0x10));
    scc2->aiWork.addr = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(horse));  // 401541dc

    horse->bridleObj.addr = 0;

    std::uintptr_t ccls = reinterpret_cast<std::uintptr_t>(
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj))));
    ::manager::CharacterClass* const cclsObj = reinterpret_cast<::manager::CharacterClass*>(ccls);

    // HOST EQUIV (low-memory boundary): the binary reads *(s0+0xd7c) unconditionally, but
    // GetCharacterClass returns 0 for a non-9/0x16 type byte, and a host deref of 0xd7c is in
    // [0,0x10000).  Same guard as nico_horseRStart above and player/player_start.h.
    if (ccls != 0) {
        uint32_t finder = static_cast<uint32_t>(cclsObj->collisionEdgeLinkDB);  // 401541f0
        if (finder != 0) {                                                      // 401541f4 beq (plain)
            ::manager::SetCollisionEdgeLinkDBFinderCollectStatus(
                reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(finder)), 0, 0,
                reinterpret_cast<const uint32_t*>(::YUnitVector),
                ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::scanCollisionGeometryEntries),
                3.0f);
            cclsObj->xzFitVWallFinderEnable = 1;  // 40154220
            cclsObj->xzVWallFinderEnable = 1;     // 40154224
        }
    }

    g_horseStandByFlag = 0;  // the 0x4022D5A8 cell getHorseStandByMode reads
    while (true) {
        ::gamecore::scrRun();
    }
}
}  // namespace gamecore
