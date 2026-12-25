#pragma once
#include "script_conditions_path_decls.h"
#include <cstdint>
#include "../scr_data_ctrl_work_struct.h"
#include "../../boss/boss_chara_work_struct.h"
#include "../../../kernel/isys/sheet_header_struct.h"
#include "../../stage/stage_layout_struct.h"
#include "../../../manager/animation/skel_focus_def_struct.h"

namespace manager {
void GetMotionNodeQuaternionPos(float* outQuat, float* outPos, std::uint8_t* obj, std::int32_t nodeId,
                                std::int32_t flags);
}

namespace gamecore {

extern int getPlayerColCont2(uint32_t param);
extern bool ColCont2_IsParentObj(void* colCont2, int objPtr);
extern std::int32_t ColCont2_IsColStatus(int32_t colCont2, uint64_t param2, uint64_t param3);
extern std::int32_t ColCont2_IsEventColStatus(int32_t colCont2Ptr, uint64_t mask, uint64_t expected);

inline int getSScriptWork();
// Exact port of SCRSoundConditionPlayerParentColAttr (RETAIL GAMECORE 0x4022BD70)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x402089E8 -- the status test reads the event attribute word (ColCont2_IsEventColStatus)
// UPGRADED: mods -- SCRSoundConditionPlayerParentColAttr is hookable
inline bool SCRSoundConditionPlayerParentColAttr(void* parentRef, uint64_t colAttrMask, uint64_t colAttrExpected) {
    AOM_MOD_HOOK(SCRSoundConditionPlayerParentColAttr, parentRef, colAttrMask, colAttrExpected);
    extern int32_t DldSysUndefSymbol;

    int* soundWork = ::kernel::ps2mem::ps2ptr<int>(static_cast<std::uint32_t>(getSScriptWork()));
    uint32_t* heapPtr = reinterpret_cast<uint32_t*>(parentRef);
    uint32_t relOffset = *heapPtr & ::kernel::ps2mem::kBackRefOffsetMask;
    int objSheet = 0;
    if (relOffset != 0) {
        objSheet = *reinterpret_cast<int*>(reinterpret_cast<char*>(heapPtr) - relOffset);
    }
    int gameObj;
    if (objSheet == 0 || objSheet == DldSysUndefSymbol) {
        gameObj = 0;
    } else {
        gameObj = static_cast<int>(
            ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<std::uint32_t>(objSheet))->dataAdrs);
    }

    bool result = false;
    if (*soundWork != 0) {
        bool parentMatch;
        if (gameObj == 0) {
            relOffset = *heapPtr & ::kernel::ps2mem::kBackRefOffsetMask;
            int basePtr = 0;
            if (relOffset != 0) {
                basePtr = *reinterpret_cast<int*>(reinterpret_cast<char*>(heapPtr) - relOffset);
            }
            parentMatch = (basePtr == 0);
        } else {
            parentMatch = false;
            void* colCont2 = reinterpret_cast<void*>(static_cast<intptr_t>(getPlayerColCont2(  // 40208a70
                static_cast<uint32_t>(*soundWork))));                                          // 40208a5c lw a0,0(s2)
            bool isParent = ColCont2_IsParentObj(colCont2, gameObj);
            if (isParent) {
                parentMatch = true;
            }
        }

        if (parentMatch) {
            int32_t colCont2 = getPlayerColCont2(static_cast<uint32_t>(*soundWork));
            std::int32_t colStatus = ColCont2_IsEventColStatus(colCont2, colAttrMask, colAttrExpected);
            result = (colStatus != 0);
        }
    }
    return result;
}

// Exact port of SCRConditionPlayerParentRangeColAttr (RETAIL GAMECORE 0x4021D9A0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401FB970 -- script control work offsets
// UPGRADED: mods -- SCRConditionPlayerParentRangeColAttr is hookable
inline uint32_t SCRConditionPlayerParentRangeColAttr(void* ctx, int64_t colAttrMask, int64_t attrFrom, int64_t attrTo) {
    AOM_MOD_HOOK(SCRConditionPlayerParentRangeColAttr, ctx, colAttrMask, attrFrom, attrTo);
    int64_t attrStep = 0x200000;
    ::gamecore::SCRDataCtrlWork* ctrl = getSCRDataCtrlWork(ctx);
    std::int32_t colStatus = 0;

    // Check collision type and set step size
    if ((colAttrMask != ::manager::kCollisionAttrEventMask) &&
        (attrStep = 0x800000000000, colAttrMask != ::manager::kCollisionAttrDpMask)) {
        return 0;
    }

    // Loop through range checking collision status
    do {
        if (attrTo < attrFrom) {
            return 0;
        }
        // An `lw`: a four-byte PS2 pointer word.
        uint32_t playerObjHandle = ctrl->playerObj.addr;
        int32_t colCont = getPlayerColCont2(playerObjHandle);
        colStatus = ColCont2_IsColStatus(colCont, colAttrMask, attrFrom);
        attrFrom = attrFrom + attrStep;
    } while (colStatus == 0);

    return 1;
}

