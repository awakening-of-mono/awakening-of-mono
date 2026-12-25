#pragma once

#include <cstdint>
#include <cstring>

#include "../../kernel/memory/ps2_memory.h"
#include "../motion/anim_obj_def_struct.h"

namespace manager {

// Forward declarations for unported callees
extern "C" int32_t decodeAnimKeyframeQuat(float* out, int32_t type, void* motionData, int32_t frameIdx);
extern "C" void GetMotionFloatFrameNoCaribration(uint8_t* quatBuffer, uint8_t* nodeStruct, int nodeCount, float frame);

// Exact port of animResourceLookupHelper (PREVIEW MANAGER 0x40236388)
// Name invented: not in the binary
// UPGRADED: mods -- animResourceLookupHelper is hookable
// UNRECOVERABLE: the C parameter ORDER.  PS2 EABI draws GPR and FP arguments from
// independent pools, so a0..a3 = (out, desc, floor, ceil) with f12 = frac compiles
// byte-identically wherever the float sits in the signature.  CHOICE: float last.
// Tie-breaker: it matches this file's a0_/a1_/f12_ register-naming convention and the only
// call site (motion/motion_frame_info.h).
inline void animResourceLookupHelper(float* out, const uint8_t* desc, int32_t frameFloor, int32_t frameCeil,
                                     float frac) {
    AOM_MOD_HOOK(animResourceLookupHelper, out, desc, frameFloor, frameCeil, frac);
    if (frac == 0.0f) {  // 40086398/bc c.eq.s
        void* const d = reinterpret_cast<void*>(static_cast<uintptr_t>(
            reinterpret_cast<const ::manager::AnimObjResourceNodeData*>(desc)->rotateKeys));  // 400863c4
        if (d == nullptr)
            return;                                           // 400863c8 (*out untouched)
        decodeAnimKeyframeQuat(out, desc[1], d, frameFloor);  // 400863cc/d0/d4
        return;
    }

    float kfLo[4], kfHi[4];  // sp+0 / sp+16
    if (reinterpret_cast<void*>(
            static_cast<uintptr_t>(reinterpret_cast<const ::manager::AnimObjResourceNodeData*>(desc)->rotateKeys)) !=
        nullptr) {                             // 400863f8/fc
        decodeAnimKeyframeQuat(kfLo, desc[1],  // 40086400
                               ::kernel::ps2mem::ps2ptr<void>(
                                   reinterpret_cast<const ::manager::AnimObjResourceNodeData*>(desc)->rotateKeys),
                               frameFloor);  // 40086408
    }
    if (reinterpret_cast<void*>(
            static_cast<uintptr_t>(reinterpret_cast<const ::manager::AnimObjResourceNodeData*>(desc)->rotateKeys)) !=
        nullptr) {  // 40086414/1c (reloaded)
        decodeAnimKeyframeQuat(kfHi,
                               (*reinterpret_cast<const int32_t*>(desc) >> 8) & 0xFF,  // 40086418/20
                               ::kernel::ps2mem::ps2ptr<void>(
                                   reinterpret_cast<const ::manager::AnimObjResourceNodeData*>(desc)->rotateKeys),
                               frameCeil);  // 40086428
    }

    float lo[4] = {kfLo[0], kfLo[1], kfLo[2], kfLo[3]};  // 40086430/3c lq/sq -> sp+32
    const float dot = kfHi[0] * lo[0] + kfHi[1] * lo[1]  // 40086440..58 vmul + 3x vadd.x
                      + kfHi[2] * lo[2] + kfHi[3] * lo[3];
    // `bgez` on the float's BITS (the binary spills the dot and reloads it as an integer at
    // 40086460/68), so -0.0f negates where `dot < 0.0f` would not.  Not a simplification site.
    int32_t dotBits;
    std::memcpy(&dotBits, &dot, sizeof dotBits);
    if (dotBits < 0) {  // 400864e4 bgez
        lo[0] = -lo[0];
        lo[1] = -lo[1];  // 400864ec..504 vmulbc.x by -1.0
        lo[2] = -lo[2];
        lo[3] = -lo[3];
    }
    const float w = 1.0f - frac;  // 40086518 vsubx.w vf8,vf0,vf7
    for (int32_t i = 0; i < 4; ++i) {
        out[i] = kfHi[i] * frac + lo[i] * w;  // 4008651c/20/24 vmula/vmadd/sqc2
    }
}

// Exact port of getMotionFloatFrame (RETAIL MANAGER 0x4023C468)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402384F8 -- a one-frame motion takes the fraction instead of dividing by zero
// UPGRADED: mods -- getMotionFloatFrame is hookable
//   UNRECOVERABLE: where f12 sits among a0/a1/a2 (independent PS2-EABI pools). CHOICE: GPRs first,
//   frame last. TIE-BREAKER: interpLwsDemoOrientAnim's call site; the int32_t getMotionFloatFrame overload adapts the frame-first form.
//   The wrap-to-loopLen fires only when wrapped == 0 AND frame > 0 (4023c4d8..e8).
inline void getMotionFloatFrame(uint8_t* out, void* resource, uint32_t boneCount, float frame) {
    AOM_MOD_HOOK(getMotionFloatFrame, out, resource, boneCount, frame);
    const int16_t count = reinterpret_cast<const ::manager::AnimObjResource*>(resource)->frameCount;  // 4023c484
    const int32_t whole = static_cast<int32_t>(frame);                                                // 4023c474
    float wrappedTime;
    if (count == 1) {                                     // 4023c48c bne v1,a3(=1)
        wrappedTime = frame - static_cast<float>(whole);  // 4023c494..a0
    } else {
        const int32_t loopLen = count - 1;  // 4023c490 (delay slot)
        const int32_t laps = static_cast<int32_t>(::vu0::ps2_div(frame, static_cast<float>(loopLen)));  // 4023c4b8..c0
        wrappedTime = frame - static_cast<float>(loopLen * laps);                                       // 4023c4c4..d0
    }
    if (wrappedTime == 0.0f && 0.0f < frame)
        wrappedTime = static_cast<float>(static_cast<int32_t>(count) - 1);  // 4023c4ec..fc

    // A tail call: a0/a1/a2 are forwarded untouched (the a3 = 1 it leaves is never read by the callee).
    GetMotionFloatFrameNoCaribration(out, reinterpret_cast<uint8_t*>(resource), static_cast<int>(boneCount),
                                     wrappedTime);  // 4023c504 j
}

}  // namespace manager
