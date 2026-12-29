#pragma once
#include "../../kernel/isys/sheet_header_struct.h"
#include "stage_layout_struct.h"

#include <cstdint>
#include "stage_data_struct.h"
#include "../../kernel/kernel.h"    // isysGroupForFirst/Next/Exit
#include "../ios/isys_accessors.h"  // getIsysObjData
#include "../../kernel/platform/coop_stream_backend.h"
#include "../../kernel/memory/ps2_memory.h"  // kernel::ps2mem::ps2ptr — sub-64KB routes to the low-RAM shadow
#include "../player/coop_player_backend.h"   // coop: the player context st_controltarget switches
#include "../../manager/character/character_class_struct.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "../../manager/character/script_class_struct.h"
#include "stage_context_struct.h"
#include "stage_data_struct.h"
#include "stage_layout_info_struct.h"

inline int32_t get_cur_camera_target(const char* cameraman);

void processAnimControlEntities();

namespace manager {
inline void sheetMgrNopSegmentIndex(int32_t status);      // 0x402D7F78, asset/sheet_backend.h
inline int sheetMgrChkStageIndexResolve(int stageIndex);  // asset/sheet_mgr_requests.h
}

namespace gamecore {

void envBgmAttributeDispatch();

extern uint16_t g_stageLoadRequestFlag;
extern uint16_t g_stageLoadedFlag;
extern uint32_t* g_stageDataBase;
extern uint32_t& g_stageManagerState;
extern uint32_t& g_stageLayoutData;
extern uint32_t g_worldLayoutSheetSegHeader;
extern int32_t g_stageLoadCounter;
extern int32_t g_currentAreaId;
extern uint32_t& g_bgmEnvTickProckMask;

extern int32_t DldSysUndefSymbol;

extern void initstage(uint64_t param1 = 0, uint64_t param2 = 0, uint64_t param3 = 0, uint64_t param4 = -1,
                      uint64_t param5 = 0, int param6 = 0);
extern void sheetMgrLoadSegmentIndex(int param1, int segment, int* outStatus);
extern void sheetMgrUnloadSegmentIndex(int segId, int segment, int* outStatus);
extern void scrRun();
extern std::int64_t createScriptObj(uint32_t base, uint32_t p1, uint32_t type, uint32_t flags, int priority, int p5,
                                    std::uint64_t parent, int p7);
extern void isysAddGroupWithLinkParam(uint64_t handle, uint32_t p2, int p3, int p4);
extern void* get_main_cameraman();
extern void* get_main_cameraman_camera_obj();
}  // namespace gamecore
// GAMECORE 0x401C5390 (`jr ra` / `lw v0,28(a0)`) -- defined at GLOBAL effective scope
// (camera/cameraman_manager.h:1188).  A `gamecore::get_cur_camera_target(void*)` spelling here
// SHADOWED it for every unqualified call inside namespace gamecore.
int32_t get_cur_camera_target(const char* cameraman);
namespace gamecore {

inline int32_t GetStageContextByPos(StageContext* outContext, uint32_t position);
inline uint32_t GetStageContext(StageContext* outContext);
extern void DebugControl(int32_t obj, int32_t camObj, int32_t modeGlobal, int32_t targetAIControlMode, float f12,
                         float f13, float f14);

// Exact port of stagemanager_checkstageAlreadyLoadRequestedByStrptr (PREVIEW GAMECORE 0x401284F0)
// UPGRADED: mods -- stagemanager_checkstageAlreadyLoadRequestedByStrptr is hookable
inline uint16_t stagemanager_checkstageAlreadyLoadRequestedByStrptr(const uint32_t* strPtr) {
    AOM_MOD_HOOK(stagemanager_checkstageAlreadyLoadRequestedByStrptr, strPtr);
    const uint32_t packed = *strPtr;            // 401284f4
    const uint32_t offset = packed & ::kernel::ps2mem::kBackRefOffsetMask;  // 401284fc

    uint32_t entry = 0;                                                                            // 40128510
    if (offset != 0) {                                                                             // 40128500
        entry = *reinterpret_cast<const uint32_t*>(reinterpret_cast<uintptr_t>(strPtr) - offset);  // 40128504/0c
    }

    uint32_t elem = 0;                                                      // 40128548
    if (entry != 0 && entry != static_cast<uint32_t>(DldSysUndefSymbol)) {  // 40128514 / 40128520
        const uint32_t meta = ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(
                                  static_cast<std::uint32_t>(static_cast<uintptr_t>(entry)))
                                  ->type.addr;  // 40128528
        const uint32_t base = ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(
                                  static_cast<std::uint32_t>(static_cast<uintptr_t>(entry)))
                                  ->dataAdrs;  // 40128530
        const uint32_t stride = ::kernel::ps2mem::ps2ptr<const ::kernel::SheetType>(
                                    static_cast<std::uint32_t>(static_cast<uintptr_t>(meta)))
                                    ->recordSize;            // 40128534
        elem = base + (((packed >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                       stride);  // 40128538/40
    }

    const uint32_t stageData = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(g_stageDataBase));  // 40128554/58
    const uint32_t root = (stageData == static_cast<uint32_t>(DldSysUndefSymbol)) ? 0u : stageData;  // 4012855c/60

    int32_t index;
    if (elem != 0) {          // 4012854c
        uint32_t origin = 0;  // 4012856c
        if (root != 0) {      // 40128568
            origin = ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(
                         static_cast<std::uint32_t>(static_cast<uintptr_t>(root)))
                         ->dataAdrs;  // 40128570
        }
        const int32_t diff = static_cast<int32_t>(elem - origin) >> 2;            // 40128574/7c
        index = static_cast<int32_t>(static_cast<uint32_t>(diff) * 0xCCCCCCCDu);  // 40128588
    } else {
        index = -1;  // 40128590
    }

    uint32_t hit = 0;  // 401285ac
    if (root != 0) {   // 401285a8
        const uint32_t table = ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(
                                   static_cast<std::uint32_t>(static_cast<uintptr_t>(root)))
                                   ->dataAdrs;             // 401285b4
        hit = table + static_cast<uint32_t>(index) * 20u;  // 401285b0/b8/bc/c0
    }
    return ::kernel::ps2mem::ps2ptr<const StageData>(hit)->refCount;  // 401285c8
}

// Exact port of stagemanager_checkstageAlreadyLoadedByStrptr (RETAIL GAMECORE 0x4012CE58)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401285D0 -- asks sheetMgrChkStageIndexResolve instead of reading the record's +0x12
// UPGRADED: mods -- stagemanager_checkstageAlreadyLoadedByStrptr is hookable
inline uint16_t stagemanager_checkstageAlreadyLoadedByStrptr(const uint32_t* strPtr) {
    AOM_MOD_HOOK(stagemanager_checkstageAlreadyLoadedByStrptr, strPtr);
    const uint32_t packed = *strPtr;            // 4012ce68
    const uint32_t offset = packed & ::kernel::ps2mem::kBackRefOffsetMask;  // 4012ce6c

    uint32_t entry = 0;                                                                            // 4012ce80
    if (offset != 0) {                                                                             // 4012ce70
        entry = *reinterpret_cast<const uint32_t*>(reinterpret_cast<uintptr_t>(strPtr) - offset);  // 4012ce74/7c
    }

    uint32_t elem = 0;                                                      // 4012ceb8
    if (entry != 0 && entry != static_cast<uint32_t>(DldSysUndefSymbol)) {  // 4012ce84 / 4012ce90
        const uint32_t meta = ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(
                                  static_cast<std::uint32_t>(static_cast<uintptr_t>(entry)))
                                  ->type.addr;  // 4012ce98
        const uint32_t base = ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(
                                  static_cast<std::uint32_t>(static_cast<uintptr_t>(entry)))
                                  ->dataAdrs;  // 4012cea0
        const uint32_t stride = ::kernel::ps2mem::ps2ptr<const ::kernel::SheetType>(
                                    static_cast<std::uint32_t>(static_cast<uintptr_t>(meta)))
                                    ->recordSize;            // 4012cea4
        elem = base + (((packed >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                       stride);  // 4012cea8/b0
    }

    const uint32_t stageData = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(g_stageDataBase));  // 4012cec4..cc
    const uint32_t root = (stageData == static_cast<uint32_t>(DldSysUndefSymbol)) ? 0u : stageData;  // 4012ced0/d4

    int32_t index;
    if (elem != 0) {          // 4012cebc
        uint32_t origin = 0;  // 4012cedc
        if (root != 0) {      // 4012ced8
            origin = ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(
                         static_cast<std::uint32_t>(static_cast<uintptr_t>(root)))
                         ->dataAdrs;  // 4012cee0
        }
        const int32_t diff = static_cast<int32_t>(elem - origin) >> 2;            // 4012cee4/ec
        index = static_cast<int32_t>(static_cast<uint32_t>(diff) * 0xCCCCCCCDu);  // 4012cef8
    } else {
        index = -1;  // 4012cf00
    }

    return static_cast<uint16_t>(::manager::sheetMgrChkStageIndexResolve(index));  // 4012cf04
}

// Exact port of stagemanager_loadstageByStrptrWithTargetObjectAreaCenter (PREVIEW GAMECORE 0x401286B0)
// (preview GAMECORE 0x401286B0 .. 0x401287DC inclusive, 76 instructions).
// Exact port of stagemanager_loadstageByStrptrWithTargetObjectAreaCenter (PREVIEW GAMECORE 0x401286B0):
// UPGRADED: mods -- stagemanager_loadstageByStrptrWithTargetObjectAreaCenter is hookable
inline void stagemanager_loadstageByStrptrWithTargetObjectAreaCenter(const uint32_t* stageStrPtr,
                                                                     uint64_t targetObjectId) {
    AOM_MOD_HOOK(stagemanager_loadstageByStrptrWithTargetObjectAreaCenter, stageStrPtr, targetObjectId);
    extern int DldSysUndefSymbol;      // a0, the DldSysUndefSymbol word
    extern uint32_t* g_stageDataBase;  // v1 = &SH_StageDataDEFAULT (resolved, or == marker)

    uint8_t* const layoutClass = reinterpret_cast<uint8_t*>(
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(targetObjectId))));

    uint32_t stageEntryU = 0;
    {
        const uint32_t ref = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(stageStrPtr));  // 401286c8
        const ::kernel::ps2mem::BackRef<void> tag = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *::kernel::ps2mem::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
            stageEntryU = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                          tag.index() * ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }
    void* const stageEntry = ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(stageEntryU));

    int32_t stageNumber;
    if (stageEntryU == 0) {
        stageNumber = -1;  // 40128770 addiu s0,zero,-1
    } else {
        uint32_t* v1ext = g_stageDataBase;  // 40128734/3c
        if (::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<uint32_t>(DldSysUndefSymbol)) ==
            v1ext) {  // 40128740/44 xor + movz
            v1ext = nullptr;
        }
        const int32_t tableBase = v1ext ? static_cast<int32_t>(v1ext[4]) : 0;  // 40128750 / 4012874c
        const int32_t wordOffset = (static_cast<int32_t>(static_cast<std::uintptr_t>(stageEntryU)) - tableBase) >>
                                   2;            // 40128754 subu ; 4012875c sra
        stageNumber = wordOffset * -0x33333333;  // 40128768 mult -> LO (*0xCCCCCCCD)
    }

    StageContext context = {};  // 401286b0 addiu sp,sp,-80

    // 4012877c `sw a3,4(sp)` -- the jal's DELAY SLOT, so it lands BEFORE the callee runs.
    context.pos.addr = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(layoutClass));
    GetStageContext(&context);  // 40128778, a0 = sp

    // 40128780..4012879c -- see (1) above.
    int32_t areaId = -1;                                         // 4012879c addiu v1,zero,-1
    if (reinterpret_cast<int32_t&>(stageManagerState()) != 0 &&  // 40128784/88
        reinterpret_cast<int32_t&>(stageLayoutData()) != 0) {    // 40128790/94
        areaId = context.chipIndex;                              // 40128798 lw v1,32(sp)
    }

    const uint32_t scriptGroup = gcGlobal()->rootPtn;  // 401287a0/a8
    // 401287a4 `sll a1,s0,16` then 401287b0 `or a1,a1,v1` -- done on the UNSIGNED value so a
    // negative stageNumber (the 40128770 path) shifts with defined behaviour, exactly as the
    // R5900 `sll` does.
    const uint32_t packedArg = (static_cast<uint32_t>(stageNumber) << 16) | static_cast<uint32_t>(areaId);
    createScriptObj(::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::addStageSlotRefSplit),
                    packedArg,                         // 401287ac/b4 ; 401287a4/b0
                    scriptGroup, 0x1000, 0, 1, 0, 0);  // 401287b8..cc / jal 401287c8
}

