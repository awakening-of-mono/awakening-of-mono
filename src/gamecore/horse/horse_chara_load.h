#pragma once
#include "horse_common_decls.h"
#include "../../kernel/isys/sheet_header_struct.h"
#include <cstdint>
#include "../../kernel/memory/ps2_memory.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "../stage/stage_layout_struct.h"
#include "../../kernel/isys/sheet_header_struct.h"
#include "horse_type_struct.h"

namespace gamecore {

extern "C" uint32_t SH_HorseTypeDEFAULT[10];

// Forward declaration: gStatRestartHorseChara is called by gStatReloadHorseChara below
// but defined later in this file. Declare here to satisfy ordering requirements.
inline void gStatRestartHorseChara();

// Exact port of gStatReloadHorseChara (PREVIEW GAMECORE 0x401166E8)
// UPGRADED: mods -- gStatReloadHorseChara is hookable
inline void gStatReloadHorseChara() {
    AOM_MOD_HOOK(gStatReloadHorseChara);
    extern std::int32_t _omakeSelectFlagChk(int flagId);  // canonical: save_data.h
    gStatRestartHorseChara();                             // 4011670c jal 0x401171f8

    const int32_t listCount = static_cast<int32_t>(SH_HorseTypeDEFAULT[3]);  // 40116718 lw s1,12(v0)
    const uint32_t listBase = SH_HorseTypeDEFAULT[4];                        // 4011671c lw s3,16(v0)

    uint32_t sel = listBase;  // 40116750 daddu v1,s3,zero
    for (int32_t i = 0, e = listCount - 1; i < e; ++i) {
        const uint32_t entry = listBase + 20u + 20u * static_cast<uint32_t>(i);
        if (_omakeSelectFlagChk(::kernel::ps2mem::ps2ptr<HorseType>(entry)->selectFlag) != 0) {
            sel = entry;  // 4011673c daddu v1,s0,zero
            break;
        }
    }

    if (::kernel::ps2mem::ps2ptr<HorseType>(sel)->charaStageId == g_currentHorseCharaId) {  // 40116758/5c/60
        return;
    }

    uint32_t sel2 = listBase;  // 401167a0 daddu a1,s3,zero
    for (int32_t i = 0, e = listCount - 1; i < e; ++i) {
        const uint32_t entry = listBase + 20u + 20u * static_cast<uint32_t>(i);
        if (_omakeSelectFlagChk(::kernel::ps2mem::ps2ptr<HorseType>(entry)->selectFlag) != 0) {  // 40116788 bne
            sel2 = entry;
            break;
        }
    }

    const int32_t currentHorseId = g_currentHorseCharaId;                 // 401167a4 lw a0,-26796(s4)
    const int32_t newHorseId = ::kernel::ps2mem::ps2ptr<HorseType>(sel2)->charaStageId;  // 401167ac lw s0,0(a1) (delay)
    bool skipLoad = false;
    if (currentHorseId != 0) {  // 401167a8 beq a0,zero
        if (newHorseId == currentHorseId) {
            skipLoad = true;  // 401167b0 beq s0,a0 -> 401167e0
        } else {
            stagemanager_unloadstagecore(currentHorseId);  // 401167b8 jal 0x401290c0
        }
    }

    // 401167c4/cc a0 = rootPtn (reloc NAME; decoded 0x40032D48 is the +0x10-stale import
    // address), 401167c8 a1 = s0, 401167d0 a2 = -1, 401167d8 a3 = 0.
    if (!skipLoad && newHorseId != 0) {                           // 401167c0 beq s0,zero
        static constexpr uintptr_t kRootPtn = ::kernel::rootPtn;  // reloc name 'rootPtn'
        stagemanager_loadstagecore(static_cast<uint64_t>(kRootPtn), static_cast<uint64_t>(newHorseId),
                                   0xFFFFFFFFFFFFFFFFULL, 0);
    }

    uint32_t sel3 = listBase;  // 40116820 daddu v1,s3,zero
    for (int32_t i = 0, e = listCount - 1; i < e; ++i) {
        const uint32_t entry = listBase + 20u + 20u * static_cast<uint32_t>(i);
        if (_omakeSelectFlagChk(::kernel::ps2mem::ps2ptr<HorseType>(entry)->selectFlag) != 0) {  // 40116808 bne
            sel3 = entry;
            break;
        }
    }
    g_currentHorseCharaId =
        ::kernel::ps2mem::ps2ptr<HorseType>(sel3)->charaStageId;  // 40116824/28 lw v0,0(v1) / sw v0,0(s4)
}

extern "C" void gStatCheckPointSaveCore(void* context, int32_t param2);  // gamestat/gstat_checkpoint_save_core.h

// Exact port of gStatChekcPointSaveHookPlayerHorsePos (RETAIL GAMECORE 0x401198C8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40116950 -- the save block is the shared core gStatCheckPointSaveCore
// UPGRADED: mods -- gStatChekcPointSaveHookPlayerHorsePos is hookable
inline void gStatChekcPointSaveHookPlayerHorsePos(void* playerVec1, void* playerVec2, void* horseVec1, void* horseVec2,
                                                  int32_t conditionalParam) {
    AOM_MOD_HOOK(gStatChekcPointSaveHookPlayerHorsePos, playerVec1, playerVec2, horseVec1, horseVec2, conditionalParam);
    void* playerScriptObj = reinterpret_cast<void*>(static_cast<uintptr_t>(
        ::gamecore::SCRGetFirstObj(static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->playerGroup)))));

    void* horseScriptObj = reinterpret_cast<void*>(static_cast<uintptr_t>(
        ::gamecore::SCRGetFirstObj(static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->horseGroup)))));

    SaveLayoutObjGroupAllGeo();

    ::manager::LayoutClass* playerContext = ::manager::GetLayoutClass(static_cast<uint8_t*>(playerScriptObj));
    // HOST EQUIVALENT (low-memory boundary): 0x40119930 `lw a0,420(v0)` is unguarded; a null
    // result would read absolute 0x1a4.
    if (playerContext != nullptr) {
        backStageGobjSaveWithPos(static_cast<int32_t>(playerContext->ownerObj.addr),
                                 static_cast<const float*>(playerVec1), static_cast<const float*>(playerVec2));
    }

    if (horseScriptObj != nullptr && horseVec1 != nullptr) {
        ::manager::LayoutClass* horseContext = ::manager::GetLayoutClass(static_cast<uint8_t*>(horseScriptObj));
        if (horseContext != nullptr) {  // HOST EQUIVALENT, as above (0x40119958)
            backStageGobjSaveWithPos(static_cast<int32_t>(horseContext->ownerObj.addr),
                                     static_cast<const float*>(horseVec1), static_cast<const float*>(horseVec2));
        }
    }

    gStatCheckPointSaveCore(reinterpret_cast<void*>(static_cast<intptr_t>(conditionalParam)),
                            horseScriptObj != nullptr ? 1 : 0);
}

