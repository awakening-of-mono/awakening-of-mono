#pragma once

#include <cstdint>
#include "../script/scr_data_ctrl_work_struct.h"
#include "../demo/scr_event_demo_manager_struct.h"
#include "../../kernel/isys/sheet_header_struct.h"
#include "../audio/bgm_slot_struct.h"

namespace gamecore {
extern int DldSysUndefSymbol;
}  // *DldSysUndefSymbol, the one host storage (link_globals.cpp)

namespace gamecore {
void bgmStop(void* bgmWork, int32_t* callback, float fadeTime);
}
namespace gamecore {
inline uint16_t stagemanager_checkstageAlreadyLoadRequestedByStrptr(const uint32_t* strPtr);  // 0x401284F0
inline uint16_t stagemanager_checkstageAlreadyLoadedByStrptr(const uint32_t* strPtr);         // 0x401285D0
}
namespace gamecore {
inline void
stagemanager_loadstageByStrptrWithTargetObjectAreaCenter(const uint32_t* stageStrPtr,
                                                         uint64_t targetObjectId);  // 0x401286B0, stage/stage_manager.h
}
inline void setLoadingCheckFunc(uint32_t funcAddr, uint32_t param);
namespace gamecore {
extern uint32_t* g_stageDataBase;
}  // &SH_StageDataDEFAULT, link_globals.cpp

// moved: checkHorseInterpSpeed -> see TU restructure pass

namespace gamecore {
// Exact port of checkDeadMotionLoadByScriptDataSystem (RETAIL GAMECORE 0x4021CC78)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401FAC18 -- script control work offsets
// UPGRADED: mods -- checkDeadMotionLoadByScriptDataSystem is hookable
inline void checkDeadMotionLoadByScriptDataSystem(std::uint32_t obj) {
    AOM_MOD_HOOK(checkDeadMotionLoadByScriptDataSystem, obj);
    const std::uintptr_t aiWork =
        reinterpret_cast<std::uintptr_t>(::gamecore::GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<void>(obj)));
    ::gamecore::SCRDataCtrlWork* aligned =
        reinterpret_cast<::gamecore::SCRDataCtrlWork*>((aiWork + 0x13U) & 0xFFFFFFF0U);
    uint32_t* ptr = reinterpret_cast<uint32_t*>(static_cast<std::uintptr_t>(aligned->deadMotionList.addr));
    uint32_t refWord = *ptr;
    uint32_t backOfs = refWord & ::kernel::ps2mem::kBackRefOffsetMask;
    std::uintptr_t objPtr;
    if (backOfs == 0) {
        objPtr = 0;
    } else {
        objPtr = static_cast<std::uintptr_t>(*reinterpret_cast<int*>(reinterpret_cast<std::uintptr_t>(ptr) - backOfs));
    }
    if (objPtr == 0 ||
        objPtr == static_cast<std::uintptr_t>(static_cast<std::uint32_t>(::gamecore::DldSysUndefSymbol))) {
        ptr = nullptr;
    } else {
        std::uintptr_t baseAddr = static_cast<std::uintptr_t>(
            static_cast<int>(reinterpret_cast<const ::kernel::SheetHeader*>(objPtr)->dataAdrs));
        int stride = static_cast<int>(::kernel::ps2mem::ps2ptr<::kernel::SheetType>(
                                          reinterpret_cast<const ::kernel::SheetHeader*>(objPtr)->type.addr)
                                          ->recordSize);
        ptr = reinterpret_cast<uint32_t*>(
            baseAddr +
            ((refWord >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) * stride);
    }

    bool allLoaded = true;
    if (ptr != nullptr) {
        std::uintptr_t subObj;
        if ((*ptr & ::kernel::ps2mem::kBackRefOffsetMask) == 0) {
            subObj = 0;
        } else {
            subObj = static_cast<std::uintptr_t>(*reinterpret_cast<int*>(
                reinterpret_cast<std::uintptr_t>(ptr) - (*ptr & ::kernel::ps2mem::kBackRefOffsetMask)));
        }
        allLoaded = false;
        if (subObj != 0) {
            while (true) {
                if ((*ptr & ::kernel::ps2mem::kBackRefOffsetMask) == 0) {
                    subObj = 0;
                } else {
                    subObj = static_cast<std::uintptr_t>(*reinterpret_cast<int*>(
                        reinterpret_cast<std::uintptr_t>(ptr) - (*ptr & ::kernel::ps2mem::kBackRefOffsetMask)));
                }
                if (subObj == 0) {
                    allLoaded = true;
                    break;
                }
                int64_t loaded = ::gamecore::stagemanager_checkstageAlreadyLoadedByStrptr(ptr);
                allLoaded = false;
                if (loaded == 0)
                    break;
                ptr++;
            }
        }
    }

    if (!allLoaded) {
        setLoadingCheckFunc(::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::finishLoadMotList),
                            aligned->deadMotionList.addr);
        ::gamecore::scrRun();
        return;
    }
    return;
}
}  // namespace gamecore