// Exact port of GetWorldLayoutSheetSegHeader (PREVIEW GAMECORE 0x40128828):
// UPGRADED: mods -- GetWorldLayoutSheetSegHeader is hookable
inline uint32_t GetWorldLayoutSheetSegHeader() {
    AOM_MOD_HOOK(GetWorldLayoutSheetSegHeader);
    return g_worldLayoutSheetSegHeader;
}

// Exact port of gcGetStageData (PREVIEW GAMECORE 0x40128838)
// UPGRADED: mods -- gcGetStageData is hookable
inline uint32_t* gcGetStageData(int stageNumber) {
    AOM_MOD_HOOK(gcGetStageData, stageNumber);
    extern int DldSysUndefSymbol;      // a1, the DldSysUndefSymbol word
    extern uint32_t* g_stageDataBase;  // v1 = &SH_StageDataDEFAULT (resolved, or == marker)

    uint32_t* undefMarker = ::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<uint32_t>(DldSysUndefSymbol));
    uint32_t* stageTable = g_stageDataBase;

    // xor a1,a1,v1; movz v1,zero,a1 → if a1==v1 then v1=0 (import not resolved)
    if (undefMarker == stageTable) {
        stageTable = nullptr;
    }
    if (stageTable == nullptr) {
        return nullptr;
    }

    // (stageNumber*5)*4 = stageNum*0x14
    int offset = ((stageNumber << 2) + stageNumber) << 2;

    // lw v1,0x10(v1): the stage-data table base is *(SH_StageDataDEFAULT + 0x10),
    // a PS2 address stored as a word; the 1:1 ps2mem map makes it a native pointer.
    return reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(stageTable[4]) + static_cast<uintptr_t>(offset));
}

