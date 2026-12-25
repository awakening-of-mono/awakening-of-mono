#pragma once
#include "script_tasks_undef_symbol_decl.h"
#include <cstdint>
#include "../../../kernel/isys/xff_import_backend.h"  // resolveImport
#include "../../../manager/character/character_class_struct.h"
#include "../scr_data_ctrl_work_struct.h"
#include "../../boss/boss_chara_work_struct.h"
#include "../../../manager/character/script_class_struct.h"
#include "../scr_base_func_def_struct.h"
#include "../../../kernel/memory/ps2_memory.h"

// rule 4(b) seam for the SCR base-func record word; defined in link/link_bridges.h.
extern "C" inline void aomcc_scr_execBaseFuncRecord(std::uint32_t ps2CodeWord, void* ctx, std::int32_t a1,
                                                    std::int32_t a2, std::int64_t a3, std::int64_t t0, std::uint32_t t1,
                                                    std::uint32_t t2, std::uint32_t t3, std::uint32_t sp0, float f12,
                                                    float f13, float f14, float f15);

namespace gamecore {

// Forward declarations for updateHintWork
extern std::int32_t _gameIWorkChk(int index);
extern void _gameIWorkSet(int32_t index, int32_t value);
// Exact port of execSCRBaseFunc (PREVIEW GAMECORE 0x401FAD98)
// UPGRADED: mods -- execSCRBaseFunc is hookable
// UNRECOVERABLE: the interleaving of the four FLOAT arguments among the nine integer ones in
//   the record's call signature.  PS2 EABI draws GPR and FP argument registers from
//   INDEPENDENT pools, so any ordering that keeps a0-a3/t0-t3 in register order, the ninth on
//   the stack, and f12-f15 in register order compiles to byte-identical PS2 code.  CHOICE,
//   with its tie-breaker: integers first in register order, then the single stack slot, then
//   the floats -- the SAME tie-breaker script/scr_data_system_delete_callback.h and
//   script/scr_condition/exec_condition.h already chose for this identical block, so all
//   three agree.
//
// BRANCH KINDS.  0x401FAE10 and 0x401FAE1C are `beql` (LIKELY): their delay slots
// (`ld s0,16(sp)`, part of the epilogue) run only when the branch is TAKEN, so nothing is
// observable either way.  The back-edge 0x401FAE6C is a PLAIN `bne`, so its delay slot
// `daddu v1,v0,zero` always runs and carries the next function pointer into v1.
//
// The record word is a PS2 code address from SCR data; it runs through the rule-4(b) seam
// aomcc_scr_execBaseFuncRecord (link/link_bridges.h).
inline void execSCRBaseFunc(void* param1, void* funcIdPtr) {
    AOM_MOD_HOOK(execSCRBaseFunc, param1, funcIdPtr);
    // 401fadbc (delay slot): s1 = a0, forwarded unchanged into every record call.
    void* const scriptContext = param1;  // s1
    // a1 is a PS2 address that may be null-based (a caller passes record+8 of a 0 record).
    const uint32_t a1 = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(funcIdPtr));

    // Resolve the packed reference held at a1.
    uint32_t packedField = *::kernel::ps2mem::ps2ptr<const uint32_t>(a1);  // 401fadb0
    uint32_t offset = packedField & ::kernel::ps2mem::kBackRefOffsetMask;  // 401fadb4
    int32_t base = 0;                                                      // 401fadd0
    if (offset != 0) {                                                     // 401fadb8
        base = *::kernel::ps2mem::ps2ptr<const int32_t>(a1 - offset);      // 401fadc0/c8
    }

    // 401fadd4 `beq a0,zero` and 401fade0 `beq a0,v1` both land on the v0 = 0 join.
    int32_t resolvedPtr = 0;  // 401fae08
    if (base != 0 && base != DldSysUndefSymbol) {
        uint32_t indexField =
            (packedField >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask;  // 401fade4/ec
        const ::kernel::SheetHeader* const sheet =
            ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(base));
        int32_t arrayBase = static_cast<int32_t>(sheet->dataAdrs);            // 401fadf0
        int32_t stride = static_cast<int32_t>(sheet->type->recordSize);       // 401fade8, 401fadf4
        resolvedPtr = arrayBase + static_cast<int32_t>(indexField) * stride;  // 401fadf8/fe00
    }

