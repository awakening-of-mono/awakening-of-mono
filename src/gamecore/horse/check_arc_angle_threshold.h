#pragma once

#include <cmath>
#include <cstdint>
#include <cstring>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/math/ios_math_constants.h"  // ::ZeroVector
#include "../../kernel/memory/ps2_memory.h"        // ps2lowp: faithful sub-64KB low-RAM route
#include "../../link/extern_c_forward_decls.h"     // canonical unresolved helper decls
#include "../player/player_start.h"
#include "../../manager/character/character_class_struct.h"
#include "../path/user_path_work_struct.h"
#include "../motion/move_ctrl_work_struct.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "../script/scr_mode_status_struct.h"
// horseCtrlIsNearTarget for checkArcAngleAccel below (GAMECORE 0x401EBA48). Ordinary `inline` (external
// linkage, unlike the two above), so a forward declaration reaches its real definition
// without needing to include that file.
namespace gamecore {
std::uint32_t horseCtrlIsNearTarget(std::uint8_t* obj, std::uint32_t mode);
}

// Canonical spellings of the leaves called below, copied verbatim from their defining
// headers.  Each is `inline` at its definition; none has C linkage.
namespace kernel {
inline float iosGetATan2fExact(float x, float z);  // 0x40011480
}  // namespace kernel

namespace gamecore {
inline float adjustCurveAngleForCollision(uint8_t* obj, float angle, float baseMoveWork,
                                          float scale);  // 0x401DF828
}  // namespace gamecore

inline int32_t chkAttainExecLayout(const uint8_t* dataStruct, const uint8_t* targetPoint,
                                   const ::manager::LayoutClass* layout, const ::manager::CharacterClass* quatSource);
inline void dispatchCodePointerTable(std::uint8_t* obj, std::int32_t mode, float angle);

// Exact port of checkArcAngleAccel (RETAIL GAMECORE 0x4020B470)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401EBE30 -- horse move control work and character class offsets
// UPGRADED: mods -- checkArcAngleAccel is hookable
// UNRECOVERABLE: none -- every relocation carries a symbol NAME, and both data-import cells
// already have a verified faithful accessor in the tree.
inline void checkArcAngleAccel(std::uint8_t* obj, std::int32_t mode) {
    AOM_MOD_HOOK(checkArcAngleAccel, obj, mode);
    using namespace ::gamecore::player_start_re;
    ::gamecore::HorseTmpWork* const tmp = reinterpret_cast<::gamecore::HorseTmpWork*>(obj);

    std::uint32_t objId = tmp->base.object.addr;
    ::manager::CharaCtrlSetScriptCtrlStatus(
        ::kernel::ps2mem::ps2ptr<void>(objId),
        importedRecordField("ScriptCtrlDef_SCRAccel", offsetof(::gamecore::ScriptCtrlDef, statusBit)));

    if (::gamecore::horseCtrlIsNearTarget(obj, static_cast<std::uint32_t>(mode)) != 0) {
        ::manager::CharaCtrlSetScriptCtrlStatus(
            ::kernel::ps2mem::ps2ptr<void>(objId),
            importedRecordField("ScriptCtrlDef_SCRDash", offsetof(::gamecore::ScriptCtrlDef, statusBit)));
        return;  // 401ebe94 tail `j`
    }

    if (tmp->horseCtrlWork->allowMaxSpeed < tmp->base.motionSpeed) {
        ::manager::CharacterClass* p14 = tmp->base.characterClass.get();
        reinterpret_cast<std::int32_t&>(p14->variablePlaybackRate) = 0;
    }
}

