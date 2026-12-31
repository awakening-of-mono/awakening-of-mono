#pragma once

#include <cstdint>
#include "../stage/stage_layout_struct.h"
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32
#include <cstring>
#include "../../manager/ai/point_data.h"  // manager::getLayoutPointData (0x402E3FD0),
#include "../ai/small_manager_work_struct.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "../path/isys_path_obj_struct.h"
#include "../../kernel/isys/sheet_header_struct.h"
#include "save_data.h"  // OmakeStat, the saved-scalar accessors,
                        // _SCRStartSpriteMenuAnim, getGameClearCnt

namespace gamecore {

// p1 of both save-script copies below.  gamecore:: scope to match link_globals.cpp's definition,
// for the same reason the gexsFlagChk note below gives.

inline int32_t gexsFlagChk(int32_t areaId, int32_t gexId);
inline int32_t tailsFlagChk(int32_t areaId, int32_t tailId);  // gamestat/game_f_work.h

// Exact port of gOptionMcSave (RETAIL GAMECORE 0x40115ED8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40113A60 -- the block is 136 bytes
// UPGRADED: mods -- gOptionMcSave is hookable
inline int32_t gOptionMcSave(int32_t mcWork) {
    AOM_MOD_HOOK(gOptionMcSave, mcWork);
    return ::manager::mcWrite(mcWork, static_cast<int32_t>(cell::gamecore::optionFlags), 136);
}

// Callees whose definitions land LATER in this TU -- declared at NAMESPACE scope so MSVC emits
// their COMDATs (a block-scope extern would not).
void _gameFlagSet(int bitIndex);      // 0x40112EE0 gamecore/gamestat/game_flags.h
uint32_t getSprLogWorkAddress();      // 0x4016BF40
void* getSprLogStatusAddress();       // 0x4016BF58
inline void gStatUnloadHorseChara();  // 0x401171B8

inline uint32_t stagemanager_getSegmentVariation();  // stage/seamless_stage_accessors.h

// Exact port of gStatCheckPointSave (RETAIL GAMECORE 0x40119878)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40116208 -- the save block is the shared core gStatCheckPointSaveCore
// UPGRADED: mods -- gStatCheckPointSave is hookable
inline void gStatCheckPointSave() {
    AOM_MOD_HOOK(gStatCheckPointSave);
    const uint32_t variation = stagemanager_getSegmentVariation();
    const int64_t horseObj = ::gamecore::SCRGetFirstObj(
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->horseGroup)));  // gcGlobalVar+0x2b4
    ::manager::SaveLayoutObjGroupAllGeo();
    ::gStatCheckPointSaveCore(reinterpret_cast<void*>(static_cast<uintptr_t>(variation)), horseObj != 0 ? 1 : 0);
}

inline void gameflowSetJumpSekiban(uint32_t value);  // gameflow/gameflow_accessors.h

// Exact port of gStatCheckPointLoad (RETAIL GAMECORE 0x401192C0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40116310 -- adds the flag-30 sekiban jump and the damage-table reset
// UPGRADED: mods -- gStatCheckPointLoad is hookable
inline int32_t gStatCheckPointLoad() {
    AOM_MOD_HOOK(gStatCheckPointLoad);
    CheckpointSaveImage* const image = ::checkpointSaveImage();

    gameFlagCheckPointLoad(image->gameFlags, image->gameWork, image->fruitsFlags, image->tailsFlags, image->gexsFlags,
                           &image->omakeStat);
    backStageCheckPointLoad(image->backStage);

    void* const workDst = ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(getSprLogWorkAddress()));
    const uint32_t workSize = getSprLogWorkSize();
    std::memcpy(workDst, image->sprLogWork, workSize);

    void* const statusDst = getSprLogStatusAddress();
    const uint32_t statusSize = getSprLogStatusSize();
    std::memcpy(statusDst, image->sprLogStatus, statusSize);

    if (_gameFlagChk(28) != 0) {
        if (::gamecore::SCRGetFirstObj(static_cast<std::uint32_t>(
                reinterpret_cast<std::uintptr_t>(&gcGlobal()->horseGroup))) != 0) {  // gcGlobalVar+0x2b4
            gStatUnloadHorseChara();
        }
    } else if (_gameFlagChk(30) != 0) {
        gameflowSetJumpSekiban(1);
    }

    ::manager::SetDamageClassDamageTableType(static_cast<int32_t>(getGameHardMode()));

    return image->context;
}