    // The record's call shape -- see the RECORD SHAPE and UNRECOVERABLE notes above.

    uintptr_t rec = static_cast<uintptr_t>(static_cast<uint32_t>(resolvedPtr));  // s0 (401fae0c)
    if (rec == 0)
        return;  // 401fae10 (LIKELY)

    uint32_t funcPtr = reinterpret_cast<const SCRBaseFuncDef*>(rec)->func;  // 401fae18
    if (funcPtr == 0)
        return;  // 401fae1c (LIKELY)

    do {
        // 401fae60 `jalr ra,v1`.  Its delay slot `sw v0,0(sp)` stores the v0 set at
        // 0x401FAE28 (`addiu v0,s0,60`), i.e. &rec+0x3C -- the ninth argument, on the stack.
        const SCRBaseFuncDef* const row = reinterpret_cast<const SCRBaseFuncDef*>(rec);
        aomcc_scr_execBaseFuncRecord(funcPtr,
                                     scriptContext,                                                     // 401fae4c
                                     row->intArg[0],                                                    // 401fae2c
                                     row->intArg[1],                                                    // 401fae30
                                     row->longArg[0],                                                   // 401fae54
                                     row->longArg[1],                                                   // 401fae58
                                     static_cast<uint32_t>(rec + offsetof(SCRBaseFuncDef, refArg[0])),  // 401fae34
                                     static_cast<uint32_t>(rec + offsetof(SCRBaseFuncDef, refArg[1])),  // 401fae3c
                                     static_cast<uint32_t>(rec + offsetof(SCRBaseFuncDef, refArg[2])),  // 401fae44
                                     static_cast<uint32_t>(rec + offsetof(SCRBaseFuncDef, refArg[3])),  // 401fae28/64
                                     row->floatArg[0],                                                  // 401fae38
                                     row->floatArg[1],                                                  // 401fae40
                                     row->floatArg[2],                                                  // 401fae48
                                     row->floatArg[3]);                                                 // 401fae50

        rec += sizeof(SCRBaseFuncDef);                                 // 401fae5c
        funcPtr = reinterpret_cast<const SCRBaseFuncDef*>(rec)->func;  // 401fae68
    } while (funcPtr != 0);  // 401fae6c (PLAIN)
}