// Exact port of loadRequestMotList (PREVIEW GAMECORE 0x401FAF70):
// UPGRADED: mods -- loadRequestMotList is hookable
//   Resolves a packed motion-request list entry, then requests each stage
//   string pointer that is not already load-requested.
inline void loadRequestMotList(uint64_t targetObj, uint32_t* motListRef) {
    AOM_MOD_HOOK(loadRequestMotList, targetObj, motListRef);
    uint32_t backOfs = *motListRef & ::kernel::ps2mem::kBackRefOffsetMask;
    std::uintptr_t sheetAddr;

    if (backOfs == 0) {
        sheetAddr = 0;
    } else {
        sheetAddr = static_cast<std::uintptr_t>(
            *reinterpret_cast<int*>(reinterpret_cast<std::uintptr_t>(motListRef) - backOfs));
    }

    uint32_t* entry;
    if (sheetAddr == 0 ||
        sheetAddr == static_cast<std::uintptr_t>(static_cast<std::uint32_t>(::gamecore::DldSysUndefSymbol))) {
        entry = nullptr;
    } else {
        std::uintptr_t base = static_cast<std::uintptr_t>(
            static_cast<int>(reinterpret_cast<const ::kernel::SheetHeader*>(sheetAddr)->dataAdrs));
        int stride = static_cast<int>(::kernel::ps2mem::ps2ptr<::kernel::SheetType>(
                                          reinterpret_cast<const ::kernel::SheetHeader*>(sheetAddr)->type.addr)
                                          ->recordSize);
        entry = reinterpret_cast<uint32_t*>(
            base +
            ((*motListRef >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) * stride);
    }

    if (entry == nullptr) {
        return;
    }

    uint32_t packed = *entry;
    std::uintptr_t entryTarget;
    if ((packed & ::kernel::ps2mem::kBackRefOffsetMask) == 0) {
        entryTarget = 0;
    } else {
        entryTarget = static_cast<std::uintptr_t>(*reinterpret_cast<int*>(
            reinterpret_cast<std::uintptr_t>(entry) - (packed & ::kernel::ps2mem::kBackRefOffsetMask)));
    }

    if (entryTarget == 0) {
        return;
    }

    while (true) {
        packed = *entry;
        if ((packed & ::kernel::ps2mem::kBackRefOffsetMask) == 0) {
            entryTarget = 0;
        } else {
            entryTarget = static_cast<std::uintptr_t>(*reinterpret_cast<int*>(
                reinterpret_cast<std::uintptr_t>(entry) - (packed & ::kernel::ps2mem::kBackRefOffsetMask)));
        }
        if (entryTarget == 0) {
            break;
        }

        uint16_t alreadyRequested = ::gamecore::stagemanager_checkstageAlreadyLoadRequestedByStrptr(entry);
        if (alreadyRequested == 0) {
            ::gamecore::stagemanager_loadstageByStrptrWithTargetObjectAreaCenter(entry, targetObj);
        }
        ++entry;
    }
}

namespace gamecore {
inline int32_t DisplayCaptionTableBlock(uint32_t captionTable, uint32_t parentScriptObj, uint32_t priority,
                                        uint32_t statusCell);  // ui/caption_display.h
}  // namespace gamecore

// Exact port of loadMotionRequestList (RETAIL GAMECORE 0x40222028)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401FF240 -- returns 1 after a stop (preview returned 0 on both paths)
// UPGRADED: mods -- loadMotionRequestList is hookable
inline uint64_t loadMotionRequestList(::gamecore::ScrEventDemoManager* slot) {
    AOM_MOD_HOOK(loadMotionRequestList, slot);
    const int32_t bgmWork = slot->bgmWork;
    if (bgmWork == 0)
        return 0;
    ::gamecore::bgmStop(reinterpret_cast<void*>(static_cast<uintptr_t>(static_cast<uint32_t>(bgmWork))), nullptr,
                        100.0f);
    slot->bgmStopped = 1;
    slot->bgmWork = 0;
    return 1;
}

// Exact port of waitSheetAndShowCaption (RETAIL GAMECORE 0x402214E0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401FF290 -- the caption is a DisplayCaptionTableBlock child it waits on, deleted if the demo is skipped first
// UPGRADED: mods -- waitSheetAndShowCaption is hookable
inline void waitSheetAndShowCaption(::gamecore::ScrEventDemoManager* slot) {
    AOM_MOD_HOOK(waitSheetAndShowCaption, slot);
    const std::uintptr_t stackCells = ::kernel::ps2mem::createPartition(0x10, 0x10);  // sp+0 / sp+4, PS2 words
    int* const status = reinterpret_cast<int*>(stackCells);
    int* const captionDone = reinterpret_cast<int*>(stackCells + 4);
    const int stageData = static_cast<int>(reinterpret_cast<std::uintptr_t>(::gamecore::g_stageDataBase));  // s2
    ::gamecore::sheetMgrLoadSegmentIndex(stageData, slot->spawnChild, status);
    if (static_cast<uint32_t>(status[0] - 0xdeaf) >= 2) {
        do {
            ::gamecore::scrRun();
        } while (static_cast<uint32_t>(status[0] - 0xdeaf) >= 2);
    }
    int index = slot->spawnChild;
    const int entry =
        static_cast<int>(reinterpret_cast<const ::kernel::SheetHeader*>(::gamecore::g_stageDataBase)->dataAdrs) +
        index * 0x14;  // s0
    slot->captionReady = 1;
    if (slot->managerDeleted == 0) {
        const int caption = ::gamecore::DisplayCaptionTableBlock(
            static_cast<uint32_t>(entry + 4), static_cast<uint32_t>(::kernel::isysGetThisSubThread()), 3u,
            static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(captionDone)));
        while (captionDone[0] == 0 && slot->skipped == 0)
            ::gamecore::scrRun();
        if (captionDone[0] == 0)
            ::kernel::isysRequestDeleteObj(caption);
        index = slot->spawnChild;
    }
    if (slot->scriptObj != 0)
        slot->captionFinished = 1;
    ::gamecore::sheetMgrUnloadSegmentIndex(stageData, index, 0);
    slot->captionTask = 0;
}