// Exact port of gcGetNbStages (PREVIEW GAMECORE 0x40128878).
// UPGRADED: mods -- gcGetNbStages is hookable
inline uint32_t gcGetNbStages() {
    AOM_MOD_HOOK(gcGetNbStages);
    extern uint32_t* g_stageDataBase;  // &SH_StageDataDEFAULT (resolved import base)
    extern int DldSysUndefSymbol;

    const uintptr_t base = reinterpret_cast<uintptr_t>(g_stageDataBase);
    if (base == 0 || base == static_cast<uintptr_t>(static_cast<uint32_t>(DldSysUndefSymbol))) {
        return 0;  // 40128894 daddu v0,zero,zero
    }
    return g_stageDataBase[3];  // 40128898 lw v0,12(v1)
}

// Exact port of stagemanager_createsubthread (PREVIEW GAMECORE 0x40128DF8)
// UPGRADED: mods -- stagemanager_createsubthread is hookable
inline uint64_t stagemanager_createsubthread(uint64_t param1, uint64_t param2, int waitFlag) {
    AOM_MOD_HOOK(stagemanager_createsubthread, param1, param2, waitFlag);
    // a2 = *(uint32_t*)(gcGlobalVar + 0x304) -- reloc 0x40128E08 LO16 addend 0x304.
    const uint32_t scriptGroup = gcGlobal()->rootPtn;
    uint64_t threadId = static_cast<uint64_t>(createScriptObj(
        static_cast<uint32_t>(param1), static_cast<uint32_t>(param2), scriptGroup, 0x1000, 0, 1, 0, 0));  // 40128e24

    if (waitFlag != 0) {  // 40128e40 beq s0,zero
        // a1 = GAMECORE .bss (sect11) base 0x4020FA00 + addend 0x4B20.
        isysAddGroupWithLinkParam(threadId, cell::gamecore::stageStreamGroup, 0, 0);  // 40128e48
    }

    return threadId;  // 40128e50 daddu v0,s1
}

