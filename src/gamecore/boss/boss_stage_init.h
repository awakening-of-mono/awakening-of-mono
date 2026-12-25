#pragma once

#include <cstdint>
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32
#include "../../kernel/isys/sheet_header_struct.h"
#include "../stage/stage_data_struct.h"

namespace kernel {
int32_t isysGetThisSubThread();  // KERNEL 0x4001C5D8
}

namespace gamecore {
extern void scrRun();  // GAMECORE script scheduler yield

// Forward declarations
extern uint32_t* gcGetStageData(int param);  // canonical: src/gamecore/stage/stage_manager.h
extern int DldSysUndefSymbol;
void initlayout(int pool, int layoutData, int areaIndex, uint64_t unusedArg4, int visFlag,
                int teardown);  // body: src/gamecore/stage/stage_layout_load.h

// Forward declarations for NICO script functions
void scrInit(void* self);
namespace manager {
extern "C" inline void scriptIntrAllDeleteJump(void* objPtr);
}
int gcCreateScriptObj(void* entry, void* parent, int stackSize, int workSize, int unused, int priority, void* ctx);

// Exact port of initdefaultaitask (RETAIL GAMECORE 0x40194E88) — all 18 instructions.
// UPGRADED: mods -- initdefaultaitask is hookable
inline void initdefaultaitask() {
    AOM_MOD_HOOK(initdefaultaitask);
    // 40194e94 + its delay slot: isysInitGroup(.bss + 0x17D48) = 0x40233F80 + 0x17D48.
    ::kernel::isysInitGroup(static_cast<int32_t>(cell::gamecore::scriptDispObjGroupHead));

    // 40194ec8 tail call, arguments assembled at 40194e9c..40194ec4.
    gcCreateScriptObj(
        ::kernel::ps2mem::ps2ptr<void>(
            ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::defaultAITaskLoop)),  // a0 entry
        nullptr,                                                                                           // a1 = 0
        static_cast<int>(::kernel::rootPtn),                                                               // a2 rootPtn
        0x1000,                                                                                            // a3 stack
        0,                                                                                                 // t0 = 0
        4,                                                                                            // t1 priority
        ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(cell::gamecore::strStDefaultAI)));  // t2 name
                                                                                                      // "st_defaultAI"
}

// Exact port of _initstage (PREVIEW GAMECORE 0x40187920):
// UPGRADED: mods -- _initstage is hookable
inline void _initstage() {
    AOM_MOD_HOOK(_initstage);
    // 0x40187928: a0 = *(0x4020A334) ; 0x40187930: jal gcGetStageData
    uint32_t* stageData = gcGetStageData(static_cast<int>(initStageDataId()));

    // Extract packed reference from stageData +4   (0x4018793c addiu v0,v0,4 / 0x40187944 lw a3,0(v0))
    // No null test on the stage data: page 0 when it is absent.
    const uint32_t sd = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(stageData));
    uint32_t packedRef = *::kernel::ps2mem::ps2ptr<uint32_t>(sd + offsetof(StageData, layoutRef));

    // Unpack the reference (same pattern as SCR object unpacking)
    uint32_t offset =
        packedRef & ::kernel::ps2mem::kBackRefOffsetMask;  // 0x40187938/40: v1 = 0x0003ffff ; 0x40187950 and
    int objectBase = 0;                     // 0x4018794c daddu a2,zero,zero

    if (offset != 0) {  // 0x40187954 beq v1,zero
        // Get base pointer from relative offset  (0x40187958 subu / 0x4018795c lw a2,0(v0))
        objectBase =
            *::kernel::ps2mem::ps2ptr<int>(sd + static_cast<uint32_t>(offsetof(StageData, layoutRef)) - offset);
    }

    int layoutData = 0;  // 0x40187948 daddu a1,zero,zero

    if (objectBase != 0 && objectBase != DldSysUndefSymbol) {
        // Extract node ID from bits 18-29        (0x40187970 srl v0,a3,18 / 0x40187978 andi 0x0fff)
        uint32_t nodeId = (packedRef >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask;

        int nodeTable = static_cast<int>(
            ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(objectBase))->dataAdrs);
        int nodeSize = static_cast<int>(
            ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(objectBase))->type->recordSize);
        layoutData = nodeTable + static_cast<int>(nodeId) * nodeSize;
    }

    initlayout(static_cast<int>(initStageLayoutId()),     // a0
               layoutData,                                // a1
               static_cast<int>(initStageParam3()),       // a2
               static_cast<uint64_t>(initStageParam4()),  // a3
               static_cast<int>(initStageParam5()),       // t0
               static_cast<int>(initStageParam6()));      // t1
}