// Exact port of updateHintWork (RETAIL GAMECORE 0x40222680)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401FF978 -- class / script control work offsets; the hint index is game int work 14 (preview 16)
// UPGRADED: mods -- updateHintWork is hookable
inline void updateHintWork(uint64_t charaObj) {
    AOM_MOD_HOOK(updateHintWork, charaObj);
    // Get scrDataCtrlWork and point s1 to its hint work
    ::gamecore::SCRDataCtrlWork* scrDataCtrl =
        getSCRDataCtrlWork(reinterpret_cast<void*>(static_cast<uintptr_t>(charaObj)));
    // Check if dataPtr is non-zero
    uint32_t dataPtr = scrDataCtrl->hintData.addr;
    if (dataPtr == 0)
        return;

    // Clear completion flag
    scrDataCtrl->hintPlayed = 0;

    // Check if game work index 14 is valid (not -1)
    std::int32_t iWorkVal = _gameIWorkChk(14);
    if (iWorkVal == -1)
        return;

    // Check if iWorkChk(14) < limit
    iWorkVal = _gameIWorkChk(14);
    int32_t limit = scrDataCtrl->hintCount;
    if (iWorkVal >= limit)
        return;

    // Get fresh scrDataCtrlWork and GetCharacterClass
    ::gamecore::SCRDataCtrlWork* s0 = getSCRDataCtrlWork(reinterpret_cast<void*>(static_cast<uintptr_t>(charaObj)));
    ::manager::CharacterClass* charClass =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(charaObj)));

    // Compare the script-data ctrl mode with the class control mode
    int32_t val740 = static_cast<int32_t>(charClass->controlMode);
    int32_t val4140 = s0->deathStartMotion;
    if (val4140 == val740)
        return;

    // Get current index and calculate entry pointer (28-byte entries)
    iWorkVal = _gameIWorkChk(14);
    uint8_t* entryBase = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(dataPtr));
    uint8_t* entry = entryBase + (iWorkVal * sizeof(SCRHintStatus));
    const SCRHintStatus* const hint = reinterpret_cast<const SCRHintStatus*>(entry);

    // Resolve tagged pointer from entry[0]
    uint32_t packedField = *reinterpret_cast<uint32_t*>(entry);
    uint32_t offset = packedField & ::kernel::ps2mem::kBackRefOffsetMask;
    int32_t base = 0;
    if (offset != 0) {
        base = *reinterpret_cast<int32_t*>(entry - offset);
    }

    // Resolve data pointer if base is valid and not DldSysUndefSymbol
    int32_t resolvedPtr = 0;
    if (base != 0 && base != DldSysUndefSymbol) {
        uint32_t indexField =
            (packedField >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask;
        const ::kernel::SheetHeader* const sheet =
            ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(base));
        int32_t baseP16 = static_cast<int32_t>(sheet->dataAdrs);
        int32_t stride = static_cast<int32_t>(sheet->type->recordSize);
        resolvedPtr = baseP16 + (indexField * stride);
    }

    // First condition check if resolvedPtr is non-zero
    if (resolvedPtr != 0) {
        if (::gamecore::execCondition(charaObj, reinterpret_cast<uint64_t>(entry)) == 0) {
            return;
        }
    }

    int32_t cond2Result =
        static_cast<int32_t>(::gamecore::execCondition(charaObj, reinterpret_cast<uint64_t>(&hint->clearCondition)));

    if (cond2Result != 0) {
        execSCRBaseFunc(reinterpret_cast<void*>(static_cast<uintptr_t>(charaObj)),
                        const_cast<std::uint32_t*>(&hint->clearFunc));

        iWorkVal = _gameIWorkChk(14);
        _gameIWorkSet(14, static_cast<int32_t>(iWorkVal + 1));
        scrDataCtrl->hintPlayCount = 0;
        scrDataCtrl->hintTime = 0.0f;
        return;
    }

    // Timer update path: increment timer by frame delta
    float timer = scrDataCtrl->hintTime;
    float frameDelta = gcGlobal()->animeDelta;  // gcGlobalVar+0x190
    timer += frameDelta;
    scrDataCtrl->hintTime = timer;

    int32_t loopCount = scrDataCtrl->hintPlayCount;

    if (loopCount == 0) {
        // First iteration: check lower bound time
        float lowerBound = hint->firstShowTime;
        if (lowerBound <= timer) {
            // Check condition at entry+4
            if (::gamecore::execCondition(charaObj, reinterpret_cast<uint64_t>(&hint->showCondition)) != 0) {
                scrDataCtrl->hintPlayed = 1;
                loopCount = scrDataCtrl->hintPlayCount;
                scrDataCtrl->hintPlayCount = loopCount + 1;
                scrDataCtrl->hintTime = 0.0f;
            }
        }
    } else if (loopCount > 0) {
        // Subsequent iterations: check upper bound time
        float upperBound = hint->repeatShowTime;
        if (upperBound <= timer) {
            // Check condition at entry+4
            if (::gamecore::execCondition(charaObj, reinterpret_cast<uint64_t>(&hint->showCondition)) != 0) {
                scrDataCtrl->hintPlayed = 1;
                loopCount = scrDataCtrl->hintPlayCount;
                scrDataCtrl->hintPlayCount = loopCount + 1;
                scrDataCtrl->hintTime = 0.0f;
            }
        }
    }
}