// Exact port of stagemanager_loadstage (PREVIEW GAMECORE 0x40128E68)
// UPGRADED: mods -- stagemanager_loadstage is hookable
inline void stagemanager_loadstage(int stageNumber, uint32_t areaId) {
    AOM_MOD_HOOK(stagemanager_loadstage, stageNumber, areaId);
    // a2 = *(uint32_t*)(gcGlobalVar + 0x304) — reloc 0x40128e70 LO16 addend 0x304.
    // NOT the literal 0x40100210 (that was module-base + gcGlobalVar's own sym.addr).
    const uint32_t scriptGroup = gcGlobal()->rootPtn;
    createScriptObj(::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::addStageSlotRefSplit),
                    static_cast<uint32_t>((stageNumber << 16) | static_cast<int>(areaId)), scriptGroup, 0x1000, 0, 1, 0,
                    0);
}

// Exact port of stagemanager_unloadstage (PREVIEW GAMECORE 0x40128EB0)
// UPGRADED: mods -- stagemanager_unloadstage is hookable
inline void stagemanager_unloadstage(uint64_t param) {
    AOM_MOD_HOOK(stagemanager_unloadstage, param);
    // a2 = *(uint32_t*)(gcGlobalVar + 0x304) -- reloc 0x40128EB8 LO16 addend 0x304.
    const uint32_t scriptGroup = gcGlobal()->rootPtn;
    createScriptObj(::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::releaseStageSlotRefFinal),
                    static_cast<uint32_t>(param), scriptGroup, 0x1000, 0, 1, 0, 0);
}

// Exact port of stagemanager_getStageNumberWithStageDataStrptr (PREVIEW GAMECORE 0x40128EF0)
// UPGRADED: mods -- stagemanager_getStageNumberWithStageDataStrptr is hookable
inline int stagemanager_getStageNumberWithStageDataStrptr(const uint32_t* stageStrPtr) {
    AOM_MOD_HOOK(stagemanager_getStageNumberWithStageDataStrptr, stageStrPtr);
    extern int DldSysUndefSymbol;      // a1, the DldSysUndefSymbol word
    extern uint32_t* g_stageDataBase;  // v1ext = &SH_StageDataDEFAULT (resolved, or == marker)

    uint32_t stageDataU = 0;
    {
        const uint32_t ref = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(stageStrPtr));
        const ::kernel::ps2mem::BackRef<void> tag = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *::kernel::ps2mem::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
            stageDataU = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                         tag.index() * ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }
    void* const stageData = ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(stageDataU));
    if (stageDataU == 0) {
        return -1;
    }
    uint32_t* v1ext = g_stageDataBase;
    if (::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<uint32_t>(DldSysUndefSymbol)) == v1ext) {  // xor/movz
        v1ext = nullptr;
    }
    int32_t tableBase = v1ext ? static_cast<int32_t>(v1ext[4]) : 0;  // v0 = *(v1ext + 0x10)
    int32_t wordOffset = (static_cast<int32_t>(static_cast<std::uintptr_t>(stageDataU)) - tableBase) >> 2;
    return static_cast<int32_t>(static_cast<uint32_t>(wordOffset) * 0xCCCCCCCDu);  // mult low word -> the stage number
}