// Exact port of gStatGetHorseDemoStageIndex (PREVIEW GAMECORE 0x40116F30)
// UPGRADED: mods -- gStatGetHorseDemoStageIndex is hookable
inline int32_t gStatGetHorseDemoStageIndex() {
    AOM_MOD_HOOK(gStatGetHorseDemoStageIndex);
    extern std::int32_t _omakeSelectFlagChk(int flagId);
    const int32_t listCount = static_cast<int32_t>(SH_HorseTypeDEFAULT[3]);  // 40116f54 lw s1,12(v0)
    const uint32_t listBase = SH_HorseTypeDEFAULT[4];                        // 40116f58 lw s3,16(v0)

    uint32_t sel = listBase;                              // 40116f88 daddu v1,s3,zero
    for (int32_t i = 0, e = listCount - 1; i < e; ++i) {  // 40116f5c/60 count-1
        const uint32_t entry = listBase + 20u + 20u * static_cast<uint32_t>(i);
        if (_omakeSelectFlagChk(::kernel::ps2mem::ps2ptr<HorseType>(entry)->selectFlag) != 0) {
            sel = entry;  // 40116f74 daddu v1,s0,zero
            break;
        }
    }
    return ::kernel::ps2mem::ps2ptr<HorseType>(sel)->demoStageIndex;  // 40116f8c lw v0,8(v1)
}

