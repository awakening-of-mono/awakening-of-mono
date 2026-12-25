#pragma once
#include "game_util_decls.h"
#include "../motion/move_ctrl_work_struct.h"

namespace manager {
inline float GAMEUTIL_get_interp_ratio_interp_ratio_cntrl(const uint8_t* ctrl);
}
namespace manager {
inline float GAMEUTIL_get_interp_value(float a, float b, float t);
}
namespace manager {
inline float GAMEUTIL_get_dist_ratio(float val, float near, float far);
}

namespace gamecore {

// Exact port of deleteBirdCtrlWork (RETAIL GAMECORE 0x40204260)
// UPGRADED: mods -- deleteBirdCtrlWork is hookable
//   Empty no-op function. Original assembly is just "jr ra; nop".
//   Bird AI control work cleanup was likely handled elsewhere or never needed.
inline void deleteBirdCtrlWork() {
    AOM_MOD_HOOK(deleteBirdCtrlWork);
    // Empty - original is jr ra; nop
}

// Exact port of deleteFastLegCtrlWork (PREVIEW GAMECORE 0x401E8930):
// UPGRADED: mods -- deleteFastLegCtrlWork is hookable
//   Empty no-op function. Original assembly is just "jr ra; nop".
//   Fast-leg AI control work cleanup was likely handled elsewhere or never needed.
inline void deleteFastLegCtrlWork() {
    AOM_MOD_HOOK(deleteFastLegCtrlWork);
    // Empty - original is jr ra; nop
}

// Exact port of deleteSlowLegCtrlWork (PREVIEW GAMECORE 0x401F0EC8):
// UPGRADED: mods -- deleteSlowLegCtrlWork is hookable
//   Empty no-op function. Original assembly is just "jr ra; nop".
//   Slow-leg AI control work cleanup was likely handled elsewhere or never needed.
inline void deleteSlowLegCtrlWork() {
    AOM_MOD_HOOK(deleteSlowLegCtrlWork);
    // Empty - original is jr ra; nop
}

// Exact port of initAdpcmOrient (PREVIEW GAMECORE 0x4012C968):
// UPGRADED: mods -- initAdpcmOrient is hookable
//   Empty no-op function. Original assembly is just "jr ra; nop".
//   ADPCM orientation initialization was likely handled elsewhere or never needed.
inline void initAdpcmOrient() {
    AOM_MOD_HOOK(initAdpcmOrient);
    // Empty - original is jr ra; nop
}

// Exact port of convert_from_slide_bar_value_to_ratio (PREVIEW GAMECORE 0x40108290).
// UPGRADED: mods -- convert_from_slide_bar_value_to_ratio is hookable
// UNRECOVERABLE: the parameter ORDER.  PS2 EABI draws the one GPR (a0) and the two FP registers
//   (f12, f13) from independent pools, so (int,float,float), (float,int,float) and
//   (float,float,int) compile to byte-identical code, and this function has no call site in the
//   tree to break the tie.  CHOICE: slide-bar value first, matching the name.
inline float convert_from_slide_bar_value_to_ratio(int32_t value, float lowEnd, float highEnd) {
    AOM_MOD_HOOK(convert_from_slide_bar_value_to_ratio, value, lowEnd, highEnd);
    if (value == 8) {
        return 1.0f;
    }

    if (value < 8) {
        float ratio = ::manager::GAMEUTIL_get_dist_ratio(static_cast<float>(value), 0.0f, 8.0f);
        return ::manager::GAMEUTIL_get_interp_value(1.0f, lowEnd, ratio);
    }

    float ratio = ::manager::GAMEUTIL_get_dist_ratio(static_cast<float>(value), 8.0f, 15.0f);
    return ::manager::GAMEUTIL_get_interp_value(highEnd, 1.0f, ratio);
}

// Exact port of GAMEUTIL_get_game_camera_free_mode_angle_vel_ratio_float (PREVIEW GAMECORE 0x40108518)
// UPGRADED: mods -- GAMEUTIL_get_game_camera_free_mode_angle_vel_ratio_float is hookable
inline float GAMEUTIL_get_game_camera_free_mode_angle_vel_ratio_float() {
    AOM_MOD_HOOK(GAMEUTIL_get_game_camera_free_mode_angle_vel_ratio_float);
    int32_t value = freeCameraAngleVelRatio();

    if (value == 8) {
        return 1.0f;
    }

    if (value < 8) {
        // Map value from [0, 8] range
        float r = ::manager::GAMEUTIL_get_dist_ratio(static_cast<float>(value), 0.0f, 8.0f);
        return ::manager::GAMEUTIL_get_interp_value(1.0f, 0.5f, r);
    }
    // Map value from [8, 15] range
    float r = ::manager::GAMEUTIL_get_dist_ratio(static_cast<float>(value), 8.0f, 15.0f);
    return ::manager::GAMEUTIL_get_interp_value(2.0f, 1.0f, r);
}

// Exact port of GAMEUTIL_get_cur_interp_ratio_expression (PREVIEW GAMECORE 0x4014C7C0) -- the WHOLE function is
// UPGRADED: mods -- GAMEUTIL_get_cur_interp_ratio_expression is hookable
inline float GAMEUTIL_get_cur_interp_ratio_expression(void* base) {
    AOM_MOD_HOOK(GAMEUTIL_get_cur_interp_ratio_expression, base);
    // 4014C7C4 `addiu a0,a0,20`, then the tail call at 4014C7D0 returns its f0 unchanged.
    return ::manager::GAMEUTIL_get_interp_ratio_interp_ratio_cntrl(reinterpret_cast<const uint8_t*>(base) + 20);
}

// Exact port of setAllowMaxSpeedFastLegCtrlWork (PREVIEW GAMECORE 0x401E8948):
// UPGRADED: mods -- setAllowMaxSpeedFastLegCtrlWork is hookable
inline void setAllowMaxSpeedFastLegCtrlWork(int legCtrlWork, float newSpeed) {
    AOM_MOD_HOOK(setAllowMaxSpeedFastLegCtrlWork, legCtrlWork, newSpeed);
    FastLegCtrlWork* const work = ::kernel::ps2mem::ps2ptr<FastLegCtrlWork>(static_cast<std::uint32_t>(legCtrlWork));
    if (work->minAllowMaxSpeed < newSpeed) {
        work->allowMaxSpeed = newSpeed;
    }
}

// Exact port of setAttainMotScaleSlowLegCtrlWork (PREVIEW GAMECORE 0x401F0EB8):
// UPGRADED: mods -- setAttainMotScaleSlowLegCtrlWork is hookable
// Sets motion scale at offset 0x40 (64) in slow leg control work structure.
inline void setAttainMotScaleSlowLegCtrlWork(int legCtrlWork, float motScale) {
    AOM_MOD_HOOK(setAttainMotScaleSlowLegCtrlWork, legCtrlWork, motScale);
    ::gamecore::SlowLegCtrlWork* const work =
        ::kernel::ps2mem::ps2ptr<::gamecore::SlowLegCtrlWork>(static_cast<std::uint32_t>(legCtrlWork));
    work->attainMotScale = motScale;
}
}  // namespace gamecore
