#pragma once

#include "seamless_stage_decls.h"
#include <cstdint>
#include "../../manager/character/script_class_struct.h"
#include "../../kernel/isys/sheet_header_struct.h"
#include "../demo/demo_stationed_data_struct.h"
#include "../demo/demo_man_work_struct.h"

namespace gamecore {
// Exact port of initStageDataLoader (RETAIL GAMECORE 0x401D4878)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B6FD8 -- the segment cut count goes to +0x50, the total to +0x40
// UPGRADED: mods -- initStageDataLoader is hookable
inline void initStageDataLoader(uintptr_t demoManWork, uintptr_t layoutObj) {
    AOM_MOD_HOOK(initStageDataLoader, demoManWork, layoutObj);
    // The 0(sp) status slot, per call: two demo managers can wait in here at once, and a shared
    // slot lets one request's completion release the other's wait.
    const std::uintptr_t statusCell =
        ::kernel::ps2mem::createPartition(0x10, 0x10);  // low-4GB arena: a PS2 word in the sheet request
    int32_t* const status = reinterpret_cast<int32_t*>(statusCell);
    ::gamecore::DemoManWork* const demoWork = reinterpret_cast<::gamecore::DemoManWork*>(demoManWork);
    uint8_t* work = reinterpret_cast<uint8_t*>(
        ::manager::GetScriptLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(layoutObj))));
    ::manager::ScriptLayoutClass* const workObj = reinterpret_cast<::manager::ScriptLayoutClass*>(work);
    demoWork->scriptLayoutClass = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(work));
    // 0x401b7004 `lw a0,732(v0)`: lc+0x2dc is a 4-byte PS2 pointer, not a host pointer.
    const uint32_t descRef = static_cast<uint32_t>(workObj->paramRef);
    uint32_t raw = *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(descRef));  // 0x401b7008
    uint32_t rel = raw & ::kernel::ps2mem::kBackRefOffsetMask;
    uintptr_t resolved;
    if (rel == 0) {
        resolved = 0;
    } else {
        resolved = *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(descRef - rel));
    }
    if (resolved == 0 || resolved == static_cast<uintptr_t>(DldSysUndefSymbol)) {
        resolved = 0;
    } else {
        resolved = reinterpret_cast<const ::kernel::SheetHeader*>(resolved)->dataAdrs +
                   ((raw >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                       reinterpret_cast<const ::kernel::SheetHeader*>(resolved)->type->recordSize;
    }
    demoWork->stationedDataRec = static_cast<uint32_t>(resolved);
    uintptr_t stageNumber = static_cast<uintptr_t>(stagemanager_getStageNumberWithStageDataStrptr(
        reinterpret_cast<const uint32_t*>(resolved + offsetof(SDemoStationedData, stage))));
    sheetMgrLoadSegmentIndex(0, static_cast<int>(stageNumber), status);
    if (static_cast<uint32_t>(status[0] - 0xdeaf) >= 2) {
        do {
            ::gamecore::scrRun();
        } while (static_cast<uint32_t>(status[0] - 0xdeaf) > 1);
        resolved = demoWork->stationedDataRec;
    }
    demoWork->cutSegment1 = static_cast<uint32_t>(stageNumber);
    raw = reinterpret_cast<const SDemoStationedData*>(resolved)->firstSequence.word;
    rel = raw & ::kernel::ps2mem::kBackRefOffsetMask;
    uintptr_t payload;
    if (rel == 0) {
        payload = 0;
    } else {
        payload = *reinterpret_cast<uint32_t*>((resolved + offsetof(SDemoStationedData, firstSequence)) - rel);
    }
    if (payload == 0 || payload == static_cast<uintptr_t>(DldSysUndefSymbol)) {
        payload = 0;
    } else {
        payload = reinterpret_cast<const ::kernel::SheetHeader*>(payload)->dataAdrs +
                  ((raw >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                      reinterpret_cast<const ::kernel::SheetHeader*>(payload)->type->recordSize;
    }
    demoWork->cutRec = static_cast<uint32_t>(payload);
    float value = averagePackedInt16Values(payload, &demoWork->loadedCutCount);
    demoWork->elapsedTime = 0.0f;
    demoWork->endTime = value;
    demoWork->cutEndTime = value;
}

// Exact port of gcCheckStageLoadFinish (PREVIEW GAMECORE 0x401197C0)
// UPGRADED: mods -- gcCheckStageLoadFinish is hookable
inline std::int32_t gcCheckStageLoadFinish() {
    AOM_MOD_HOOK(gcCheckStageLoadFinish);
    return (stageReloadRequest() == -1) ? 1 : 0;
}

}  // namespace gamecore