// Exact port of gStatGetHorseDemoISYSObj (PREVIEW GAMECORE 0x40116FB0)
// UPGRADED: mods -- gStatGetHorseDemoISYSObj is hookable
inline void* gStatGetHorseDemoISYSObj() {
    AOM_MOD_HOOK(gStatGetHorseDemoISYSObj);
    extern std::int32_t _omakeSelectFlagChk(int flagId);
    const int32_t listCount = static_cast<int32_t>(SH_HorseTypeDEFAULT[3]);  // 40116fd4 lw s1,12(v0)
    const uint32_t listBase = SH_HorseTypeDEFAULT[4];                        // 40116fd8 lw s0,16(v0)

    uint32_t sel = listBase;  // 40117010 daddu v0,s3,zero
    for (int32_t i = 0, e = listCount - 1; i < e; ++i) {
        const uint32_t entry = listBase + 20u + 20u * static_cast<uint32_t>(i);
        if (_omakeSelectFlagChk(::kernel::ps2mem::ps2ptr<HorseType>(entry)->selectFlag) != 0) {
            sel = entry;  // 40116ffc daddu v0,s0,zero
            break;
        }
    }

    // Resolve the packed object reference at entry+0xc
    const uint32_t refAddr = sel + offsetof(HorseType, demoIsysObj);          // 40117014 addiu v1,v0,12
    const uint32_t packedRef = *::kernel::ps2mem::ps2ptr<uint32_t>(refAddr);  // 4011701c lw a2,0(v1)
    const uint32_t offsetMask = packedRef & ::kernel::ps2mem::kBackRefOffsetMask;  // 40117018/20/24

    int32_t basePtr = 0;                                                     // 40117038 daddu a0,zero,zero
    if (offsetMask != 0) {                                                   // 40117028 beq v0,zero
        basePtr = *::kernel::ps2mem::ps2ptr<int32_t>(refAddr - offsetMask);  // 4011702c/34 subu / lw a0,0(v0)
    }

    if (basePtr == 0) {  // 4011703c beq a0,zero
        return 0;
    }

    // 40117040/44 lui v0,0x4003 / lw v1,12180(v0): R_MIPS_HI16+LO16 sym_idx=3465
    // 'DldSysUndefSymbol', a sect=0 DATA import -- the cell is 0x40032F84, tested by CONTENTS.
    extern int DldSysUndefSymbol;
    if (basePtr == DldSysUndefSymbol) {  // 40117048 beq a0,v1
        return 0;
    }

    const uint32_t index = (packedRef >> ::kernel::ps2mem::kBackRefIndexShift) &
                           ::kernel::ps2mem::kBackRefIndexMask;  // 4011704c/54 srl / andi
    const uint32_t descr = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<uint32_t>(basePtr))
                               ->type.addr;  // 40117050 lw a1,8(a0)
    const int32_t stride = static_cast<int32_t>(
        ::kernel::ps2mem::ps2ptr<::kernel::SheetType>(descr)->recordSize);  // 4011705c lw v1,12(a1)
    const int32_t arrayBase =
        static_cast<int32_t>(::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<uint32_t>(basePtr))
                                 ->dataAdrs);  // 40117058 lw a0,16(a0)
    const uint32_t objPtr =
        static_cast<uint32_t>(arrayBase + static_cast<int32_t>(index) * stride);  // 40117060/68 mult / addu

    if (objPtr == 0) {  // 40117074 beq v0,zero
        return 0;
    }

    // Return ISYS object pointer at +0x8  (4011707c lw v1,8(v0); 40117084 daddu v0,v1,zero)
    return reinterpret_cast<void*>(
        static_cast<uintptr_t>(::kernel::ps2mem::ps2ptr<::gamecore::GameObject>(objPtr)->loadedObj));
}