// Exact port of checkArcAngleThreshold (RETAIL GAMECORE 0x4020AB80)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401EB5E0 -- a turn also fires when work +0x160 is past +/-pi/6 and |angle| > 3pi/4; constants re-rounded
// UPGRADED: mods -- checkArcAngleThreshold is hookable
inline void checkArcAngleThreshold(uint8_t* tmpRaw, uint8_t* attainFlag) {
    AOM_MOD_HOOK(checkArcAngleThreshold, tmpRaw, attainFlag);
    using namespace vu0;

    uint8_t* tmpBytes = tmpRaw;
    uint8_t* isAttain = attainFlag;
    ::gamecore::HorseTmpWork* const tmp = reinterpret_cast<::gamecore::HorseTmpWork*>(tmpBytes);

    ::gamecore::HorseCtrlWork* horseCtrl = tmp->horseCtrlWork.get();
    uint8_t* selfLayout = ::kernel::ps2mem::ps2ptr<uint8_t>(tmp->base.layoutClass.addr);
    uint8_t* pathWork = ::kernel::ps2mem::ps2ptr<uint8_t>(tmp->base.pathWork.addr);
    ::gamecore::UserPathWork* const pathWorkObj = reinterpret_cast<::gamecore::UserPathWork*>(pathWork);
    uint8_t* lastPassagePos = reinterpret_cast<uint8_t*>(horseCtrl->lastPassagePos);

    // Phase 1: direction vector from (s1+0x50) to target, transform, XZ length, normalize, atan2
    // +0x134/+0x138 are 4-byte PS2 pointer fields (`lw`): a host 8-byte read
    // would carry the neighbouring field in its upper word.
    uint8_t* targetPtr = ::kernel::ps2mem::ps2ptr<uint8_t>(
        static_cast<std::uint32_t>(reinterpret_cast<const ::manager::LayoutClass*>(selfLayout)->posPtr.addr));
    vec4f dirVec = vsub(load(lastPassagePos), load(targetPtr));
    dirVec.w = 1.0f;

    vec4f matCol0 = load(tmp->base.invRotMatrix[0]);
    vec4f matCol1 = load(tmp->base.invRotMatrix[1]);
    vec4f matCol2 = load(tmp->base.invRotMatrix[2]);
    vec4f matCol3 = load(tmp->base.invRotMatrix[3]);
    vec4f transformed = mat4_mul_vec4(matCol0, matCol1, matCol2, matCol3, dirVec);

    // Clear y for XZ-plane projection (original: sw zero at sp+4)
    transformed.y = 0.0f;

    // XZ length: vsqrt Q,vf7w; cfc2 v0,vc22; mtc1 v0,f21
    float xzLen = vsqrt(dot3(transformed, transformed));
    float targetDist = xzLen;

    transformed = vmove_xyz(transformed, vmulq(transformed, vrsqrt(VF00.w, dot3(transformed, transformed))));

    // atan2(x, z) of normalized direction (original: lwc1 f12,0(sp); lwc1 f13,8(sp); jal iosGetATan2fExact)
    float angle = ::kernel::iosGetATan2fExact(transformed.x, transformed.z);

    // Call adjustCurveAngleForCollision with angle, pi/2 (0x3FC90FDA), 2.0 (0x40000000)
    float f13_arg;
    {
        uint32_t _u = 0x3FC90FDAu;
        std::memcpy(&f13_arg, &_u, 4);
    }
    float f14_arg;
    {
        uint32_t _u = 0x40000000u;
        std::memcpy(&f14_arg, &_u, 4);
    }
    float steerAngle = ::gamecore::adjustCurveAngleForCollision(tmpBytes, angle, f13_arg, f14_arg);

    // Phase 2: compute delta and scaled rate
    float oldAngleVal = horseCtrl->prevSteerAngle;
    float delta = ::vu0::ps2_fsub(steerAngle, oldAngleVal);
    horseCtrl->prevSteerAngle = steerAngle;

    float globalRate = gcGlobal()->animeDelta;
    float multA0 = tmp->base.deltaTime;
    float turnRate = ::vu0::ps2_fmul(::vu0::ps2_div(delta, globalRate), multA0);

    float ratio2_rate = horseCtrl->moveSpeed;
    float arrivalTime = ::vu0::ps2_div(targetDist, ratio2_rate);

    // Every CharaCtrlSetScriptCtrlStatus site below loads its OWN ScriptCtrlDef_* import
    // cell (its own HI16/LO16 pair) -- six different records, not one shared cell.
    using namespace ::gamecore::player_start_re;
    std::uint32_t objId = tmp->base.object.addr;

    // Phase 3: path dispatch based on identity comparison
    uint32_t idA = horseCtrl->surfaceNormalMotion;
    uint32_t idB = *tmp->base.animationClass.get();

    if (idA != idB) {
        // --- Path B: identities differ ---
        float absF20 = steerAngle < 0.0f ? -steerAngle : steerAngle;
        float rate1_64 = horseCtrl->rotationLimit;
        float ratioVal = ::vu0::ps2_div(absF20, rate1_64);

        if (ratioVal < arrivalTime && (isAttain == nullptr || pathWorkObj->attainRange[5] < targetDist)) {
            ::manager::CharacterClass* s0_14_ptr = tmp->base.characterClass.get();
            uint32_t checkVal = s0_14_ptr->controlMode;
            uint32_t idVal = horseCtrl->base.stopCtrlMode;
            if (checkVal == idVal) {
                checkArcAngleAccel(tmpBytes, static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(isAttain)));
                return;
            }
        }

        const float kThresh3Deg = __builtin_bit_cast(float, 0x3D56774Fu);
        const float kPiOver6 = __builtin_bit_cast(float, 0x3F060A91u);
        const float k3PiOver4 = __builtin_bit_cast(float, 0x4016CBE3u);
        const float side = tmp->motionDirAngle;

        const char* turn = nullptr;
        if (kThresh3Deg < steerAngle && -kThresh3Deg <= ::vu0::ps2_fadd(steerAngle, turnRate)) {
            turn = "ScriptCtrlDef_SCRGoR";
        } else if (kPiOver6 < side && k3PiOver4 < absF20) {
            turn = "ScriptCtrlDef_SCRGoR";
        } else if (steerAngle < -kThresh3Deg && ::vu0::ps2_fadd(steerAngle, turnRate) <= kThresh3Deg) {
            turn = "ScriptCtrlDef_SCRGoL";
        } else if (side < -kPiOver6 && k3PiOver4 < absF20) {
            turn = "ScriptCtrlDef_SCRGoL";
        }
        if (turn != nullptr) {
            ::manager::CharaCtrlSetScriptCtrlStatus(
                ::kernel::ps2mem::ps2ptr<void>(objId),
                importedRecordField(turn, offsetof(::gamecore::ScriptCtrlDef, statusBit)));
            std::uint32_t ret = ::gamecore::horseCtrlIsNearTarget(
                tmpBytes, static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(isAttain)));
            if (ret != 0) {
                ::manager::CharaCtrlSetScriptCtrlStatus(
                    ::kernel::ps2mem::ps2ptr<void>(objId),
                    importedRecordField("ScriptCtrlDef_SCRDash", offsetof(::gamecore::ScriptCtrlDef, statusBit)));
            }
            return;
        }

        if (isAttain != nullptr) {
            const ::manager::LayoutClass* selfLayoutCls =
                ::kernel::ps2mem::ps2ptr<const ::manager::LayoutClass>(tmp->base.layoutClass.addr);
            const ::manager::CharacterClass* charaClass =
                ::kernel::ps2mem::ps2ptr<const ::manager::CharacterClass>(tmp->base.characterClass.addr);
            int32_t result = chkAttainExecLayout(pathWork, lastPassagePos, selfLayoutCls, charaClass);
            uint32_t flagE0 = static_cast<uint32_t>(pathWorkObj->attainMode);
            if (flagE0 == 0 && result == ::gamecore::kAttainExecInside) {
                ::manager::CharaCtrlSetScriptCtrlStatus(
                    ::kernel::ps2mem::ps2ptr<void>(objId),
                    importedRecordField("ScriptCtrlDef_SCRStop", offsetof(::gamecore::ScriptCtrlDef, statusBit)));
            } else {
                dispatchCodePointerTable(tmpBytes, result, steerAngle);
            }
        } else {
            uint32_t check740 = tmp->base.characterClass->controlMode;
            uint32_t id20 = horseCtrl->base.stopCtrlMode;
            if (check740 != id20) {
                return;
            }
            checkArcAngleAccel(tmpBytes, 0);
        }

    } else {
        // --- Path A: identities match ---
        const float THRESH_80DEG = __builtin_bit_cast(float, 0x3FB2B8C2u);  // 80 deg in rad

        if (THRESH_80DEG < steerAngle) {
            ::manager::CharaCtrlSetScriptCtrlStatus(
                ::kernel::ps2mem::ps2ptr<void>(objId),
                importedRecordField("ScriptCtrlDef_SCRFastR", offsetof(::gamecore::ScriptCtrlDef, statusBit)));
        } else if (steerAngle < -THRESH_80DEG) {
            ::manager::CharaCtrlSetScriptCtrlStatus(
                ::kernel::ps2mem::ps2ptr<void>(objId),
                importedRecordField("ScriptCtrlDef_SCRFastL", offsetof(::gamecore::ScriptCtrlDef, statusBit)));
        }
        // else: -80° <= f20 <= 80° — no action, just return
    }
}