// Exact port of stagemanager_loadstagecore (RETAIL GAMECORE 0x4012C9E0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40128F98 -- no +0x12 loaded flag; the sheet manager's skip info holds it
// UPGRADED: mods -- stagemanager_loadstagecore is hookable
inline void stagemanager_loadstagecore(uint64_t param1, uint64_t param2, uint64_t param3, uint64_t param4) {
    AOM_MOD_HOOK(stagemanager_loadstagecore, param1, param2, param3, param4);
    // HOST EQUIVALENT (32-bit-handle boundary): sp+0 goes into the sheet request record as a PS2
    // word, so the slot is backed by the low-4GB arena, one per call as the stack slot is.
    const std::uintptr_t statusCell = ::kernel::ps2mem::createPartition(0x10, 0x10);
    int* const status = reinterpret_cast<int*>(statusCell);

    uint32_t* sd = gcGetStageData(static_cast<int>(param2));
    uint8_t* stageRec = (sd != nullptr) ? reinterpret_cast<uint8_t*>(sd)
                                        : reinterpret_cast<uint8_t*>(::kernel::ps2mem::ps2lowp<uint8_t>(0x00000000u));

    // lhu v0,0x10(s1); v0++; sh v0,0x10(s1) — refcount increment + store (ALWAYS stored).
    uint16_t* refcountP = &reinterpret_cast<::gamecore::StageData*>(stageRec)->refCount;
    uint16_t refcount = static_cast<uint16_t>(*refcountP + 1);
    *refcountP = refcount;

    if ((refcount & 0xffff) == 1) {
        // First load request for THIS stage - perform actual load.
        sheetMgrLoadSegmentIndex(0, static_cast<int>(param2), status);
        ::manager::sheetMgrNopSegmentIndex(0);

        // Wait for completion (sentinel 0xdeaf)
        while (static_cast<uint32_t>(status[0] - 0xdeaf) > 1) {
            ::gamecore::scrRun();
        }

        if (status[0] != 0xdeb0) {                                             // 4012cabc
            initstage(param1, param2, param3, 0xffffffffffffffff, param4, 0);  // 4012cad4
        }
    }
}

inline void aom_coopBeforeStageUnload(std::int32_t stage);  // link/bridges/coop_second_pair.h

// Exact port of stagemanager_unloadstagecore (RETAIL GAMECORE 0x4012CB00)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401290C0 -- no +0x12 loaded flag; the sheet manager's skip info holds it
// UPGRADED: coop -- P2's objects are unloaded before the last reference to one of their stages goes
// UPGRADED: mods -- stagemanager_unloadstagecore is hookable
inline void stagemanager_unloadstagecore(uint64_t param) {
    AOM_MOD_HOOK(stagemanager_unloadstagecore, param);
    static std::uintptr_t s_status =
        ::kernel::ps2mem::createPartition(0x10, 0x10);  // low-4GB arena: a PS2 word in the sheet request
    int* const status = reinterpret_cast<int*>(s_status);

    // Same descriptor compute + unresolved-table guard as loadstagecore above: when the table is
    // unresolved the disasm does not branch away, it reads/writes +0x10 in sub-64KB main
    // RAM, which must route through the ps2low shadow.
    uint32_t* sd = gcGetStageData(static_cast<int>(param));
    uint8_t* stageRec = (sd != nullptr) ? reinterpret_cast<uint8_t*>(sd)
                                        : reinterpret_cast<uint8_t*>(::kernel::ps2mem::ps2lowp<uint8_t>(0x00000000u));

    // lhu v0,0x10(a0); v0 += 0xffff; sh v0,0x10(a0) — decrement, stored on BOTH paths
    // (the store is the delay slot of an ordinary `bne`, so it always executes).
    uint16_t* refcountP = &reinterpret_cast<::gamecore::StageData*>(stageRec)->refCount;
    uint16_t refcount = static_cast<uint16_t>(*refcountP - 1);
    *refcountP = refcount;

    if (refcount == 0) {
        aom_coopBeforeStageUnload(static_cast<std::int32_t>(param));
        sheetMgrUnloadSegmentIndex(0, param, status);

        // Wait for completion
        while (static_cast<uint32_t>(status[0] - 0xdeaf) > 1) {
            ::gamecore::scrRun();
        }
    }
}

// Exact port of stagemanager_GetStageAlignParam (PREVIEW GAMECORE 0x40129188)
// UPGRADED: mods -- stagemanager_GetStageAlignParam is hookable
inline uint32_t stagemanager_GetStageAlignParam() {
    AOM_MOD_HOOK(stagemanager_GetStageAlignParam);
    return reinterpret_cast<StageLayoutInfo*>(static_cast<uintptr_t>(g_stageManagerState))->alignParam;
}

// Exact port of stagemanager_refleshCurrentArea (RETAIL GAMECORE 0x4012CC60)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40129220 -- the retail .bss lists and gcGlobalVar+0x308
// UPGRADED: coop -- while P2 streams, the near list is the union store
// UPGRADED: mods -- stagemanager_refleshCurrentArea is hookable
inline void stagemanager_refleshCurrentArea() {
    AOM_MOD_HOOK(stagemanager_refleshCurrentArea);
    const int32_t* list = ::kernel::platform::coop::areaStore(0, &stageNearAreaStore());
    while (*list >= 0) {               // 40129240 / 4012929c
        const int32_t area = *list++;  // 4012925c / 40129260
        uint64_t threadId = static_cast<uint64_t>(createScriptObj(
            ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::doubleDispatchCall),
            static_cast<uint32_t>(area),
            gcGlobal()->rootPtn,                                                      // 40129264
            0x1000, 0, 1, 0, 0));                                                     // 4012927c
        isysAddGroupWithLinkParam(threadId, cell::gamecore::stageStreamGroup, 0, 0);  // 40129290
    }
}

