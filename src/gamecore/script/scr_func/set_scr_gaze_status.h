#pragma once
#include <cstdint>
#include "../scr_data_ctrl_work_struct.h"
#include "../scr_mode_status_struct.h"
#include "../../../kernel/isys/sheet_header_struct.h"

// Include dependencies
namespace gamecore {
void setRatioGazeIKWork(::manager::CharacterClass* aiWork, float f12, float f13, float f14);
void setGoingAngleGazeIKWork(::manager::CharacterClass* aiWork, float goingAngle);
void setSubParamGazeIKWork(::manager::CharacterClass* aiWork, uint32_t subParam);
void setExecRootQuatGazeIKWork(::manager::CharacterClass* aiWork, uint32_t execRootQuat);
void setExecGazeCtrlWork(GazeCtrlWork* gazeCtrlWork, uint32_t exec);
void setNextDistGazeCtrlWork(float nextDist, GazeCtrlWork* gazeCtrlWork);
void setViewJudgeGazeCtrlWork(GazeCtrlWork* gazeCtrlWork, uint32_t viewJudge);
void setGazeCoffGazeCtrlWork(float coefficient, GazeCtrlWork* gazeCtrlWork);
void setValidPosGazeCtrlWork(GazeCtrlWork* gazeCtrlWork, uint32_t validPos);
void setObjGazeCtrlWork(int gazeCtrlWork, intptr_t obj);
void setBirdModeGazeCtrlWork(int gazeCtrlWork, uint32_t birdMode);
}

// DldSysUndefSymbol (sect=0 import, 0x401fa41c / 0x401fa4c4): the one storage is the
// manager-scope cell in link_globals.cpp.
namespace manager {
extern int DldSysUndefSymbol;
}

namespace gamecore {

// Exact port of setSCRGazeStatus (RETAIL GAMECORE 0x4021C430)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401FA3D0 -- script control work offsets; gaze status 5 shares case 3
// UPGRADED: mods -- setSCRGazeStatus is hookable
inline void setSCRGazeStatus(int32_t obj, intptr_t workBase, intptr_t handle) {
    AOM_MOD_HOOK(setSCRGazeStatus, obj, workBase, handle);
    int32_t s2_obj = obj;
    ::gamecore::SCRDataCtrlWork* s3_work = reinterpret_cast<::gamecore::SCRDataCtrlWork*>(workBase);

    // Extract object reference from handle using mask 0x3ffff
    uint32_t a3_rawHandle = *reinterpret_cast<uint32_t*>(handle);
    uint32_t mask = ::kernel::ps2mem::kBackRefOffsetMask;
    uint32_t v0_masked = a3_rawHandle & mask;

    intptr_t a2_objRef;
    if (v0_masked == 0) {
        a2_objRef = 0;
    } else {
        // Subtract mask offset to get base, then load
        intptr_t v0_base = handle - v0_masked;
        a2_objRef = *reinterpret_cast<uint32_t*>(v0_base);
    }

    // Validate object and extract field using bits [18:6]
    intptr_t s1_gazeData;
    if (a2_objRef == 0) {
        s1_gazeData = 0;
    } else {
        // Check against DldSysUndefSymbol (KERNEL sentinel at DldSysUndefSymbol)
        uint32_t v1_sentinel = ::manager::DldSysUndefSymbol;

        if (static_cast<uint32_t>(a2_objRef) == v1_sentinel) {
            s1_gazeData = 0;
        } else {
            // Extract field index from bits [18:6] and compute offset
            uint32_t v0_index =
                (a3_rawHandle >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask;

            const ::kernel::SheetHeader* const sheet = reinterpret_cast<const ::kernel::SheetHeader*>(a2_objRef);
            intptr_t a1_inner = sheet->type.addr;
            intptr_t a0_base = sheet->dataAdrs;
            uint32_t v1_stride = reinterpret_cast<const ::kernel::SheetType*>(a1_inner)->recordSize;

            uint32_t v0_offset = v0_index * v1_stride;
            s1_gazeData = a0_base + v0_offset;
        }
    }

    // Early return if no valid gaze data
    if (s1_gazeData == 0) {
        return;
    }

    const SCRGazeStatus* const gazeStatus = reinterpret_cast<const SCRGazeStatus*>(s1_gazeData);
    GazeCtrlWork* const s0_gazeCtrlWork = &s3_work->gazeCtrlWork;
    intptr_t s0_gazeCtrl = reinterpret_cast<int64_t>(s0_gazeCtrlWork);

    // Setup gaze IK ratio parameters
    ::manager::CharacterClass* v0_aiWorkObj =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(s2_obj)));
    ::manager::CharacterClass* v0_aiWork = v0_aiWorkObj;
    float f12 = gazeStatus->limitRatioY;
    float f13 = gazeStatus->limitRatioXNeg;
    float f14 = gazeStatus->limitRatioXPos;
    setRatioGazeIKWork(v0_aiWorkObj, f12, f13, f14);

