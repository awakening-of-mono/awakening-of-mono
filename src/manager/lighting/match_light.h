#pragma once

#include <cstdint>
#include <cstring>
#include <cmath>
#include "../../kernel/kernel.h"  // iosCalcFColorToBrightness
#include "../../kernel/math/vu0_intrinsics.h"
#include "light_col_man_struct.h"
#include "../animation/object_animation_frame_struct.h"

namespace manager {

inline bool IsFullFixFormat(uint32_t value);  // animation/pqs_anim_frame.h (0x402387D0)

// Exact port of matchLight (PREVIEW MANAGER 0x40274E68)
// Name invented: not in the binary
// UPGRADED: mods -- matchLight is hookable
//   Matches light type and assigns parameters to light class slots.
//   5-way dispatch on type [22..26], returns 1 on success, 0 on out-of-range type.
inline int32_t matchLight(uint8_t* lightClass, int32_t* param1, uint8_t* lightData) {
    AOM_MOD_HOOK(matchLight, lightClass, param1, lightData);
    ::manager::GlobalLightClass* const glc = reinterpret_cast<::manager::GlobalLightClass*>(lightClass);
    const ::manager::ObjectAnimationFrame* const frame =
        reinterpret_cast<const ::manager::ObjectAnimationFrame*>(lightData);
    // 400c4e68-80: prologue, save s0/s1/s2/ra; s0=a0, s2=a1

    int32_t type = param1[0];

    // 400c4e88-94: bounds check type-22 < 5
    int32_t typeOffset = type - 22;
    if (static_cast<uint32_t>(typeOffset) >= 5) {
        // 400c52d0-e8: out of range, return a0=0
        return 0;
    }

    // 400c4e98-ac: jump table dispatch on typeOffset
    // Jump table resolves to different handlers based on type

    // =========================================================================
    // TYPE 25: handler 0x400c5040 -- FIXED slot at glc->ambientColor
    // =========================================================================
    if (type == ::manager::kAnimTrackGlobalLightAmbient) {
        // 400c5044: a2 = a2 + 16
        // 400c5068-80: flag 0x0004, and +0x124 takes the +0x120 counter PLUS ONE (+0x120 itself
        // is not written on this path).
        glc->flags |= kGlobalLightAmbient;
        glc->lightNum = glc->distantLightNum + 1;

        // 400c510c-14: lq 0(a2) -> sq 256(s0)
        std::memcpy(glc->ambientColor, frame->globalLightAmbient.color, 16);

        // 400c5118/20: lwc1 f0,36(a2) -> swc1 f0,300(s0) (the jal's delay slot)
        float coeff = frame->globalLightAmbient.intensity;
        glc->ambientIntensity = coeff;

        // 400c5110/1c: a0 = s0+256, i.e. the quad just stored -- NOT +16 as on the slot path.
        float brightness = ::kernel::iosCalcFColorToBrightness(glc->ambientColor);

        glc->ambientBrightness = brightness;
        // 400c513c-50: coeff<0 -> (-coeff)*brightness, else coeff*brightness.
        glc->ambientBrightnessWeight = (coeff < 0.0f ? -coeff : coeff) * brightness;

        // 400c52a8-cc shared tail
        int32_t srcVal = *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(param1[2]));
        if (!IsFullFixFormat(static_cast<uint32_t>(srcVal))) {
            glc->flags |= kGlobalLightEnvelope;
        }
        return 1;
    }

    // =========================================================================
    // TYPE 26: handler 0x400c4eb0 -- INDEXED slot at lightClass + slotIdx*64
    // =========================================================================
    if (type == ::manager::kAnimTrackGlobalLightDistant) {
        // 400c4eb4: s1 = a2 + 16;  400c4ebc: a0 = 4
        int32_t matched = 4;

        int32_t counter = glc->distantLightNum;

        // 400c4ef8-4f78: counter sub-switch.  Out of [0,2] leaves matched == 4 and the binary
        // then skips BOTH the flag store (400c4f5c) and the counter update.
        uint32_t flags = glc->flags;
        if (counter == 1) {
            matched = 1;
            flags |= kGlobalLightDistant1;
        } else if (counter == 0) {
            matched = 0;
            flags |= kGlobalLightDistant0;
        } else if (counter == 2) {
            matched = 2;
            flags |= kGlobalLightDistant2;
        }

        if (matched != 4) {
            glc->flags = flags;
            glc->distantLightNum = counter + 1;
            glc->lightNum += 1;
        }

        // 400c4f7c-90: slotPtr = lightClass + slotIdx*64
        int32_t slotIdx = frame->globalLightDistant.slotId;
        ::manager::GlobalLightSlot* slotPtr = &glc->slots[slotIdx];

        std::memcpy(slotPtr->quaternion, frame->globalLightDistant.quaternion, 16);  // 400c4f80/94 lq/sq
        slotPtr->intensity = 1.0f;                                                   // 400c4f9c

        // 400c4fa0-d0: colour * intensity
        float intensity = frame->globalLightDistant.intensity;
        slotPtr->color[0] = frame->globalLightDistant.color[0] * intensity;
        slotPtr->color[1] = frame->globalLightDistant.color[1] * intensity;
        slotPtr->color[2] = frame->globalLightDistant.color[2] * intensity;

        // 400c4f98/cc: a0 = slotPtr->color
        float brightness = ::kernel::iosCalcFColorToBrightness(slotPtr->color);

        // 400c4fd4-f0
        float coeff = slotPtr->intensity;
        float scaled = brightness * coeff;
        slotPtr->brightness = brightness;
        if (scaled < 0.0f) {
            scaled = -scaled;
        }
        slotPtr->brightnessWeight = scaled;

        // 400c4ff4-5008
        if (frame->globalLightDistant.slotFlagBit12 != 0) {
            slotPtr->flags |= kGlobalLightSlotFrameFlag;
        }
        // 400c500c-10
        reinterpret_cast<uint8_t&>(slotPtr->slotId) =
            *reinterpret_cast<const uint8_t*>(&frame->globalLightDistant.slotId);

        // 400c5014-3c: bne v0,zero -> lui 0x0001, else lui 0x0002.  The non-zero (low 24 bits
        // ARE zero) arm is the 0x00010000 one.
        int32_t srcVal = *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(param1[2]));
        slotPtr->flags |=
            IsFullFixFormat(static_cast<uint32_t>(srcVal)) ? kGlobalLightSlotFixed : kGlobalLightSlotEnvelope;