// Exact port of stagemanager_getCenterFromAreaId (PREVIEW GAMECORE 0x401292E0)
// UPGRADED: mods -- stagemanager_getCenterFromAreaId is hookable
inline void stagemanager_getCenterFromAreaId(float* outPosition, int areaId) {
    AOM_MOD_HOOK(stagemanager_getCenterFromAreaId, outPosition, areaId);
    const StageLayoutInfo* const base =
        reinterpret_cast<const StageLayoutInfo*>(static_cast<uintptr_t>(g_stageManagerState));
    int32_t gridWidth = base->areasPerRow;

    float cellWidth = base->cellW;
    outPosition[1] = 0.0f;
    outPosition[0] = -(((static_cast<float>(areaId % gridWidth) - static_cast<float>(gridWidth) * 0.5f) * cellWidth) +
                       cellWidth * 0.5f);

    int32_t gridHeight = base->totalRows;
    float cellHeight = base->cellH;
    outPosition[3] = 1.0f;
    outPosition[2] = ((static_cast<float>(areaId / gridWidth) - static_cast<float>(gridHeight) * 0.5f) * cellHeight) +
                     cellHeight * 0.5f;
}

// Exact port of stagemanager_getNbWorldLayoutDatas (PREVIEW GAMECORE 0x40129380)
// UPGRADED: mods -- stagemanager_getNbWorldLayoutDatas is hookable
inline int stagemanager_getNbWorldLayoutDatas() {
    AOM_MOD_HOOK(stagemanager_getNbWorldLayoutDatas);
    if (g_stageManagerState != 0u && g_stageLayoutData != 0u) {
        const StageLayoutInfo* const base =
            reinterpret_cast<const StageLayoutInfo*>(static_cast<uintptr_t>(g_stageManagerState));
        int32_t gridWidth = base->areasPerRow;
        int32_t gridHeight = base->totalRows;
        return gridWidth * gridHeight;
    }
    return 0;
}

// Exact port of initStageLayout (PREVIEW GAMECORE 0x40129650):
// UPGRADED: mods -- initStageLayout is hookable
inline void initStageLayout() {
    AOM_MOD_HOOK(initStageLayout);
    // Original is just: jr ra; nop
}

// Exact port of initWorldLayout (PREVIEW GAMECORE 0x40129660):
// UPGRADED: mods -- initWorldLayout is hookable
inline void initWorldLayout(uint32_t sheetSegHeader) {
    AOM_MOD_HOOK(initWorldLayout, sheetSegHeader);
    g_worldLayoutSheetSegHeader = sheetSegHeader;
}

// Exact port of deleteWorldLayout (PREVIEW GAMECORE 0x40129670):
// UPGRADED: mods -- deleteWorldLayout is hookable
inline void deleteWorldLayout() {
    AOM_MOD_HOOK(deleteWorldLayout);
    g_worldLayoutSheetSegHeader = 0;
}

// Exact port of initGameObject (PREVIEW GAMECORE 0x40129680):
// UPGRADED: mods -- initGameObject is hookable
inline void initGameObject(int gameObjectSheet) {
    AOM_MOD_HOOK(initGameObject, gameObjectSheet);
    int count = static_cast<int>(
        ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(gameObjectSheet))->count);
    int entry = static_cast<int>(
        ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(gameObjectSheet))->dataAdrs);

    while (count > 0) {
        int objectData = 0;
        uint32_t packed =
            ::kernel::ps2mem::ps2ptr<::gamecore::GameObject>(static_cast<std::uint32_t>(entry))->gobjStatRef.word;
        uint32_t offset = packed & ::kernel::ps2mem::kBackRefOffsetMask;

        if (offset != 0) {
            objectData = *::kernel::ps2mem::ps2ptr<int>(static_cast<std::uint32_t>(
                entry + static_cast<int>(offsetof(::gamecore::GameObject, gobjStatRef)) - static_cast<int>(offset)));
        }

        if (objectData == 0 || static_cast<uint32_t>(objectData) == DldSysUndefSymbol) {
            objectData = 0;
        } else {
            objectData =
                static_cast<int>(
                    ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<std::uint32_t>(objectData))
                        ->dataAdrs) +
                static_cast<int>((packed >> ::kernel::ps2mem::kBackRefIndexShift) &
                                 ::kernel::ps2mem::kBackRefIndexMask) *
                    static_cast<int>(
                        ::kernel::ps2mem::ps2ptr<::kernel::SheetType>(
                            ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(objectData))
                                ->type.addr)
                            ->recordSize);
        }

        ::kernel::ps2mem::ps2ptr<::gamecore::GameObject>(static_cast<std::uint32_t>(entry))->loadedObj = 0;
        if (objectData != 0) {
            gStatSetGObjAdrs(::kernel::ps2mem::ps2ptr<void>(static_cast<uint32_t>(objectData)),
                             reinterpret_cast<void*>(static_cast<uintptr_t>(static_cast<uint32_t>(entry))));
        }

        --count;
        entry += 0x14;
    }
}

inline void aom_netPuppetPose(std::uint32_t obj, int coopSlot);   // link/bridges/net_puppet.h
inline bool aom_netPuppetHorse(std::uint32_t obj, int coopSlot);  // link/bridges/net_puppet.h
inline void aom_netColossusPlace(std::uint32_t obj);              // link/bridges/net_colossus.h