    // Set going angle
    v0_aiWork = reinterpret_cast<::manager::CharacterClass*>(
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(s2_obj))));
    v0_aiWorkObj = v0_aiWork;
    f12 = gazeStatus->goingAngle;
    setGoingAngleGazeIKWork(v0_aiWorkObj, f12);

    // Extract second object reference from s1[40] and set sub-parameters
    v0_aiWork = reinterpret_cast<::manager::CharacterClass*>(
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(s2_obj))));
    v0_aiWorkObj = v0_aiWork;
    intptr_t v1_handle2 = reinterpret_cast<intptr_t>(&gazeStatus->gazeSubParam);
    ::manager::CharacterClass* const a3_aiWork = v0_aiWorkObj;

    uint32_t a2_rawHandle2 = *reinterpret_cast<uint32_t*>(v1_handle2);
    mask = ::kernel::ps2mem::kBackRefOffsetMask;
    uint32_t v0_masked2 = a2_rawHandle2 & mask;

    intptr_t a0_objRef2;
    if (v0_masked2 == 0) {
        a0_objRef2 = 0;
    } else {
        intptr_t v0_base2 = v1_handle2 - v0_masked2;
        a0_objRef2 = *reinterpret_cast<uint32_t*>(v0_base2);
    }

    intptr_t a1_subParam;
    if (a0_objRef2 == 0) {
        a1_subParam = 0;
    } else {
        uint32_t v1_sentinel2 = ::manager::DldSysUndefSymbol;

        if (static_cast<uint32_t>(a0_objRef2) == v1_sentinel2) {
            a1_subParam = 0;
        } else {
            uint32_t v0_index2 =
                (a2_rawHandle2 >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask;

            const ::kernel::SheetHeader* const sheet = reinterpret_cast<const ::kernel::SheetHeader*>(a0_objRef2);
            intptr_t a1_inner2 = sheet->type.addr;
            intptr_t a0_base2 = sheet->dataAdrs;
            uint32_t v1_stride2 = reinterpret_cast<const ::kernel::SheetType*>(a1_inner2)->recordSize;

            uint32_t v0_offset2 = v0_index2 * v1_stride2;
            a1_subParam = a0_base2 + v0_offset2;
        }
    }

    setSubParamGazeIKWork(a3_aiWork, static_cast<uint32_t>(a1_subParam));

    // Set exec root quaternion
    v0_aiWork = reinterpret_cast<::manager::CharacterClass*>(
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(s2_obj))));
    v0_aiWorkObj = v0_aiWork;
    uint32_t a1_execRootQuat = gazeStatus->execRootQuat;
    setExecRootQuatGazeIKWork(v0_aiWorkObj, a1_execRootQuat);

    // Configure gaze control work parameters
    uint32_t a1_exec = gazeStatus->exec;
    setExecGazeCtrlWork(s0_gazeCtrlWork, a1_exec);

    f12 = gazeStatus->nextDist;
    setNextDistGazeCtrlWork(f12, s0_gazeCtrlWork);

    uint32_t a1_viewJudge = gazeStatus->viewJudge;
    setViewJudgeGazeCtrlWork(s0_gazeCtrlWork, a1_viewJudge);

    f12 = gazeStatus->gazeCoff;
    setGazeCoffGazeCtrlWork(f12, s0_gazeCtrlWork);

    // Switch on status value (offset 12) to set final parameters
    uint32_t a0_status = gazeStatus->gazeTargetKind;
    if (a0_status >= 6) {
        return;
    }

    // The jump table sends 3, 4 and 5 to one case.
    switch (a0_status) {
    case kGazeTargetNone:
        setValidPosGazeCtrlWork(s0_gazeCtrlWork, 0);
        setObjGazeCtrlWork(static_cast<int>(s0_gazeCtrl), 0);
        setBirdModeGazeCtrlWork(static_cast<int>(s0_gazeCtrl), 0);
        break;

    case kGazeTargetPlayer: {
        setValidPosGazeCtrlWork(s0_gazeCtrlWork, 1);
        intptr_t a1_obj = s3_work->playerObj.addr;
        setObjGazeCtrlWork(static_cast<int>(s0_gazeCtrl), a1_obj);
        setBirdModeGazeCtrlWork(static_cast<int>(s0_gazeCtrl), 0);
        break;
    }

    case kGazeTargetBird:
        setValidPosGazeCtrlWork(s0_gazeCtrlWork, 0);
        setObjGazeCtrlWork(static_cast<int>(s0_gazeCtrl), 0);
        setBirdModeGazeCtrlWork(static_cast<int>(s0_gazeCtrl), 1);
        break;

    case kGazeTargetPos:
    case kGazeTargetPerception:
    case kGazeTargetNearBossObj:
        setValidPosGazeCtrlWork(s0_gazeCtrlWork, 1);
        setObjGazeCtrlWork(static_cast<int>(s0_gazeCtrl), 0);
        setBirdModeGazeCtrlWork(static_cast<int>(s0_gazeCtrl), 0);
        break;
    }
}

}  // namespace gamecore