// Exact port of SCRConditionUnagiDamageCheck (RETAIL GAMECORE 0x401CD1F0)
// UPGRADED: mods -- SCRConditionUnagiDamageCheck is hookable
inline int SCRConditionUnagiDamageCheck(void* scriptObj, int damageType) {
    AOM_MOD_HOOK(SCRConditionUnagiDamageCheck, scriptObj, damageType);
    const ::gamecore::UnagiWork* const bossWork =
        static_cast<const ::gamecore::UnagiWork*>(GetSCRCharaAIWorkPtr(scriptObj));
    if (damageType == 1) {
        return bossWork->damageCheck[1];
    } else if (damageType == 0) {
        return bossWork->damageCheck[0];
    } else if (damageType == 2) {
        return bossWork->damageCheck[2];
    }
    return 0;
}

// Exact port of SCRConditionVolumeCheckForBoneByGameObj (PREVIEW GAMECORE 0x401FE2E8):
// UPGRADED: mods -- SCRConditionVolumeCheckForBoneByGameObj is hookable
inline uint64_t SCRConditionVolumeCheckForBoneByGameObj(uint64_t selfObj, uint32_t volumeRef, uint32_t* boneObjRef,
                                                        uint32_t* volumeObjRef) {
    AOM_MOD_HOOK(SCRConditionVolumeCheckForBoneByGameObj, selfObj, volumeRef, boneObjRef, volumeObjRef);
    // Resolve volume-host object (volumeObjRef)
    int objSheet;
    if ((*volumeObjRef & ::kernel::ps2mem::kBackRefOffsetMask) == 0) {
        objSheet = 0;
    } else {
        objSheet = *reinterpret_cast<int*>(reinterpret_cast<char*>(volumeObjRef) -
                                           (*volumeObjRef & ::kernel::ps2mem::kBackRefOffsetMask));
    }
    int gameObj;
    if (objSheet == 0) {
        gameObj = 0;
    } else if (objSheet == static_cast<int>(DldSysUndefSymbol)) {
        gameObj = 0;
    } else {
        gameObj = static_cast<int>(
            ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<std::uint32_t>(objSheet))->dataAdrs);
    }

    // Resolve target object that owns the bone (boneObjRef)
    uint32_t boneRelOffset = *boneObjRef & ::kernel::ps2mem::kBackRefOffsetMask;
    int boneSheet;
    if (boneRelOffset == 0) {
        boneSheet = 0;
    } else {
        boneSheet = *reinterpret_cast<int*>(reinterpret_cast<char*>(boneObjRef) - boneRelOffset);
    }
    int focusDef;
    if ((boneSheet == 0) || (boneSheet == static_cast<int>(DldSysUndefSymbol))) {
        focusDef = 0;
    } else {
        focusDef =
            static_cast<int>(
                ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(boneSheet))->dataAdrs) +
            ((*boneObjRef >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                static_cast<int>(::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(boneSheet))
                                     ->type->recordSize);
    }

    uint8_t nodeQuat[16];
    uint8_t nodePos[16];
    ::manager::GetMotionNodeQuaternionPos(
        reinterpret_cast<float*>(nodeQuat), reinterpret_cast<float*>(nodePos),
        reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(selfObj))),
        ::kernel::ps2mem::ps2ptr<::manager::SkelFocusDef>(static_cast<uint32_t>(focusDef))->focusNode,
        1);  // 0x401FE3A8 lw a3,8(v0): no null test

    uint64_t inside = 0;
    if ((gameObj != 0) && (::kernel::ps2mem::ps2ptr<GameObject>(static_cast<std::uint32_t>(gameObj))->loadedObj != 0)) {
        uint8_t volumeResult[96];
        inside = static_cast<uint64_t>(::manager::CheckPositionInsideOfJudgeVolumeObject(
            reinterpret_cast<int32_t*>(volumeResult),
            static_cast<int32_t>(::kernel::ps2mem::ps2ptr<GameObject>(static_cast<std::uint32_t>(gameObj))->loadedObj),
            reinterpret_cast<const uint32_t*>(static_cast<uintptr_t>(volumeRef)),
            reinterpret_cast<const float*>(nodePos)));
    }
    return inside;
}
}  // namespace gamecore