// Exact port of st_controltarget (RETAIL GAMECORE 0x4012DF20)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4012A348 -- the playable-control call passes only the time step (gcGlobalVar +0x190)
// UPGRADED: coop -- player 2's objects run in player 2's context; player 2 takes the playable (pad channel 0) arm
// UPGRADED: online -- the control step of a remote player and its horse is skipped; their pose is written from the network;
//   a colossus another machine controls follows that machine's
// UPGRADED: mods -- st_controltarget is hookable
[[noreturn]] inline void st_controltarget() {
    AOM_MOD_HOOK(st_controltarget);
    const int32_t modeGlobal =
        static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->playerControlButtonContext[0]));

    while (true) {
        void* const cameraman = ::gamecore::get_main_cameraman();
        if (cameraman != nullptr) {
            int32_t obj = 0;
            const int32_t camObj = static_cast<int32_t>(
                static_cast<uint32_t>(reinterpret_cast<uintptr_t>(::gamecore::get_main_cameraman_camera_obj())));
            int32_t node = ::kernel::isysGroupForFirst(
                static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->loadObjGroup)));

            while (node != 0) {
                obj = node;  // host isysGroupForFirst/Next return the object handle, not the link node
                const int coopPlayer = ::kernel::platform::coop::playerOfObject(static_cast<uint32_t>(obj));
                const ::kernel::platform::coop::Scope coopScope(coopPlayer);
                if (::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj))) != 0) {
                    bool isCamTarget = false;
                    ::manager::CharacterClass* const cc =
                        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
                    if (cc != nullptr) {
                        cc->controlDef.playerControlled = 0;
                    }

                    // s2=1 sits in the delay slot of `beq s0,zero`, so a null char class still
                    // takes the DebugControl arm.
                    const bool controlled =
                        coopPlayer != 0
                            ? static_cast<uint32_t>(obj) == ::kernel::platform::coop::playerObject(coopPlayer)
                            : obj == ::get_cur_camera_target(static_cast<const char*>(cameraman));
                    if (controlled && (reinterpret_cast<uint32_t&>(::__gameMode()) & 1u) == 0) {
                        isCamTarget = true;
                        if (cc != nullptr) {
                            cc->controlDef.playerControlled = 1;
                        }
                    }

                    if (isCamTarget && ::kernel::platform::coop::isRemote(coopPlayer)) {
                        ::gamecore::aom_netPuppetPose(static_cast<uint32_t>(obj), coopPlayer);
                    } else if (::kernel::platform::coop::isRemote(coopPlayer) &&
                               ::gamecore::aom_netPuppetHorse(static_cast<uint32_t>(obj), coopPlayer)) {
                    } else if (isCamTarget) {
                        const int32_t controlCamObj =
                            coopPlayer != 0 ? static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(
                                                  ::gamecore::get_main_cameraman_camera_obj())))
                                            : camObj;
                        DebugControl(obj, controlCamObj, modeGlobal, ::targetAIControlMode(), gcGlobal()->systemDelta,
                                     gcGlobal()->animeTime, gcGlobal()->animeDelta);
                    } else if (cc != nullptr) {
                        if (cc->characterType == ::manager::kCharacterTypeColossus) {
                            ::gamecore::aom_netColossusPlace(static_cast<uint32_t>(obj));
                            ::manager::ScriptCharacterClass* const scc =
                                ::kernel::ps2mem::ps2ptr<::manager::ScriptCharacterClass>(static_cast<std::uint32_t>(
                                    reinterpret_cast<uintptr_t>(::manager::GetScriptCharacterClass(
                                        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj))))));
                            if (bossExtControl() != 0) {
                                scc->externalControl = 1;
                                ::manager::CharaCtrlPlayableControlExt(obj, camObj, modeGlobal, gcGlobal()->animeDelta);
                            } else {
                                scc->externalControl = 0;
                                ::manager::CharaCtrlAIControl(static_cast<uint32_t>(obj), camObj, gcGlobal()->animeTime,
                                                              gcGlobal()->animeDelta);
                            }
                        } else {
                            ::manager::CharaCtrlAIControl(static_cast<uint32_t>(obj), camObj, gcGlobal()->animeTime,
                                                          gcGlobal()->animeDelta);
                        }
                    }
                }
                node = ::kernel::isysGroupForNext(node);
            }

            if (obj != 0) {
                ::kernel::isysGroupForExit(obj);
            }
        }
        ::gamecore::scrRun();
    }
}

extern "C" void aomcc_stageBoundary_execChangeCallback(std::uint32_t ps2CodeWord, std::uint32_t a0,
                                                       const void* a1);  // link_bridges.h