// Exact port of gStatSaveDataGameFlagChk (RETAIL GAMECORE 0x40119B08)
// _gameFlagChk over the checkpoint copy of the flag block (.bss + 0xD90), not the live one.
// UPGRADED: mods -- gStatSaveDataGameFlagChk is hookable
inline std::int32_t gStatSaveDataGameFlagChk(int32_t id) {
    AOM_MOD_HOOK(gStatSaveDataGameFlagChk, id);
    const uint8_t* const flags = ::checkpointSaveImage()->gameFlags;
    const int32_t biased = (id < 0) ? (id + 7) : id;
    return static_cast<std::int32_t>((static_cast<uint32_t>(flags[biased >> 3]) >> (id & 7)) & 1u);
}

// Exact port of gStatMcSave (PREVIEW GAMECORE 0x40116B08).
// UPGRADED: mods -- gStatMcSave is hookable
inline int32_t gStatMcSave(int32_t mcWork) {
    AOM_MOD_HOOK(gStatMcSave, mcWork);
    int32_t savedTime = vschedGameTime();

    std::int64_t clock = 0;
    ::kernel::iosGetClock(&clock);  // 40116b24 jal 0x40000858

    int placeId = getSavedPlaceId();  // 40116b2c jal 0x40113260

    CheckpointSaveImage* const image = ::checkpointSaveImage();       // 40116b34/3c
    image->omakeStat.savedPlaceId = static_cast<int8_t>(placeId);     // 40116b40 sb
    image->omakeStat.savedGameTime = savedTime;                       // 40116b50 sw
    image->omakeStat.savedClock = static_cast<std::uint64_t>(clock);  // 40116b48 sd

    int32_t result = ::manager::mcWrite(mcWork, static_cast<int32_t>(cell::gamecore::checkpointSaveImage),
                                        0x3c90);  // 40116b54 jal mcWrite

    if (result == 0) {                                             // 40116b60 bne s0,zero
        setSavedClock(reinterpret_cast<const uint64_t*>(&clock));  // 40116b68, a0 = sp
        setSavedGameTime(savedTime);                               // 40116b70 jal 0x40113230
    }

    return result;
}

// Exact port of gstatBootMcSetLastSaveOmakeStat (PREVIEW GAMECORE 0x401173B0)
// UPGRADED: mods -- gstatBootMcSetLastSaveOmakeStat is hookable
inline void gstatBootMcSetLastSaveOmakeStat(const OmakeStat* source) {
    AOM_MOD_HOOK(gstatBootMcSetLastSaveOmakeStat, source);
    std::memcpy(&::gStatInitData(), source, 0x70);
}

// Exact port of gstatBootMcCurSetLastSaveOmakeStat (PREVIEW GAMECORE 0x40117408)
// UPGRADED: mods -- gstatBootMcCurSetLastSaveOmakeStat is hookable
inline void gstatBootMcCurSetLastSaveOmakeStat() {
    AOM_MOD_HOOK(gstatBootMcCurSetLastSaveOmakeStat);
    std::memcpy(&::gStatInitData(), &::checkpointSaveImage()->omakeStat, 0x70);

    uint32_t status = getGameClearCnt();  // 0x40117464 jal

    reinterpret_cast<uint32_t&>(mcBootState()) = 1;
    mcLastSaveOmakeStat() = status;
}

