#pragma once

#include <cstdint>
#include <cstring>
#include "../../kernel/math/vu0_intrinsics.h"
#include "scr_data_ctrl_work_struct.h"
#include "../../kernel/isys/sheet_header_struct.h"

extern "C" void _SCRStartLWS(uint64_t handle, int32_t frame, int32_t mode, int32_t flags);

namespace manager {
int64_t ClipCollisionDirectCallBack(int32_t* out, float* pos, float* ray, int32_t params,
                                    int32_t (*filterCb)(void*, void*),
                                    int32_t (*preCb)(void*, void*, void*, void*, float),
                                    int32_t (*sweepCb)(void*, void*, void*), int32_t (*recCb)(void*, void*),
                                    void* userArg);
void flushScriptObjImmediate(uint8_t* scriptObj);
}

namespace gamecore {

// Exact port of startHintWork (RETAIL GAMECORE 0x40222918)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401FFC10 -- the hint index is game int work 14 (preview 16)
// UPGRADED: mods -- startHintWork is hookable
inline void startHintWork() {
    AOM_MOD_HOOK(startHintWork);
    std::int32_t result = _gameIWorkChk(0x0e);
    if (result == -1) {
        _gameIWorkSet(0x0e, 0);
    }
}

// Exact port of SCRConditionHintPlayFunc (RETAIL GAMECORE 0x40222950)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401FFC48 -- script control work offsets; the hint index is game int work 14 (preview 16)
// UPGRADED: mods -- SCRConditionHintPlayFunc is hookable
// The packed-ref base is the WORD at container+0x10 (`lw a0,16(a0)`).
inline uint32_t SCRConditionHintPlayFunc(void* ctx, uint32_t* packedRef) {
    AOM_MOD_HOOK(SCRConditionHintPlayFunc, ctx, packedRef);
    const ::gamecore::SCRDataCtrlWork* scrBytes = getSCRDataCtrlWork(ctx);

    const uint32_t packed = *packedRef;
    const uint32_t back = packed & ::kernel::ps2mem::kBackRefOffsetMask;
    const uint32_t container =
        (back == 0) ? 0u : *reinterpret_cast<const uint32_t*>(reinterpret_cast<const char*>(packedRef) - back);
    uint32_t entry = 0;  // s1
    if (container != 0 && container != static_cast<uint32_t>(DldSysUndefSymbol)) {
        const uint32_t desc = ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(container)->type.addr;
        const uint32_t stride = ::kernel::ps2mem::ps2ptr<const ::kernel::SheetType>(desc)->recordSize;
        entry = ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(container)->dataAdrs +
                ((packed >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) * stride;
    }

    const int32_t table = static_cast<int32_t>(scrBytes->hintData.addr);
    if (table == 0)
        return 0;
    if (::gamecore::_gameIWorkChk(0x0e) == -1)
        return 0;
    if (!(static_cast<int32_t>(::gamecore::_gameIWorkChk(0x0e)) < scrBytes->hintCount))
        return 0;
    const int32_t idx = static_cast<int32_t>(::gamecore::_gameIWorkChk(0x0e));
    if (entry != static_cast<uint32_t>(table + idx * 0x1c))
        return 0;
    return (scrBytes->hintPlayed != 0) ? 1u : 0u;
}

// Exact port of SCRConditionHintOverPlayCount (RETAIL GAMECORE 0x40222A50)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401FFD48 -- script control work offsets
// UPGRADED: mods -- SCRConditionHintOverPlayCount is hookable
inline bool SCRConditionHintOverPlayCount(int count, const ::gamecore::SCRDataCtrlWork* scrWork) {
    AOM_MOD_HOOK(SCRConditionHintOverPlayCount, count, scrWork);
    return count <= scrWork->hintPlayCount;
}

// Exact port of SCRConditionHintEqualPlayCount (RETAIL GAMECORE 0x40222A80)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401FFD78 -- script control work offsets
// UPGRADED: mods -- SCRConditionHintEqualPlayCount is hookable
inline bool SCRConditionHintEqualPlayCount(int count, const char* scrWorkRaw) {
    AOM_MOD_HOOK(SCRConditionHintEqualPlayCount, count, scrWorkRaw);
    const ::gamecore::SCRDataCtrlWork* const scrWork = reinterpret_cast<const ::gamecore::SCRDataCtrlWork*>(scrWorkRaw);
    return count == scrWork->hintPlayCount;
}

}  // namespace gamecore