inline uint32_t* gcGetStageData(int stageNumber);
// Exact port of initstage (PREVIEW GAMECORE 0x401879C0). Resolves
// the stage-data layout reference via gcGetStageData(stageDataId), then drives initlayout.
// UPGRADED: mods -- initstage is hookable
// 0x401879F4/FC switch sp to GAMECORE .bss 0x40229AB0 (isys fiber stack-swap): rule 4(b), no host counterpart.
void initstage(uint64_t layoutId, uint64_t stageDataId, uint64_t areaIndex, uint64_t unusedArg4, uint64_t visFlag,
               int teardown) {  // 0x401879C0
    AOM_MOD_HOOK(initstage, layoutId, stageDataId, areaIndex, unusedArg4, visFlag, teardown);
    extern int DldSysUndefSymbol;  // link_globals.cpp

    // 0x40187A00..14: the six arguments go to the cells _initstage (0x40187920) re-reads.
    initStageDataId() = static_cast<uint32_t>(stageDataId);
    initStageLayoutId() = static_cast<uint32_t>(layoutId);
    initStageParam3() = static_cast<uint32_t>(areaIndex);
    initStageParam5() = static_cast<uint32_t>(visFlag);
    initStageParam6() = static_cast<uint32_t>(teardown);
    initStageParam4() = static_cast<uint32_t>(unusedArg4);

    // Until the stage's layout segment is streamed these reads give 0 and initlayout early-exits, as on PS2.
    int stageData = static_cast<int>(reinterpret_cast<uintptr_t>(gcGetStageData(static_cast<int>(stageDataId))));
    uint32_t packedRef =
        *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<uint32_t>(stageData + offsetof(StageData, layoutRef)));
    uint32_t offset = packedRef & ::kernel::ps2mem::kBackRefOffsetMask;
    int objectBase = 0;
    if (offset != 0) {
        objectBase = static_cast<int>(*::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<uint32_t>(
            (stageData + static_cast<int>(offsetof(StageData, layoutRef))) - static_cast<int>(offset))));
    }
    int layoutData = 0;
    int dbgNodeTable = 0, dbgNodeSize = 0;
    uint32_t dbgNodeId = 0;
    // Logged BEFORE the derefs below: *(objectBase+8) is the class link and this block
    // derefs *(*(objectBase+8)+0xc), so a stale objectBase faults here and the normal
    // report at the foot of the function never prints.
    AOM_DBG_LOG(
        "[initstage] pre stage=%llu objectBase=0x%08x obj+4=0x%08x obj+8=0x%08x", (unsigned long long)stageDataId,
        (uint32_t)objectBase,
        objectBase ? ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<uint32_t>(objectBase))->nameHash : 0,
        objectBase ? ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(objectBase))->type.addr
                   : 0);
    if (objectBase != 0 && objectBase != DldSysUndefSymbol) {
        uint32_t nodeId = (packedRef >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask;
        int nodeTable = static_cast<int>(
            ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(objectBase))->dataAdrs);
        int nodeSize = static_cast<int>(
            ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(objectBase))->type->recordSize);
        layoutData = nodeTable + static_cast<int>(nodeId) * nodeSize;
        dbgNodeTable = nodeTable;
        dbgNodeSize = nodeSize;
        dbgNodeId = nodeId;
    }
    AOM_DBG_LOG("[initstage] stage=%llu stageData=0x%08x packedRef=0x%08x offset=0x%05x "
                "objectBase=0x%08x nodeTbl=0x%08x nodeSize=0x%x nodeId=0x%x -> layoutData=0x%08x",
                (unsigned long long)stageDataId, (uint32_t)stageData, packedRef, offset, (uint32_t)objectBase,
                (uint32_t)dbgNodeTable, dbgNodeSize, dbgNodeId, (uint32_t)layoutData);
    // 0x40187AA8..BC: a0/a2/a3/t0/t1 reloaded from the cells (lw sign-extends a3); teardown is the teardown flag.
    initlayout(static_cast<int>(initStageLayoutId()), layoutData, static_cast<int>(initStageParam3()),
               static_cast<uint64_t>(static_cast<int64_t>(static_cast<int32_t>(initStageParam4()))),
               static_cast<int>(initStageParam5()), static_cast<int>(initStageParam6()));
}

// Exact port of bossCloudStart (PREVIEW GAMECORE 0x40188290)
// UPGRADED: mods -- bossCloudStart is hookable
// HI16/LO16 against sect 5 symBase 0x40208DF0 + addend 0x155C = 0x4020A34C, the cloud mode word.
void bossCloudStart() {  // 0x40188290
    AOM_MOD_HOOK(bossCloudStart);
    bossCloudState() = 1u;
}

// Exact port of st_boss_status (PREVIEW GAMECORE 0x401883C0):
// UPGRADED: mods -- st_boss_status is hookable
inline void st_boss_status() {
    AOM_MOD_HOOK(st_boss_status);
    intptr_t thisThread = ::kernel::isysGetThisSubThread();
    scrInit(reinterpret_cast<void*>(thisThread));
    ::manager::scriptIntrAllDeleteJump(reinterpret_cast<void*>(thisThread));
    const std::uint32_t deadBossImp = ::kernel::xff_import::resolveImport("ScrIntrDef_DEAD_BOSS");
    // UNRECOVERABLE: the value when the import fails to resolve. The PS2 linker never leaves one
    // unresolved, so the binary has no such path; 0 is a host choice (rule-4(b) XFF-link boundary).
    const unsigned int deadBossObj =
        deadBossImp != 0 ? ::kernel::xff_import::rd32(deadBossImp) : 0u;  // 0x401883f0 lw a0,0(v0)
    ::scriptIntrEntryJump(deadBossObj, static_cast<int32_t>(thisThread),
                          static_cast<int>(cell::gamecore::bossDeadScrIntrContext));  // 0x401883f8
    do {
        ::gamecore::scrRun();
    } while (true);
}

}  // namespace gamecore