inline void bootMemoryCardSaveScriptNoBlock(void* savePoint);  // 0x40160A00, boot/boot_scripts.h
inline bool aom_coopNoteSaver(std::uint32_t checkObj);         // link/bridges/coop_shrine.h
// Exact port of mc_save_scr_begin (PREVIEW GAMECORE 0x4015BEF0)
// UPGRADED: coop -- notes the player whose pray opened the save menu; a pray while one is up opens no second one
// UPGRADED: mods -- mc_save_scr_begin is hookable
inline void mc_save_scr_begin(uintptr_t saverObj) {
    AOM_MOD_HOOK(mc_save_scr_begin, saverObj);
    if (!aom_coopNoteSaver(static_cast<std::uint32_t>(saverObj)))
        return;
    uint32_t statRefWord;
    uintptr_t gameObj;
    uint32_t relOffset;
    uint32_t* saveRef;
    uintptr_t savePoint;

    if (saverObj == 0) {
        gameObj = 0;
    } else {
        gameObj = ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(saverObj)))
                      ->ownerObj.addr;
    }
    savePoint = 0;
    if (gameObj != 0) {
        statRefWord = reinterpret_cast<GameObject*>(gameObj)->gobjStatRef.word;
        relOffset = statRefWord & ::kernel::ps2mem::kBackRefOffsetMask;
        uintptr_t statSheet = 0;
        if (relOffset != 0) {
            statSheet = *reinterpret_cast<uint32_t*>((gameObj + offsetof(GameObject, gobjStatRef)) - relOffset);
        }
        // 0x4015BF74 reads the second tag with no null test: page 0 on an unresolved first ref.
        uint32_t ref2 = 0;
        if ((statSheet != 0) && (statSheet != static_cast<uintptr_t>(static_cast<uint32_t>(DldSysUndefSymbol)))) {
            ref2 = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(statSheet))->dataAdrs +
                   ((statRefWord >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                       ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(statSheet))
                           ->type->recordSize;
        }
        saveRef = ::kernel::ps2mem::ps2ptr<uint32_t>(ref2);
        uintptr_t saveSheet;
        if ((*saveRef & ::kernel::ps2mem::kBackRefOffsetMask) == 0) {
            saveSheet = 0;
        } else {
            saveSheet = *::kernel::ps2mem::ps2ptr<uint32_t>(ref2 - (*saveRef & ::kernel::ps2mem::kBackRefOffsetMask));
        }
        if (saveSheet == 0) {
            savePoint = 0;
        } else if (saveSheet == static_cast<uintptr_t>(DldSysUndefSymbol)) {
            savePoint = 0;
        } else {
            savePoint =
                ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(saveSheet))->dataAdrs +
                ((*saveRef >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                    ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(saveSheet))
                        ->type->recordSize;
        }
    }
    ::gamecore::bootMemoryCardSaveScriptNoBlock(
        reinterpret_cast<void*>(savePoint));  // 0x4015BFE0 tail j (boot/boot_scripts.h)
}

}  // namespace gamecore
extern "C" void aomcc_smallAnimal_execPosCallback(std::uint32_t ps2CodeWord, std::uint8_t* item, std::uint8_t* param);
namespace gamecore {

// Exact port of getSmallAnimalSaveTypePos (RETAIL GAMECORE 0x401B57D8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401A1900 -- tail flags already set (up to item +0x16) are passed over; the callback is a PS2 code word
// UPGRADED: mods -- getSmallAnimalSaveTypePos is hookable
inline void getSmallAnimalSaveTypePos(std::uint32_t callback, uint8_t* callbackParam) {
    AOM_MOD_HOOK(getSmallAnimalSaveTypePos, callback, callbackParam);
    using ::kernel::ps2mem::ps2ptr;
    const std::uint32_t typeTable = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(
                                        ::kernel::xff_import::resolveImport("SH_SmallAnimalTypeDEFAULT"))
                                        ->dataAdrs;

    std::uint32_t obj = 0;
    for (std::uint32_t node = static_cast<std::uint32_t>(::kernel::isysGroupForFirst(
             static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->pathObjGroup2))));
         node != 0; node = static_cast<std::uint32_t>(::kernel::isysGroupForNext(static_cast<int32_t>(node)))) {
        obj = node;  // 401b5834 lw s3,0(s4): the host iterator returns the object itself
        const std::uint32_t points = static_cast<std::uint32_t>(ps2ptr<ISysPathObj>(obj)->pathInfo38.layoutDataHeader);
        if (points == 0 || *ps2ptr<std::uint32_t>(points) == 0)
            continue;
        for (std::uint32_t i = 0;
             i <
             *ps2ptr<std::uint32_t>(static_cast<std::uint32_t>(ps2ptr<ISysPathObj>(obj)->pathInfo38.layoutDataHeader));
             ++i) {
            uint8_t* const item = ::manager::getLayoutPointData(
                ps2ptr<uint8_t>(static_cast<std::uint32_t>(ps2ptr<ISysPathObj>(obj)->pathInfo38.layoutDataHeader)),
                static_cast<int32_t>(i));
            const std::int16_t type = reinterpret_cast<const LayoutPoint*>(item)->animalType;
            if (ps2ptr<SmallAnimalType>(
                    typeTable + static_cast<std::uint32_t>(type * static_cast<std::int32_t>(sizeof(SmallAnimalType))))
                    ->spawnById == 0)
                continue;
            const std::int16_t flagCount = reinterpret_cast<const LayoutPoint*>(item)->idCount;
            std::int32_t passed = 0;
            for (std::int32_t j = 0; j < flagCount; ++j) {
                const std::int32_t flagId = reinterpret_cast<const LayoutPoint*>(item)->firstId + j;
                if (flagId >= 64)
                    continue;
                const std::int32_t area = ps2ptr<ISysPathObj>(obj)->pathInfo38.pathData->areaType;
                if (gexsFlagChk(area, flagId) != 0)
                    continue;
                if (passed >= reinterpret_cast<const LayoutPoint*>(item)->maxCount)
                    continue;
                if (tailsFlagChk(ps2ptr<ISysPathObj>(obj)->pathInfo38.pathData->areaType, flagId) != 0) {
                    ++passed;
                    continue;
                }
                aomcc_smallAnimal_execPosCallback(callback, item, callbackParam);
                break;
            }
        }
    }
    if (obj != 0)
        ::kernel::isysGroupForExit(static_cast<int32_t>(obj));
}

}  // namespace gamecore