// Exact port of checkCollisionTypeFilter (RETAIL GAMECORE 0x40223950)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40200B70 -- surface class 0x24000000 is also rejected
// UPGRADED: mods -- checkCollisionTypeFilter is hookable
inline uint32_t checkCollisionTypeFilter(int32_t collResult) {
    AOM_MOD_HOOK(checkCollisionTypeFilter, collResult);
    const int32_t attrAdr = ::manager::GetCollisionDBAttributeAdr(
        ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(collResult)));                  // 40200b78
    const uint64_t attrFlags = *::kernel::ps2mem::ps2ptr<uint64_t>(static_cast<std::uint32_t>(attrAdr));  // 40200b80 ld

    const uint64_t fieldA = attrFlags & ::manager::kCollisionAttrActionMask;  // 40200bac
    const uint64_t fieldB = attrFlags & ::manager::kCollisionAttrEtcMask;     // 40200b98
    const uint64_t fieldC = attrFlags & ::manager::kCollisionAttrCamOptMask;  // 40200ba4 (from the raw value)

    if (fieldB == ::manager::kCollisionEtcHorseOnlyStop ||        // 40200ba8  0x8000<<18
        fieldB == ::manager::kCollisionEtcHorseStopPasThrough ||  // 40200bb8  0xb800<<20
        fieldB == ::manager::kCollisionEtcHorseAt ||              // 40200bc8  0xc000<<18
        fieldB == ::manager::kCollisionEtcHorseAt2 ||             // 40200bd8  0xa000<<19
        fieldB == ::manager::kCollisionEtcCameraOnlyStop ||       // 40200be8  0xa000<<18
        fieldA == ::manager::kCollisionActHorseJump ||            // 40200bf0  lui 0x0400
        fieldA == ::manager::kCollisionActFallWall ||             // 40200bf8  lui 0x6400
        fieldA == ::manager::kCollisionActFlyWall ||              // 40200c00  lui 0x6800
        fieldA == ::manager::kCollisionActBirdWall ||             // 40200c08  lui 0x6c00
        fieldA == ::manager::kCollisionActThruByRolling ||        // 402239f0
        fieldB == ::manager::kCollisionEtcArrowThrough) {         // 40200c18  0xe000<<18
        return 0;
    }
    return (fieldC != ::manager::kCollisionCamOptLeave) ? 1u : 0u;  // 40200c28 bne
}

// Exact port of stopBgmAndReturn (RETAIL GAMECORE 0x4022BD30)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x402089A0 -- a tail call: v0 is bgmStop's, the flags word it stored (preview 0)
// UPGRADED: mods -- stopBgmAndReturn is hookable
inline uint64_t stopBgmAndReturn(uint64_t hookArg) {
    AOM_MOD_HOOK(stopBgmAndReturn, hookArg);
    const uint32_t stream = static_cast<uint32_t>(hookArg);
    ::gamecore::bgmStop(reinterpret_cast<void*>(static_cast<uintptr_t>(stream)), nullptr, 100.0f);
    return static_cast<uint32_t>(
        ::kernel::ps2mem::ps2ptr<::gamecore::BgmSlot>(stream)->flags);  // bgmStop 0x40130fc4: v0 = the flags | 4
}

#include "../nico/nico_common.h"

#include "../demo/demo_common.h"
#include "../horse/horse_common.h"

#include "../boss/worm.h"
// === end transitional wrapper ===