// Exact port of dispatchCodePointerTable (RETAIL GAMECORE 0x4020AF38)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401EB930 -- mode 0 with a negative angle past 3pi/4 goes right when work +0x160 > pi/6; pi/2 is 0x3FC90FDA
// UPGRADED: mods -- dispatchCodePointerTable is hookable
// UNRECOVERABLE: PS2 EABI independent pools. CHOICE = GPRs first; tie-breaker = none,
// f12 is clearly the angle operand the float comparisons use.
inline void dispatchCodePointerTable(std::uint8_t* obj, std::int32_t mode, float angle) {
    AOM_MOD_HOOK(dispatchCodePointerTable, obj, mode, angle);
    using ::gamecore::player_start_re::importedRecordField;
    ::gamecore::HorseTmpWork* const tmp = reinterpret_cast<::gamecore::HorseTmpWork*>(obj);
    void* const charaObj = reinterpret_cast<void*>(static_cast<std::uintptr_t>(tmp->base.object.addr));

    // Jump table at .data 0x40233D50: modes 1 and 4 return, 2 accelerates, 3 stops.
    switch (static_cast<std::uint32_t>(mode)) {
    case ::gamecore::kAttainExecOutside: {
        const float absAngle = std::fabs(angle);
        if (!(__builtin_bit_cast(float, 0x3FC90FDAu) < absAngle)) {
            checkArcAngleAccel(obj, 1);
            return;
        }
        if (0.0f <= angle) {
            ::manager::CharaCtrlSetScriptCtrlStatus(
                charaObj, importedRecordField("ScriptCtrlDef_SCRGoR", offsetof(::gamecore::ScriptCtrlDef, statusBit)));
            return;
        }
        if (__builtin_bit_cast(float, 0x4016CBE3u) < absAngle &&
            __builtin_bit_cast(float, 0x3F060A91u) < tmp->motionDirAngle) {
            ::manager::CharaCtrlSetScriptCtrlStatus(
                charaObj, importedRecordField("ScriptCtrlDef_SCRGoR", offsetof(::gamecore::ScriptCtrlDef, statusBit)));
            return;
        }
        ::manager::CharaCtrlSetScriptCtrlStatus(
            charaObj, importedRecordField("ScriptCtrlDef_SCRGoL", offsetof(::gamecore::ScriptCtrlDef, statusBit)));
        return;
    }
    case ::gamecore::kAttainExecTooFar:
        checkArcAngleAccel(obj, 1);
        return;
    case ::gamecore::kAttainExecTooNear:
        ::manager::CharaCtrlSetScriptCtrlStatus(
            charaObj, importedRecordField("ScriptCtrlDef_SCRStop", offsetof(::gamecore::ScriptCtrlDef, statusBit)));
        return;
    case ::gamecore::kAttainExecFacingAway:
        if (0.0f <= angle) {
            ::manager::CharaCtrlSetScriptCtrlStatus(
                charaObj, importedRecordField("ScriptCtrlDef_SCRGoR", offsetof(::gamecore::ScriptCtrlDef, statusBit)));
        } else {
            ::manager::CharaCtrlSetScriptCtrlStatus(
                charaObj, importedRecordField("ScriptCtrlDef_SCRGoL", offsetof(::gamecore::ScriptCtrlDef, statusBit)));
        }
        return;
    default:
        return;
    }
}