// Exact port of st_stageboundary (PREVIEW GAMECORE 0x40129F08)
// UPGRADED: mods -- st_stageboundary is hookable
[[noreturn]] inline void st_stageboundary() {
    AOM_MOD_HOOK(st_stageboundary);
    uint64_t ctxOut[8];   // sp+0x00..0x3F -- GetStageContextByPos output record
    uint64_t ctxPrev[8];  // sp+0x40..0x7F -- previous context handed to the change callbacks

    int32_t* const pauseFlag = &stageBoundaryPause();
    uint32_t* const changeFn = &stageBoundaryChangeFn();
    uint64_t* const ctxPlayer =
        ::kernel::ps2mem::ps2ptr<uint64_t>(static_cast<std::uint32_t>(cell::gamecore::stageBoundaryPlayerCtx));
    uint64_t* const ctxCamera = &stageBoundaryCameraCtx();

    while (true) {
        if (*pauseFlag == 0) {
            void* const cameraman = get_main_cameraman();  // 40129f48
            const int32_t camTarget =                      // 40129f50
                ::get_cur_camera_target(reinterpret_cast<const char*>(cameraman));
            const ::manager::CameraContext* const camCtx = ::manager::iosgluGetCameraContext();  // 40129f58

            // ---- pass 1: the camera context's position field (+0x140) ----
            if (::gamecore::GetStageContextByPos(
                    reinterpret_cast<::gamecore::StageContext*>(ctxOut),  // 40129f64
                    static_cast<uint32_t>(reinterpret_cast<uintptr_t>(camCtx->position))) != -1 &&
                static_cast<int32_t>(ctxOut[4]) != static_cast<int32_t>(ctxPlayer[4])) {
                const uint64_t oldStage = ctxPlayer[4];  // ld s0,32(t8)  @0x40129f88
                ctxPlayer[4] = ctxOut[4];                // sd v0,32(t8)  @0x40129f8c
                ctxPrev[0] = ctxPlayer[0];               // ld a1,0(t8)   -> sd 64(sp)
                ctxPrev[1] = ctxPlayer[1];
                ctxPrev[2] = ctxPlayer[2];
                ctxPrev[3] = ctxPlayer[3];
                ctxPrev[4] = oldStage;  // sd s0,96(sp)
                ctxPrev[5] = ctxPlayer[5];
                ctxPrev[6] = ctxPlayer[6];
                ctxPrev[7] = ctxPlayer[7];
                const int32_t newStage =  // lw s1,32(t8)  @0x40129fac
                    static_cast<int32_t>(ctxPlayer[4]);
                ctxPlayer[0] = ctxOut[0];  // sd t1,0(t8)   @0x40129fec
                ctxPlayer[1] = ctxOut[1];
                ctxPlayer[2] = ctxOut[2];
                ctxPlayer[3] = ctxOut[3];
                ctxPlayer[5] = ctxOut[5];
                ctxPlayer[6] = ctxOut[6];
                ctxPlayer[7] = ctxOut[7];  // sd t7,56(t8)  @0x4012a008

                if (newStage != -1) {
                    for (int i = 0; i < 2; ++i) {
                        const uint32_t fn = changeFn[i];
                        if (fn != 0) {
                            aomcc_stageBoundary_execChangeCallback(fn, cell::gamecore::stageBoundaryPlayerCtx, ctxPrev);
                        }
                    }
                }
            }

            // ---- pass 2: the camera TARGET's layout position (+0x134); no callbacks ----
            if (camTarget != 0) {  // beq s2,zero
                ::manager::LayoutClass* const layoutClass = ::manager::GetLayoutClass(
                    ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(camTarget)));  // jal 0x4006f1a0
                const uint32_t targetPos = layoutClass->posPtr.addr;
                if (::gamecore::GetStageContextByPos(reinterpret_cast<::gamecore::StageContext*>(ctxOut), targetPos) !=
                        -1 &&
                    static_cast<int32_t>(ctxOut[4]) != static_cast<int32_t>(ctxCamera[4])) {
                    for (int i = 0; i < 8; ++i)
                        ctxPrev[i] = ctxCamera[i];  // ld t8 -> sd 64(sp)..
                    for (int i = 0; i < 8; ++i)
                        ctxCamera[i] = ctxOut[i];  // ld sp -> sd 0(t8)..
                }
            }
        }

        ::gamecore::scrRun();  // jal 0x40187200
    }
}

inline int gcCreateScriptObj(void* entry, void* parent, int pool, int stackSize, int extraSize, int priority, void* t2);

// Exact port of CreateStageBoundaryManager (RETAIL GAMECORE 0x4012DEE0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4012A308 -- through gcCreateScriptObj with a 0x2000 stack and the "st_stageboundary" name (.data 0x4022F3F0)
// UPGRADED: mods -- CreateStageBoundaryManager is hookable
inline void CreateStageBoundaryManager(int32_t param) {
    AOM_MOD_HOOK(CreateStageBoundaryManager, param);
    gcCreateScriptObj(::kernel::ps2mem::ps2ptr<void>(
                          ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::st_stageboundary)),
                      nullptr, static_cast<int>(::kernel::rootPtn), 0x2000, 0, static_cast<int>(param),
                      ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(cell::gamecore::strStStageboundary)));
}

// Exact port of getWorldLayoutHead (PREVIEW GAMECORE 0x40129640)
// 0x40129648 `lw v0,-25384(v1)`: the cell 0x40209CD8.
// UPGRADED: mods -- getWorldLayoutHead is hookable
inline uint32_t getWorldLayoutHead() {
    AOM_MOD_HOOK(getWorldLayoutHead);
    return stageLayoutData();
}

}  // namespace gamecore

#include "../audio/bgm_script_status.h"

#include "../boss/boss_common.h"
// === end transitional wrapper ===
