#pragma once

#include "game_util_decls.h"
#include "look_at_vs_offset_struct.h"

namespace gamecore {
void GAMEUTIL_reset_look_at_vs_offset(float* param);

// Exact port of GAMEUTIL_constructor_look_at_vs_offset (RETAIL GAMECORE 0x40109F58)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40109498 -- 10 and 40 degrees are 0x3E32B8C2 / 0x3F32B8C2 (1 ulp up)
// UPGRADED: mods -- GAMEUTIL_constructor_look_at_vs_offset is hookable
inline void GAMEUTIL_constructor_look_at_vs_offset(void* lookAtVsOffset) {
    AOM_MOD_HOOK(GAMEUTIL_constructor_look_at_vs_offset, lookAtVsOffset);
    LookAtVsOffset* const work = reinterpret_cast<LookAtVsOffset*>(lookAtVsOffset);
    work->needDirRatioFlag = 0;
    ::manager::GAMEUTIL_constructor_interp_ratio_cntrl(reinterpret_cast<uint8_t*>(&work->ratioCntrl));
    ::manager::GAMEUTIL_set_act_max_zero_clip_flag_interp_ratio_cntrl(reinterpret_cast<int32_t*>(&work->ratioCntrl), 1);
    work->nearAngle = 0x1.657184p-3f;   // 0x3E32B8C2
    work->angleRange = 0x1.657184p-1f;  // 0x3F32B8C2 (40 deg)
    work->nearValue = 0x1.999998p-1f;   // 0x3F4CCCCC
    work->farValue = 0x1.733332p+0f;    // 0x3FB99999
    work->enableSideChangeAngle = 0.6108652f;
    work->sideChangeKeepAngle = 0x1.657184p-3f;
    work->angle = 0.0f;
    GAMEUTIL_reset_look_at_vs_offset(reinterpret_cast<float*>(lookAtVsOffset));
}

}  // namespace gamecore
