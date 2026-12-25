#pragma once

#include <cstdint>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/memory/ps2_memory.h"
#include "../../manager/character/character_class_struct.h"
#include "../../manager/animation/gaze_ik_work_struct.h"
#include "../../kernel/isys/sheet_header_struct.h"
#include "../../manager/motion/motion_ik_struct.h"
#include "plural_bone_ik_param_struct.h"

namespace gamecore {

extern int32_t DldSysUndefSymbol;

// Exact port of applyGazeHeadIkRateLimits (RETAIL GAMECORE 0x40226B40)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40203CF0 -- radians to degrees by one multiply
// UPGRADED: mods -- applyGazeHeadIkRateLimits is hookable
inline void applyGazeHeadIkRateLimits(int32_t charClassObj, uint8_t* node, int32_t negateFlag, float turnAngle,
                                      float pitchAngle) {
    AOM_MOD_HOOK(applyGazeHeadIkRateLimits, charClassObj, node, negateFlag, turnAngle, pitchAngle);
    ::manager::CharacterClass* const charClassObjObj =
        ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(static_cast<std::uint32_t>(charClassObj));
    using ::kernel::ps2mem::ps2ptr;
    const uint32_t undef = static_cast<uint32_t>(DldSysUndefSymbol);

    const uint32_t ref1 = reinterpret_cast<::manager::MotIkCtrlWork*>(node)->typeParameterRef;
    const uint32_t tag1 = *ps2ptr<uint32_t>(ref1);
    const uint32_t off1 = tag1 & ::kernel::ps2mem::kBackRefOffsetMask;
    const uint32_t gaze = static_cast<uint32_t>(static_cast<int32_t>(charClassObjObj->workModules[0]));
    const uint32_t base1 = off1 != 0 ? *ps2ptr<uint32_t>(ref1 - off1) : 0u;
    uint32_t rate = 0;
    if (base1 != 0 && base1 != undef)
        rate = ps2ptr<::kernel::SheetHeader>(base1)->dataAdrs +
               ((tag1 >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                   ps2ptr<::kernel::SheetHeader>(base1)->type->recordSize;

    const uint32_t off2 = *ps2ptr<uint32_t>(rate) & ::kernel::ps2mem::kBackRefOffsetMask;
    const uint32_t base2 = off2 != 0 ? *ps2ptr<uint32_t>(rate - off2) : 0u;
    uint32_t limits = 0;
    if (base2 != 0 && base2 != undef)
        limits =
            ps2ptr<::kernel::SheetHeader>(base2)->dataAdrs +
            ((*ps2ptr<uint32_t>(rate) >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                ps2ptr<::kernel::SheetHeader>(base2)->type->recordSize;

    ::manager::GazeIKWork* const gazeWork = ps2ptr<::manager::GazeIKWork>(gaze);
    gazeWork->pitchAngle = pitchAngle;
    gazeWork->turnAngle = turnAngle;

    constexpr float kRadToDeg = 0x1.ca5dcp+5f;  // 0x42652EE0
    if (0.0f <= turnAngle) {
        turnAngle = vu0::ps2_div(turnAngle * kRadToDeg, ps2ptr<GazeAddChannelDef>(limits)->limitYPos);
        if (1.0f < turnAngle)
            turnAngle = 1.0f;
    } else {
        turnAngle = vu0::ps2_div(turnAngle * kRadToDeg, ps2ptr<GazeAddChannelDef>(limits)->limitYNeg);
        if (turnAngle < -1.0f)
            turnAngle = -1.0f;
    }
    if (0.0f <= pitchAngle) {
        pitchAngle = vu0::ps2_div(pitchAngle * kRadToDeg, ps2ptr<GazeAddChannelDef>(limits)->limitXNeg);
        if (1.0f < pitchAngle)
            pitchAngle = 1.0f;
    } else {
        pitchAngle = vu0::ps2_div(pitchAngle * kRadToDeg, ps2ptr<GazeAddChannelDef>(limits)->limitXPos);
        if (pitchAngle < -1.0f)
            pitchAngle = -1.0f;
    }
    if (negateFlag == 0) {
        turnAngle = -turnAngle;
        pitchAngle = -pitchAngle;
    }
    ::manager::SetCharacterClassGazeAdditionChannelInfo(turnAngle, pitchAngle, charClassObj,
                                                        ps2ptr<const uint32_t>(rate));
}

}  // namespace gamecore
