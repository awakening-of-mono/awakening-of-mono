#pragma once
#include "../ios/isys_accessors.h"
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32

#include <cstdint>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/math/ios_math_constants.h"  // ::ZDirVector
#include "../../link/extern_c_forward_decls.h"     // canonical unresolved helper decls
#include "../camera/camera_control_block_struct.h"

namespace gamecore {
extern void* GetSCRCharaAIWorkPtr(void* obj);
}
namespace gamecore {
extern void execPointListSort(void* pathWork, void* list, void* pos);
}
namespace gamecore {
extern int32_t getNearPoint(void* pathWork, int32_t mode, int32_t* outPointIdx, int32_t* outAreaIdx, void* list,
                            void* refPos, int32_t searchMode, int32_t pass);
}

namespace gamecore {
inline void tortoiseLaunchMissile(uint64_t selfObj, uint64_t playerPosAddr, uint64_t skelFocus);
}

// Exact port of triggerAIStateFromPositionPtr (RETAIL GAMECORE 0x401CBCA8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B3030 -- script control work offsets
// UPGRADED: mods -- triggerAIStateFromPositionPtr is hookable
inline void triggerAIStateFromPositionPtr(void* param) {
    AOM_MOD_HOOK(triggerAIStateFromPositionPtr, param);
    void* aiWork = ::gamecore::GetSCRCharaAIWorkPtr(param);
    ::manager::LayoutClass* ptr1 = static_cast<::gamecore::TortoiseWork*>(aiWork)->scrDataCtrlWork10.playerLayout.get();
    uint32_t value = ptr1->posPtr.addr;

    // Tail call: a0=param, a1=value, a2=*(&SkelFocusDef_BOSS_HEAD)
    ::gamecore::tortoiseLaunchMissile(reinterpret_cast<uint64_t>(param), static_cast<uint64_t>(value),
                                      static_cast<uint64_t>(::kernel::xff_import::rd32(
                                          ::kernel::xff_import::resolveImport("SkelFocusDef_BOSS_HEAD"))));
}

// Forward declarations for script object functions

// moved: decrementBossAICounter -> see TU restructure pass

namespace manager {
inline float GAMEUTIL_get_interp_ratio_interp_ratio_cntrl(const uint8_t* ctrl);
inline float GAMEUTIL_get_interp_yaw(float yaw1, float yaw2, float t);
}

// Exact port of interpolate_camera_values (PREVIEW GAMECORE 0x401B9AB0)
// Name invented: not in the binary
// UPGRADED: mods -- interpolate_camera_values is hookable
inline void interpolate_camera_values(uintptr_t defaultAngle) {
    AOM_MOD_HOOK(interpolate_camera_values, defaultAngle);
    uint8_t* base = reinterpret_cast<uint8_t*>(defaultAngle);
    ::gamecore::CameraDefaultAngle* const baseObj = reinterpret_cast<::gamecore::CameraDefaultAngle*>(base);

    if (baseObj->ratioCntrl.actInterpFlag == 1) {
        // Interpolate mode
        float t =
            ::manager::GAMEUTIL_get_interp_ratio_interp_ratio_cntrl(reinterpret_cast<uint8_t*>(&baseObj->ratioCntrl));

        float src1 = baseObj->interpStartYaw;
        float dst1 = baseObj->yawCntrl.currentAngle;
        float result1 = ::manager::GAMEUTIL_get_interp_yaw(src1, dst1, t);
        baseObj->interpYaw = result1;

        float src2 = baseObj->interpStartPitch;
        float dst2 = baseObj->pitchCntrl.currentAngle;
        float result2 = ::manager::GAMEUTIL_get_interp_pitch(src2, dst2, t);
        baseObj->interpPitch = result2;
    } else {
        // Direct copy mode
        baseObj->interpYaw = baseObj->yawCntrl.currentAngle;
        baseObj->interpPitch = baseObj->pitchCntrl.currentAngle;
        baseObj->interpStartYaw = baseObj->yawCntrl.currentAngle;
        baseObj->interpStartPitch = baseObj->pitchCntrl.currentAngle;
    }
}

// Exact port of resetDefaultAngleStatus (PREVIEW GAMECORE 0x401b9a88), unnamed FUN_401b9a88
// Name invented: not in the binary
// UPGRADED: mods -- resetDefaultAngleStatus is hookable
inline void resetDefaultAngleStatus(int32_t defaultAngle) {
    AOM_MOD_HOOK(resetDefaultAngleStatus, defaultAngle);
    ::gamecore::CameraDefaultAngle* const base =
        ::kernel::ps2mem::ps2ptr<::gamecore::CameraDefaultAngle>(static_cast<std::uint32_t>(defaultAngle));
    base->visibleRayStatus = 1;
    ::gamecore::GAMEUTIL_reset_status_manager(base->visibleStatus, 1);
}

// moved: getBossParamConditional -> see TU restructure pass

// Forward declaration - KERNEL function (returns some object pointer, likely player/target)

// Forward declarations for counter accessor functions
extern "C" {}

// Exact port of deleteTortoiseChargeLws (RETAIL GAMECORE 0x401CBD40)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B30C8 -- character work offsets
// UPGRADED: mods -- deleteTortoiseChargeLws is hookable
inline void deleteTortoiseChargeLws(void* obj) {
    AOM_MOD_HOOK(deleteTortoiseChargeLws, obj);
    void* aiWork = ::gamecore::GetSCRCharaAIWorkPtr(obj);
    uint32_t counter = static_cast<::gamecore::TortoiseWork*>(aiWork)->plsChargeLws;
    ::kernel::isysRequestDeleteObj(counter);
}

#include "../boss/boss_common.h"
// === end transitional wrapper ===