        return 1;
    }

    if (type == ::manager::kAnimTrackGlobalLightInRangeBall || type == ::manager::kAnimTrackGlobalLightInRangeBox) {
        // 400c5158-6c: type check and flag setup
        uint32_t flags = glc->flags;

        if (type == ::manager::kAnimTrackGlobalLightInRangeBall) {
            // 400c5178-8c
            flags |= kGlobalLightShaped | kGlobalLightBall;
        } else {
            // 400c5190-a0
            flags |= kGlobalLightShaped | kGlobalLightBox;
        }
        glc->flags = flags;

        float scale = 0.5f;
        const float* srcDir = frame->globalLightInRange.inRange;
        float* dstDir = reinterpret_cast<float*>(&glc->inRange);
        dstDir[0] = srcDir[0] * scale;
        dstDir[1] = srcDir[1] * scale;
        dstDir[2] = srcDir[2] * scale;
        dstDir[3] = srcDir[3] * scale;

        // 400c52ac-cc: call IsFullFixFormat, set flag if not null
        int32_t srcVal = *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(param1[2]));
        if (!IsFullFixFormat(static_cast<uint32_t>(srcVal))) {
            glc->flags |= kGlobalLightEnvelope;
        }

        return 1;
    }

    if (type == ::manager::kAnimTrackGlobalLightOutRange) {
        // 400c51c8-e4: set flag 0x0200
        uint32_t flags = glc->flags;
        flags |= kGlobalLightPlaced;
        glc->flags = flags;

        // 400c51cc: a3 = a2 + 16;  400c51d8: a0 = a2 + 48
        const uint8_t* srcPose = reinterpret_cast<const uint8_t*>(frame->globalLightOutRange.position);

        std::memcpy(glc->position, srcPose, 16);
        std::memcpy(glc->quaternion, frame->globalLightOutRange.quaternion, 16);

        // 400c51fc-208: scale direction by 0.5, store at +0xF0
        float scale = 0.5f;
        const float* srcDir = frame->globalLightOutRange.outRange;
        float* dstDir = reinterpret_cast<float*>(&glc->outRange);
        dstDir[0] = srcDir[0] * scale;
        dstDir[1] = srcDir[1] * scale;
        dstDir[2] = srcDir[2] * scale;
        dstDir[3] = srcDir[3] * scale;

        // 400c520c-4c: VU0 length calculations
        // This section computes vector lengths using VU0 instructions.
        // vmul.xyz vf7, vf7, vf7; vaddbc.x.y; vaddbc.x.z -> dot product
        float f0Val = dstDir[0];
        float minVal = glc->outRange[1];
        if (f0Val < minVal) {
            f0Val = minVal;
        }
        float maxVal = glc->outRange[2];
        if (f0Val < maxVal) {
            f0Val = maxVal;
        }

        // Store clamped value on stack, compute squared lengths
        float temp[4] = {f0Val, f0Val, f0Val, 0.0f};
        float lenSq = temp[0] * temp[0] + temp[1] * temp[1] + temp[2] * temp[2];

        // 400c525c-88: compute difference and second length
        float* e0Ptr = reinterpret_cast<float*>(&glc->inRange);
        float diff[4];
        diff[0] = dstDir[0] - e0Ptr[0];
        diff[1] = dstDir[1] - e0Ptr[1];
        diff[2] = dstDir[2] - e0Ptr[2];
        diff[3] = 0.0f;

        float newTemp[4];
        newTemp[0] = temp[0] - diff[0];
        newTemp[1] = temp[1] - diff[1];
        newTemp[2] = temp[2] - diff[2];
        newTemp[3] = temp[3];

        float lenSq2 = dstDir[0] * dstDir[0] + dstDir[1] * dstDir[1] + dstDir[2] * dstDir[2];

        // 400c5294-a4: sqrt and store
        float sqrtLen = ::vu0::ps2_sqrt(lenSq2);
        glc->rangeLength = sqrtLen;
        glc->rangeSq = lenSq;

        // 400c52a0-4: load extra param from a7+48 and store
        float extraParam = frame->globalLightOutRange.rateScale;
        glc->rateScale = extraParam;

        // 400c52a8-cc: call IsFullFixFormat, set flag if not null
        int32_t srcVal = *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(param1[2]));
        if (!IsFullFixFormat(static_cast<uint32_t>(srcVal))) {
            glc->flags |= kGlobalLightEnvelope;
        }

        return 1;
    }

    // Should not reach here given the bounds check
    return 0;
}

}  // namespace manager
