#pragma once

#include <cstdint>

#include "../../kernel/math/vu0_intrinsics.h"
#include "anim_obj_def_struct.h"

// Exact port of GetMotionFrameDirectResource (PREVIEW MANAGER 0x40237440)
// UPGRADED: mods -- GetMotionFrameDirectResource is hookable
extern "C" inline int GetMotionFrameDirectResource(uint8_t* curFrameP, uint8_t* workFrameP, uint8_t* resPtr,
                                                   float scaledTime, float speed) {
    AOM_MOD_HOOK(GetMotionFrameDirectResource, curFrameP, workFrameP, resPtr, scaledTime, speed);
    using ::vu0::ps2_fadd;
    using ::vu0::ps2_fsub;
    float advance = ::vu0::ps2_fmul(speed, scaledTime);  // mul.s f12,f13,f12

    float* curFrame = reinterpret_cast<float*>(curFrameP);
    float* workFrame = reinterpret_cast<float*>(workFrameP);

    int32_t frameCount = reinterpret_cast<const ::manager::AnimObjResource*>(resPtr)->frameCount;  // lh v0,4(a2)
    int32_t maxIdx = frameCount - 1;                                                               // addiu v0,v0,-1
    float maxF = static_cast<float>(maxIdx);                                                       // cvt.s.w f2

    float cur = ps2_fadd(*curFrame, advance);  // f1 = *curFrame + advance
    *curFrame = cur;                           // swc1 f1,0(a0)

    *workFrame = ps2_fadd(*workFrame, advance);  // *workFrame += advance

    cur = *curFrame;  // reload (== cur)

    // v1 = (maxF <= cur) ? 1 : 0 ; if v1==0, return ret(=0).
    if (!(maxF <= cur)) {
        return 0;  // 0x484 beq v1,zero
    }

    // maxF <= cur reached. Branch on (frameCount-1) sign/zero.
    if (maxIdx == 0) {                               // 0x48c beql v0,zero
        *reinterpret_cast<int32_t*>(curFrameP) = 0;  // sw zero,0(a0)
        return 1;                                    // 0x4d8 ret=1
    }
    if (maxIdx < 0) {                                // 0x494 bgezl FALSE branch
        *reinterpret_cast<int32_t*>(curFrameP) = 0;  // 0x4a0 sw zero,0(a0)
        return 1;                                    // 0x49c -> 0x4d8 ret=1
    }

    // maxIdx > 0 : bgezl taken, f1 = cur.  Wrap test.
    float wrapped = cur;      // 0x498 mov.s f1,f0
    if (!(maxF < wrapped)) {  // 0x4a8 c.olt.s / 0x4ac bc1f
        return 1;             // 0x4b0 delay ret=1, then return
    }

    // Wrap loop: repeated subtraction of maxF.
    float nextWrapped = ps2_fsub(wrapped, maxF);  // 0x4b8 sub.s f0,f1,f2
    while (maxF < nextWrapped) {                  // 0x4bc c.olt.s / 0x4cc bc1t [BL]
        wrapped = nextWrapped;                    // 0x4d0 delay mov.s f1,f0
        nextWrapped = ps2_fsub(wrapped, maxF);    // 0x4b8 sub.s f0,f1,f2
    }
    *curFrame = nextWrapped;  // 0x4d4 swc1 f0,0(a0)
    return 1;                 // 0x4d8 ret=1
}

namespace {
typedef int (*aom_gmfdr_fn)(uint8_t*, uint8_t*, uint8_t*, float, float);
static aom_gmfdr_fn volatile s_force_emit_get_motion_frame_direct_resource = &::GetMotionFrameDirectResource;
}
