#pragma once
#include "../../../kernel/isys/sheet_header_struct.h"

#include "../scr_functions_decls.h"
#include <cstdint>
#include "../../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32
#include <cstring>
#include "../scr_condition/exec_condition.h"
#include "../../../manager/geometry/layout_class_struct.h"
#include "../scr_data_ctrl_work_struct.h"
#include "../../stage/stage_layout_struct.h"

namespace gamecore {
// Exact port of SCRFuncVolumeTime0Main (RETAIL GAMECORE 0x402174A8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401F5DD0 -- script control work offsets
// UPGRADED: mods -- SCRFuncVolumeTime0Main is hookable
inline void SCRFuncVolumeTime0Main(void* selfObj, uint32_t* volumeRef) {
    AOM_MOD_HOOK(SCRFuncVolumeTime0Main, selfObj, volumeRef);
    uint8_t stackBuf[96];  // auStack_90 in Ghidra; passed unfilled to callee
    uint32_t stackPos[4];  // uStack_30..uStack_24 (16-byte position vector)

    ::gamecore::SCRDataCtrlWork* ctrl = ::gamecore::getSCRDataCtrlWork(selfObj);
    uint32_t volumeRefWord = *volumeRef;
    uint64_t* playerPosCell = reinterpret_cast<uint64_t*>(static_cast<uintptr_t>(ctrl->playerLayout->posPtr.addr));
    uint32_t relOffset = volumeRefWord & ::kernel::ps2mem::kBackRefOffsetMask;

    // Copy 16-byte position vector (lq/sq sequence)
    stackPos[0] = static_cast<uint32_t>(*playerPosCell);
    stackPos[1] = static_cast<uint32_t>(*playerPosCell >> 0x20);
    stackPos[2] = *reinterpret_cast<uint32_t*>(playerPosCell + 1);
    stackPos[3] = *(reinterpret_cast<uint32_t*>(playerPosCell) + 3);

    // Resolve script-arg game object (NICO VM convention)
    int volumeSheet;
    if (relOffset == 0) {
        volumeSheet = 0;
    } else {
        volumeSheet = *reinterpret_cast<int*>(reinterpret_cast<char*>(volumeRef) - relOffset);
    }
    int volumeRecord;
    if ((volumeSheet == 0) || (volumeSheet == static_cast<int>(DldSysUndefSymbol))) {
        volumeRecord = 0;
    } else {
        volumeRecord =
            static_cast<int>(
                ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<std::uint32_t>(volumeSheet))
                    ->dataAdrs) +
            ((volumeRefWord >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                static_cast<int>(
                    ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<std::uint32_t>(volumeSheet))
                        ->type->recordSize);
    }

    std::int32_t inside = 0;
    bool ok = (volumeRecord != 0);
    if (ok) {
        inside = static_cast<std::int32_t>(::manager::CheckPositionInsideOfJudgeVolumeObject(
            reinterpret_cast<int32_t*>(stackBuf), static_cast<int32_t>(reinterpret_cast<uintptr_t>(selfObj)), volumeRef,
            reinterpret_cast<const float*>(stackPos)));
        ok = (inside != 0);
    }
    if (!ok) {
        reinterpret_cast<uint32_t&>(ctrl->volumeTime0) = 0;
    } else {
        ctrl->volumeTime0 = ctrl->volumeTime0 + (gcGlobal()->animeDelta);
    }
}

// Exact port of SCRFuncVolumeCheckByGameObjForSelfPos (PREVIEW GAMECORE 0x401FCE88):
// UPGRADED: mods -- SCRFuncVolumeCheckByGameObjForSelfPos is hookable
inline int SCRFuncVolumeCheckByGameObjForSelfPos(int32_t selfObj, uint32_t* volumeObjRef, uint32_t* volumeRef) {
    AOM_MOD_HOOK(SCRFuncVolumeCheckByGameObjForSelfPos, selfObj, volumeObjRef, volumeRef);
    int typeId = 0;
    uint32_t packed = *volumeObjRef & ::kernel::ps2mem::kBackRefOffsetMask;
    if (packed != 0) {
        int base = *reinterpret_cast<int*>(reinterpret_cast<char*>(volumeObjRef) - packed);
        if (base != 0 && base != static_cast<int>(DldSysUndefSymbol)) {
            typeId = static_cast<int>(
                ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(base))->dataAdrs);
        }
    }

    ::manager::LayoutClass* const playerObj = ::manager::GetLayoutClass(
        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(selfObj)));  // 401fcee4, a0 forwarded
    // 0x401FCEF0 `lq v0,0(v1)`: one contiguous 16-byte quad copied to sp+96.
    const float* posPtr = ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(playerObj->posPtr.addr));
    alignas(16) float pos[4];
    std::memcpy(pos, posPtr, sizeof pos);

    if (typeId != 0 && ::kernel::ps2mem::ps2ptr<GameObject>(static_cast<std::uint32_t>(typeId))->loadedObj != 0) {
        int geoObj = 0;
        uint32_t spacked = *volumeRef & ::kernel::ps2mem::kBackRefOffsetMask;
        if (spacked != 0) {
            int sbase = *reinterpret_cast<int*>(reinterpret_cast<char*>(volumeRef) - spacked);
            if (sbase != 0 && sbase != static_cast<int>(DldSysUndefSymbol)) {
                int table = static_cast<int>(
                    ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<std::uint32_t>(sbase))
                        ->type.addr);
                int stride = static_cast<int>(
                    ::kernel::ps2mem::ps2ptr<const ::kernel::SheetType>(static_cast<std::uint32_t>(table))->recordSize);
                geoObj = static_cast<int>(
                             ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<std::uint32_t>(sbase))
                                 ->dataAdrs) +
                         ((*volumeRef >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                             stride;
            }
        }

        if (geoObj != 0) {
            int32_t colBuf[24];  // 96 bytes -- auStack_90
            const int32_t hit = ::manager::CheckPositionInsideOfJudgeVolumeObject(
                colBuf,
                static_cast<int32_t>(
                    ::kernel::ps2mem::ps2ptr<GameObject>(static_cast<std::uint32_t>(typeId))->loadedObj),
                volumeRef, pos);
            if (hit != 0) {
                return 1;
            }
        }
    }
    return 0;
}

}  // namespace gamecore