// Exact port of gStatLoadHorseChara (PREVIEW GAMECORE 0x401170A0)
// UPGRADED: mods -- gStatLoadHorseChara is hookable
inline void gStatLoadHorseChara(int32_t loadFlags) {
    AOM_MOD_HOOK(gStatLoadHorseChara, loadFlags);
    extern std::int32_t _omakeSelectFlagChk(int flagId);
    const int32_t listCount = static_cast<int32_t>(SH_HorseTypeDEFAULT[3]);  // 401170d0
    const uint32_t listBase = SH_HorseTypeDEFAULT[4];                        // 401170d4

    uint32_t sel = listBase;  // 40117108 daddu a1,s3,zero
    for (int32_t i = 0, e = listCount - 1; i < e; ++i) {
        const uint32_t entry = listBase + 20u + 20u * static_cast<uint32_t>(i);
        if (_omakeSelectFlagChk(::kernel::ps2mem::ps2ptr<HorseType>(entry)->selectFlag) != 0) {  // 401170f0 bne
            sel = entry;                                                                 // 401170f4 daddu a1,s0,zero
            break;
        }
    }

    const int32_t currentId = g_currentHorseCharaId;                     // 40117110 lw a0,-26796(s1)
    const int32_t newCharaId = ::kernel::ps2mem::ps2ptr<HorseType>(sel)->charaStageId;  // 40117118 lw s0,0(a1) (delay)
    bool skipLoad = false;
    if (currentId != 0) {  // 40117114 beq a0,zero
        if (newCharaId == currentId) {
            skipLoad = true;  // 4011711c beq s0,a0 -> 4011714c
        } else {
            stagemanager_unloadstagecore(currentId);  // 40117124 jal 0x401290c0
        }
    }

    if (!skipLoad && newCharaId != 0) {                           // 4011712c beq s0,zero
        static constexpr uintptr_t kRootPtn = ::kernel::rootPtn;  // reloc name 'rootPtn'
        stagemanager_loadstagecore(static_cast<uint64_t>(kRootPtn), static_cast<uint64_t>(newCharaId),
                                   static_cast<uint64_t>(loadFlags), 0);
    }

    uint32_t fin = listBase;  // 40117188 daddu v1,s3,zero
    for (int32_t i = 0, e = listCount - 1; i < e; ++i) {
        const uint32_t entry = listBase + 20u + 20u * static_cast<uint32_t>(i);
        if (_omakeSelectFlagChk(::kernel::ps2mem::ps2ptr<HorseType>(entry)->selectFlag) != 0) {  // 40117170 bne
            fin = entry;
            break;
        }
    }

    g_currentHorseCharaId = ::kernel::ps2mem::ps2ptr<HorseType>(fin)->charaStageId;  // 4011718c/94
}

// Exact port of gStatRestartHorseChara (PREVIEW GAMECORE 0x401171F8)
// UPGRADED: mods -- gStatRestartHorseChara is hookable
inline void gStatRestartHorseChara() {
    AOM_MOD_HOOK(gStatRestartHorseChara);
    int32_t* horseStagePtr = &currentHorseCharaId();  // 0x40209754, `lw`
    if (*horseStagePtr != 0) {
        extern void stagemanager_restartstagecore(void* def, std::int32_t id, std::int32_t flags, std::int32_t mode);
        stagemanager_restartstagecore(reinterpret_cast<void*>(static_cast<std::uintptr_t>(::kernel::rootPtn)),
                                      *horseStagePtr, -1, 0);
    }
}

