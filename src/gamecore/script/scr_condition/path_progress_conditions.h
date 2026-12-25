#pragma once

#include "scr_condition_decls.h"
#include <cstdint>
#include "../scr_data_ctrl_work_struct.h"

namespace gamecore {
// Exact port of SCRConditionAPFinish (RETAIL GAMECORE 0x4021E6F8)
// UPGRADED: mods -- SCRConditionAPFinish is hookable
inline int32_t SCRConditionAPFinish(void* ctx) {
    AOM_MOD_HOOK(SCRConditionAPFinish, ctx);
    uintptr_t ctrlWork = reinterpret_cast<uintptr_t>(getSCRDataCtrlWork(ctx));  // 401fc460, a0 forwarded
    return getPathExFinish(reinterpret_cast<void*>(ctrlWork), 2);
}

// Exact port of SCRConditionGPFinish (RETAIL GAMECORE 0x4021E720)
// UPGRADED: mods -- SCRConditionGPFinish is hookable
inline int32_t SCRConditionGPFinish(void* ctx) {
    AOM_MOD_HOOK(SCRConditionGPFinish, ctx);
    uintptr_t ctrlWork = reinterpret_cast<uintptr_t>(getSCRDataCtrlWork(ctx));  // 401fc488, a0 forwarded
    return getPathExFinish(reinterpret_cast<void*>(ctrlWork), 5);
}

// Exact port of SCRConditionPPFinish (PREVIEW GAMECORE 0x401FC4A8):
// UPGRADED: mods -- SCRConditionPPFinish is hookable
inline int32_t SCRConditionPPFinish(void* ctx) {
    AOM_MOD_HOOK(SCRConditionPPFinish, ctx);
    uintptr_t ctrlWork = reinterpret_cast<uintptr_t>(getSCRDataCtrlWork(ctx));  // 401fc4b0, a0 forwarded
    return getPathExFinish(reinterpret_cast<void*>(ctrlWork), 9);
}

// Exact port of SCRConditionPPPassageNum (RETAIL GAMECORE 0x4021E770)
// UPGRADED: mods -- SCRConditionPPPassageNum is hookable
inline bool SCRConditionPPPassageNum(void* selfObj, std::int32_t passageNum) {
    AOM_MOD_HOOK(SCRConditionPPPassageNum, selfObj, passageNum);
    uintptr_t ctrlWork = reinterpret_cast<uintptr_t>(getSCRDataCtrlWork(selfObj));
    std::int32_t curPassageNum = getPPointPasasgeNum(reinterpret_cast<uint8_t*>(ctrlWork));
    return passageNum == curPassageNum;
}

// Exact port of SCRConditionGPChanged (RETAIL GAMECORE 0x4021E7A8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401FC508 -- script control work offsets
// UPGRADED: mods -- SCRConditionGPChanged is hookable
inline int32_t SCRConditionGPChanged(void* selfObj) {
    AOM_MOD_HOOK(SCRConditionGPChanged, selfObj);
    uintptr_t ctrlWork = reinterpret_cast<uintptr_t>(getSCRDataCtrlWork(selfObj));
    ::gamecore::SCRDataCtrlWork* const ctrl = reinterpret_cast<::gamecore::SCRDataCtrlWork*>(ctrlWork);
    uint32_t groupID = ctrl->playerObj.addr;
    return changedGPIndex(selfObj, reinterpret_cast<void*>(ctrlWork), groupID);  // 4021e7d0 tail `j`
}

// Exact port of SCRConditionAPChanged (PREVIEW GAMECORE 0x401FC538):
// UPGRADED: mods -- SCRConditionAPChanged is hookable
inline uint32_t SCRConditionAPChanged(void* selfObj) {
    AOM_MOD_HOOK(SCRConditionAPChanged, selfObj);
    uintptr_t ctrlWork = reinterpret_cast<uintptr_t>(getSCRDataCtrlWork(selfObj));
    return changedAPIndex(selfObj, reinterpret_cast<void*>(ctrlWork));
}

// Exact port of SCRConditionDPGroupIDChanged (PREVIEW GAMECORE 0x401FC568):
// UPGRADED: mods -- SCRConditionDPGroupIDChanged is hookable
inline uint32_t SCRConditionDPGroupIDChanged(void* selfObj, void* dpRelateRef) {
    AOM_MOD_HOOK(SCRConditionDPGroupIDChanged, selfObj, dpRelateRef);
    uintptr_t ctrlWork = reinterpret_cast<uintptr_t>(getSCRDataCtrlWork(selfObj));
    int dpGroupID = getDPGroupID(selfObj, dpRelateRef);
    return changedDPGroupID(selfObj, reinterpret_cast<void*>(ctrlWork), static_cast<uint32_t>(dpGroupID), 0xffffffffu);
}

// Exact port of SCRConditionGPOrDPGroupIDChanged (RETAIL GAMECORE 0x4021E860)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401FC5C0 -- script control work offsets
// UPGRADED: mods -- SCRConditionGPOrDPGroupIDChanged is hookable
inline uint32_t SCRConditionGPOrDPGroupIDChanged(void* selfObj, void* dpRelateRef) {
    AOM_MOD_HOOK(SCRConditionGPOrDPGroupIDChanged, selfObj, dpRelateRef);
    uintptr_t ctrlWork = reinterpret_cast<uintptr_t>(getSCRDataCtrlWork(selfObj));
    ::gamecore::SCRDataCtrlWork* const ctrl = reinterpret_cast<::gamecore::SCRDataCtrlWork*>(ctrlWork);
    int dpGroupID = getDPGroupID(selfObj, dpRelateRef);
    uint32_t groupID = ctrl->playerObj.addr;
    std::int32_t gpChanged = changedGPIndex(selfObj, reinterpret_cast<void*>(ctrlWork), groupID);
    if (gpChanged == 0) {
        const std::int32_t dpChanged =
            changedDPGroupID(selfObj, reinterpret_cast<void*>(ctrlWork), dpGroupID, 0xffffffffu);
        if (dpChanged == 0) {
            return 0;
        }
    }
    return 1;
}

// Exact port of SCRConditionWayFinish (RETAIL GAMECORE 0x4021E8F8)
// UPGRADED: mods -- SCRConditionWayFinish is hookable
inline bool SCRConditionWayFinish(void* selfObj) {
    AOM_MOD_HOOK(SCRConditionWayFinish, selfObj);
    uintptr_t ctrlWork = reinterpret_cast<uintptr_t>(getSCRDataCtrlWork(selfObj));  // 401fc660/401fc66c
    return getWayFinish(static_cast<int>(ctrlWork));                                // 401fc670 TAIL CALL
}

// Exact port of SCRConditionPathStatus (RETAIL GAMECORE 0x4021E918)
// UPGRADED: mods -- SCRConditionPathStatus is hookable
inline int SCRConditionPathStatus(void* selfObj) {
    AOM_MOD_HOOK(SCRConditionPathStatus, selfObj);
    ::gamecore::UserPathWork* ctrlWork = reinterpret_cast<::gamecore::UserPathWork*>(
        reinterpret_cast<uintptr_t>(getSCRDataCtrlWork(selfObj)));  // a0 forwarded
    return getPathStatus(ctrlWork);                                 // 401fc690 TAIL CALL
}

// Exact port of SCRConditionPathPassageNum (PREVIEW GAMECORE 0x401FC698):
// UPGRADED: mods -- SCRConditionPathPassageNum is hookable
inline bool SCRConditionPathPassageNum(void* selfObj, std::int32_t passageNum) {
    AOM_MOD_HOOK(SCRConditionPathPassageNum, selfObj, passageNum);
    uintptr_t ctrlWork = reinterpret_cast<uintptr_t>(getSCRDataCtrlWork(selfObj));
    std::int32_t curPassageNum = getPassageNum(reinterpret_cast<void*>(ctrlWork));
    return passageNum == curPassageNum;
}
}  // namespace gamecore