// Exact port of createHintWork (RETAIL GAMECORE 0x40222858)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401FFB50 -- script control work offsets
// UPGRADED: mods -- createHintWork is hookable
//   Initializes hint work by resolving hint data pointer and storing it to
//   the hint work (data, size), then clearing its two flags.
inline void createHintWork(void* charaObj, uint32_t* hintDefRef) {
    AOM_MOD_HOOK(createHintWork, charaObj, hintDefRef);
    ::gamecore::SCRDataCtrlWork* scrDataCtrlWork =
        getSCRDataCtrlWork(charaObj);  // 401ffb5c, a0 forwarded (delay slot saves a1)

    // Resolve pointer reference to get data base
    uint32_t offset = *hintDefRef & ::kernel::ps2mem::kBackRefOffsetMask;
    int base = 0;
    if (offset != 0) {
        base = *reinterpret_cast<int*>(reinterpret_cast<uint8_t*>(hintDefRef) - offset);
    }

    uint32_t dataPtr = 0;
    uint32_t sizeOrType = 0;
    if (base != 0 && base != DldSysUndefSymbol) {
        const ::kernel::SheetHeader* const sheet =
            ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(base));
        dataPtr = sheet->dataAdrs;
        sizeOrType = sheet->count;
    }

    // Store resolved hint data to scrDataCtrlWork
    scrDataCtrlWork->hintData.addr = dataPtr;
    scrDataCtrlWork->hintCount = sizeOrType;

    // Clear hint flags
    scrDataCtrlWork->hintPlayCount = 0;
    scrDataCtrlWork->hintTime = 0;
}

// Exact port of SCRFuncMinoCTargetWallReset (RETAIL GAMECORE 0x4016A148)
// UPGRADED: mods -- SCRFuncMinoCTargetWallReset is hookable
inline void SCRFuncMinoCTargetWallReset(void* ctx) {
    AOM_MOD_HOOK(SCRFuncMinoCTargetWallReset, ctx);
    static_cast<::gamecore::MinotaurCWork*>(GetSCRCharaAIWorkPtr(ctx))->targetWallChange = 0;
}

inline void createArrowThrustWork(void* obj, uint8_t* work, int motList);  // player/weapon/arrow_thrust.h

// Exact port of nico_dorminStart (RETAIL GAMECORE 0x4014ADF8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40145310 -- a 0x20-byte work whose +0x10 is an arrow thrust work for SH_SCRArrowThrustMotListDORMIN_P
// UPGRADED: mods -- nico_dorminStart is hookable
inline void nico_dorminStart() {
    AOM_MOD_HOOK(nico_dorminStart);
    void* scriptContext = reinterpret_cast<void*>(
        static_cast<std::uintptr_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread())));

    void* memory = reinterpret_cast<void*>(
        static_cast<uintptr_t>(static_cast<uint32_t>(::kernel::iosCreatePartition(::kernel::rootPtn, 0x53))));

    ::manager::ScriptCharacterClass* workPtr1 =
        ::manager::GetScriptCharacterClass(reinterpret_cast<uint8_t*>(scriptContext));
    workPtr1->ownedMemory = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(memory));

    ::manager::CharaCtrlResetCtrlStatus(scriptContext);
    ::manager::CharaCtrlResetAllScriptCtrlStatus(scriptContext);

    ::manager::ScriptCharacterClass* workPtr2 =
        ::manager::GetScriptCharacterClass(reinterpret_cast<uint8_t*>(scriptContext));
    void* characterWork = _SCRMallocAlign(memory, 0x20, 0x10);
    workPtr2->aiWork.addr = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(characterWork));

    ::manager::CharaCtrlResetCtrlStatus(scriptContext);

    float maxHp = getPlayerMaxHp();
    setPlayerHp(maxHp);

    float maxGrip = getPlayerMaxGrip();
    setPlayerGrip(maxGrip);

    createArrowThrustWork(
        scriptContext, static_cast<uint8_t*>(characterWork) + 0x10,
        static_cast<int>(::kernel::xff_import::resolveImport("SH_SCRArrowThrustMotListDORMIN_P")));  // 4014aea0

    scrRunM(1);

    ::kernel::isysJumpSubThread(::kernel::ps2mem::ps2ptr<void>(::kernel::name_registry::handleOf(
                                    ::kernel::name_registry::fn::gamecore::runPlayerHpDrainLoop)),
                                characterWork);
}
}  // namespace gamecore