void _omakeSelectFlagSet(int flagId);

inline void _omakeSelectFlagSet(int flagId);
// Exact port of gStatLoadAdvertiseHorseChara (PREVIEW GAMECORE 0x40117240):
// UPGRADED: mods -- gStatLoadAdvertiseHorseChara is hookable
inline void gStatLoadAdvertiseHorseChara() {
    AOM_MOD_HOOK(gStatLoadAdvertiseHorseChara);
    extern std::int32_t _omakeSelectFlagChk(int flagId);

    uint32_t base = SH_HorseTypeDEFAULT[4];                            // 40117268 lw s0,16(v0)
    int countMinusOne = static_cast<int>(SH_HorseTypeDEFAULT[3]) - 1;  // 40117264 / 4011726c
    uint32_t savedPtr = base;
    uint32_t currentPtr = base;  // 40117270 daddu s3,s0,zero
    int counter = 0;

    if (countMinusOne > 0) {
        do {
            std::int32_t flagResult =
                _omakeSelectFlagChk((::kernel::ps2mem::ps2ptr<HorseType>(currentPtr) + 1)->selectFlag);
            savedPtr = currentPtr + 0x14u;
            if (flagResult != 0)
                break;
            counter++;
            savedPtr = base;
            currentPtr += 0x14u;
        } while (counter < countMinusOne);
    }

    _omakeSelectFlagSet(::kernel::ps2mem::ps2ptr<HorseType>(savedPtr)->advertiseFlag);
}

void _omakeSelectFlagSet(int flagId);
void _omakeSelectFlagCls(int flagId);

inline void _omakeSelectFlagSet(int flagId);
// Exact port of gStatUnloadAdvertiseHorseChara (PREVIEW GAMECORE 0x401172C8)
// UPGRADED: mods -- gStatUnloadAdvertiseHorseChara is hookable
inline void gStatUnloadAdvertiseHorseChara() {
    AOM_MOD_HOOK(gStatUnloadAdvertiseHorseChara);
    extern void _omakeSelectFlagCls(int flagId);
    extern std::int32_t _omakeSelectFlagChk(int flagId);

    uint32_t base = SH_HorseTypeDEFAULT[4];                            // 401172f0 lw s0,16(v0)
    int countMinusOne = static_cast<int>(SH_HorseTypeDEFAULT[3]) - 1;  // 401172ec / 401172f4
    uint32_t savedPtr = base;
    uint32_t currentPtr = base;
    int counter = 0;

    if (countMinusOne > 0) {
        do {
            std::int32_t flagResult =
                _omakeSelectFlagChk((::kernel::ps2mem::ps2ptr<HorseType>(currentPtr) + 1)->selectFlag);
            savedPtr = currentPtr + 0x14u;
            if (flagResult != 0)
                break;
            counter++;
            savedPtr = base;
            currentPtr += 0x14u;
        } while (counter < countMinusOne);
    }

    if (::kernel::ps2mem::ps2ptr<HorseType>(savedPtr)->advertiseFlag == 0) {
        _omakeSelectFlagCls(::kernel::ps2mem::ps2ptr<HorseType>(savedPtr)->selectFlag);
    } else {
        _omakeSelectFlagSet(::kernel::ps2mem::ps2ptr<HorseType>(savedPtr)->advertiseFlag);
    }
}

// Exact port of st_unload_horse_char (PREVIEW GAMECORE 0x4012D8C0):
// UPGRADED: mods -- st_unload_horse_char is hookable
inline void st_unload_horse_char() {
    AOM_MOD_HOOK(st_unload_horse_char);
    uint32_t soundObj =
        static_cast<uint32_t>(static_cast<uintptr_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread())));
    gStatUnloadHorseChara();
    ::kernel::isysRequestDeleteObj(static_cast<int32_t>(soundObj));
}
}  // namespace gamecore
