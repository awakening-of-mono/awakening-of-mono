#pragma once
#include "seamless_layout_struct.h"
#include "seamless_stage_decls.h"
#include "stage_data_struct.h"

namespace gamecore {

// Exact port of initiateStageLoad (RETAIL GAMECORE 0x40126E50)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40123360 -- the chip record is 0x9C bytes; no +0x12 loaded flag
// UPGRADED: mods -- initiateStageLoad is hookable
inline void initiateStageLoad(int32_t packed) {
    AOM_MOD_HOOK(initiateStageLoad, packed);
    const std::uintptr_t statusCell = ::kernel::ps2mem::createPartition(
        0x10, 0x10);  // the 0(sp) slot, one per call; low-4GB arena: a PS2 word in the sheet request
    int* const status = reinterpret_cast<int*>(statusCell);

    const int32_t area_index = (packed >> ::gamecore::kStageSegAreaShift) & ::gamecore::kStageSegAreaMask;
    const int32_t slot_index = (packed << 27) >> 27;
    const uint32_t stage_index =
        static_cast<uint32_t>((packed >> ::gamecore::kStageSegStageShift) & ::gamecore::kStageSegStageMask);

    using ::kernel::ps2mem::ps2ptr;
    const uint32_t ref = stageLayoutData() + static_cast<uint32_t>(area_index) * 0x9Cu + 8u;
    const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
    const uint32_t refBase = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
    int32_t group = 0;
    if (refBase != 0 && refBase != static_cast<uint32_t>(DldSysUndefSymbol))
        group = static_cast<int32_t>(ps2ptr<::kernel::SheetHeader>(refBase)->dataAdrs +
                                     tag.index() * ps2ptr<::kernel::SheetHeader>(refBase)->type->recordSize);

    // group is 0 whenever the link is unresolved, so the +0x3c slot is a PS2 address held in a
    // variable that may be 0 -- the sub-64KB reads/writes the binary performs there.
    uint32_t* slot_flags =
        &::kernel::ps2mem::ps2ptr<SeamlessLayout>(static_cast<uint32_t>(group + slot_index * 0x3c))->flags;
    *slot_flags &= 0xfffffffeu;  // 40123454/58

    uint32_t* sd = gcGetStageData(static_cast<int>(stage_index));
    uint8_t* desc = (sd != nullptr) ? reinterpret_cast<uint8_t*>(sd)
                                    : reinterpret_cast<uint8_t*>(::kernel::ps2mem::ps2lowp<uint8_t>(0x00000000u));

    // 4012348c..a0: increment stored on BOTH paths (the store is the `bne` delay slot).
    uint16_t ref_count = static_cast<uint16_t>(reinterpret_cast<::gamecore::StageData*>(desc)->refCount + 1);
    reinterpret_cast<::gamecore::StageData*>(desc)->refCount = ref_count;
    if (ref_count == 1) {
        sheetMgrLoadSegmentIndex(0, static_cast<int>(stage_index), status);
        ::manager::sheetMgrNopSegmentIndex(0);
        while (static_cast<uint32_t>(status[0] - 0xdeaf) > 1) {
            ::gamecore::scrRun();
        }
        if (status[0] != 0xdeb0) {
            initstage(::kernel::rootPtn, stage_index, static_cast<uint64_t>(area_index),
                      static_cast<uint64_t>(slot_index), 1, 0);
        }
    }

    *slot_flags = (*slot_flags & 0xfffffffcu) | 5u;  // 40123524..40
}

// Exact port of handleStageUnload (RETAIL GAMECORE 0x40127040)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40123560 -- the chip record is 0x9C bytes; no +0x12 loaded flag
// UPGRADED: mods -- handleStageUnload is hookable
inline void handleStageUnload(int32_t packed) {
    AOM_MOD_HOOK(handleStageUnload, packed);
    static std::uintptr_t s_status =
        ::kernel::ps2mem::createPartition(0x10, 0x10);  // low-4GB arena: a PS2 word in the sheet request
    int* const status = reinterpret_cast<int*>(s_status);

    const int32_t area_index = (packed >> ::gamecore::kStageSegAreaShift) & ::gamecore::kStageSegAreaMask;
    const int32_t slot_index = (packed << 27) >> 27;
    const uint32_t stage_index =
        static_cast<uint32_t>((packed >> ::gamecore::kStageSegStageShift) & ::gamecore::kStageSegStageMask);

    using ::kernel::ps2mem::ps2ptr;
    const uint32_t ref = stageLayoutData() + static_cast<uint32_t>(area_index) * 0x9Cu + 8u;
    const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
    const uint32_t refBase = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
    int32_t group = 0;
    if (refBase != 0 && refBase != static_cast<uint32_t>(DldSysUndefSymbol))
        group = static_cast<int32_t>(ps2ptr<::kernel::SheetHeader>(refBase)->dataAdrs +
                                     tag.index() * ps2ptr<::kernel::SheetHeader>(refBase)->type->recordSize);

    uint32_t* slot_flags =
        &::kernel::ps2mem::ps2ptr<SeamlessLayout>(static_cast<uint32_t>(group + slot_index * 0x3c))->flags;
    *slot_flags &= 0xfffffffbu;  // 40123600/28/2c

    uint32_t* sd = gcGetStageData(static_cast<int>(stage_index));
    uint8_t* desc = (sd != nullptr) ? reinterpret_cast<uint8_t*>(sd)
                                    : reinterpret_cast<uint8_t*>(::kernel::ps2mem::ps2lowp<uint8_t>(0x00000000u));

    uint16_t ref_count = static_cast<uint16_t>(reinterpret_cast<::gamecore::StageData*>(desc)->refCount - 1);
    reinterpret_cast<::gamecore::StageData*>(desc)->refCount = ref_count;
    if (ref_count == 0) {
        sheetMgrUnloadSegmentIndex(0, static_cast<int>(stage_index), status);
        while (static_cast<uint32_t>(status[0] - 0xdeaf) > 1) {
            ::gamecore::scrRun();
        }
    }

    *slot_flags &= 0xfffffffcu;  // 401236d0..e0
}

}  // namespace gamecore
