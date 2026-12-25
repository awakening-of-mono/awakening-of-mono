#pragma once

#include <cstdint>
#include <cmath>
#include "../motion/anim_obj_def_struct.h"
#include "../../kernel/memory/ps2_memory.h"
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls
#include "../../kernel/isys/strhash_resolve.h"  // ::kernel::xff2sym::resolveExternal (GetMotionGazeDirInfo class-test)

// Short-to-float normalization constant, loaded as an immediate at every use site:
//   lui at,0x3800 / ori at,at,0x0100  ->  0x38000100  (e.g. 0x400865d0-0x400865d4).
// Written as a hex float so the bit pattern is exact rather than round-trip-decimal.
constexpr float SHORT_TO_FLOAT_SCALE = 0x1.000200p-15f;  // 0x38000100

// Animation time range record format 0: byte pairs (start, duration)
struct TimeRangeRecordByte {
    uint8_t start;
    uint8_t duration;
};

// Animation time range record format 1: ushort pairs (start, duration)
struct TimeRangeRecordShort {
    uint16_t start;
    uint16_t duration;
};

// Animation time range record format 2: uint pairs (start, duration)
struct TimeRangeRecordInt {
    uint32_t start;
    uint32_t duration;
};

// Animation time range state flags
struct TimeRangeFlags {
    uint8_t in_start;  // +0x00: entered a range at start
    uint8_t in_range;  // +0x01: currently within a range
    uint8_t in_end;    // +0x02: exited a range at end
};

// Exact port of lerpAnimPositionFromKeyframeDesc (PREVIEW MANAGER 0x40236548)
// Name invented: not in the binary
// UPGRADED: mods -- lerpAnimPositionFromKeyframeDesc is hookable
inline void lerpAnimPositionFromKeyframeDesc(float time, float* outVec4, int* keyframeDesc) {
    AOM_MOD_HOOK(lerpAnimPositionFromKeyframeDesc, time, outVec4, keyframeDesc);
    int frameIdx = static_cast<int>(time);
    float frac = time - static_cast<float>(frameIdx);

    if (frac == 0.0f) {
        // Exact keyframe - no interpolation needed
        const uint32_t posWord =
            reinterpret_cast<const ::manager::AnimObjResourceNodeData*>(keyframeDesc)->translateKeys;
        const float* const posData = ::kernel::ps2mem::ps2ptr<const float>(posWord);
        const ::manager::AnimVec3PackedKeys* const packed =
            ::kernel::ps2mem::ps2ptr<const ::manager::AnimVec3PackedKeys>(posWord);
        uint8_t format = reinterpret_cast<const ::manager::AnimObjResourceNodeData*>(keyframeDesc)->translateFormat;

        if (posWord != 0) {
            outVec4[3] = 1.0f;  // w = 1.0 (0x3f800000)

            if (format == 0) {
                // Format 0: static position
                outVec4[0] = posData[0];
                outVec4[1] = posData[1];
                outVec4[2] = posData[2];
            } else if (format == 2) {
                // Format 2: indexed shorts with scale/offset
                const int16_t* shortPtr = ::kernel::ps2mem::ps2ptr<const int16_t>(
                    packed->frames + static_cast<uint32_t>(frameIdx) * 6u);  // lw v1,24(a2); addu v1,v1,v0
                outVec4[0] = static_cast<float>(static_cast<int>(shortPtr[0])) * packed->offsetScale[0][1] *
                                 SHORT_TO_FLOAT_SCALE +
                             packed->offsetScale[0][0];
                outVec4[1] = static_cast<float>(static_cast<int>(shortPtr[1])) * packed->offsetScale[1][1] *
                                 SHORT_TO_FLOAT_SCALE +
                             packed->offsetScale[1][0];
                outVec4[2] = static_cast<float>(static_cast<int>(shortPtr[2])) * packed->offsetScale[2][1] *
                                 SHORT_TO_FLOAT_SCALE +
                             packed->offsetScale[2][0];
            } else {
                // Format 1: indexed float positions
                const float* keyPos = posData + frameIdx * 3;
                outVec4[0] = keyPos[0];
                outVec4[1] = keyPos[1];
                outVec4[2] = keyPos[2];
            }
        }
    } else {
        // Fractional time - interpolate between two keyframes
        const uint32_t posWord =
            reinterpret_cast<const ::manager::AnimObjResourceNodeData*>(keyframeDesc)->translateKeys;
        const float* const posData = ::kernel::ps2mem::ps2ptr<const float>(posWord);
        const ::manager::AnimVec3PackedKeys* const packed =
            ::kernel::ps2mem::ps2ptr<const ::manager::AnimVec3PackedKeys>(posWord);
        uint8_t format = reinterpret_cast<const ::manager::AnimObjResourceNodeData*>(keyframeDesc)->translateFormat;

        float pos0[4];  // Current keyframe position
        float pos1[4];  // Next keyframe position

        // Load current keyframe position (pos0)
        if (posWord != 0) {
            pos0[3] = 1.0f;
            if (format == 0) {
                pos0[0] = posData[0];
                pos0[1] = posData[1];
                pos0[2] = posData[2];
            } else if (format == 2) {
                const int16_t* shortPtr = ::kernel::ps2mem::ps2ptr<const int16_t>(
                    packed->frames + static_cast<uint32_t>(frameIdx) * 6u);  // lw v1,24(a2); addu v1,v1,v0
                pos0[0] = static_cast<float>(static_cast<int>(shortPtr[0])) * packed->offsetScale[0][1] *
                              SHORT_TO_FLOAT_SCALE +
                          packed->offsetScale[0][0];
                pos0[1] = static_cast<float>(static_cast<int>(shortPtr[1])) * packed->offsetScale[1][1] *
                              SHORT_TO_FLOAT_SCALE +
                          packed->offsetScale[1][0];
                pos0[2] = static_cast<float>(static_cast<int>(shortPtr[2])) * packed->offsetScale[2][1] *
                              SHORT_TO_FLOAT_SCALE +
                          packed->offsetScale[2][0];
            } else {
                const float* keyPos = posData + frameIdx * 3;
                pos0[0] = keyPos[0];
                pos0[1] = keyPos[1];
                pos0[2] = keyPos[2];
            }
        }

        // Load next keyframe position (pos1)
        // Format for next frame is in bits 16-23 of keyframeDesc[0]
        uint32_t nextFormat = (static_cast<uint32_t>(keyframeDesc[0]) >> 16) & 0xff;
        int nextFrameIdx = frameIdx + 1;

        if (posWord != 0) {
            pos1[3] = 1.0f;
            if (nextFormat == 0) {
                pos1[0] = posData[0];
                pos1[1] = posData[1];
                pos1[2] = posData[2];
            } else if (nextFormat == 2) {
                const int16_t* shortPtr = ::kernel::ps2mem::ps2ptr<const int16_t>(
                    packed->frames +
                    static_cast<uint32_t>(nextFrameIdx) * 6u);  // lw v1,24(a2) @0x400867b0; addu v1,v1,v0
                pos1[0] = static_cast<float>(static_cast<int>(shortPtr[0])) * packed->offsetScale[0][1] *
                              SHORT_TO_FLOAT_SCALE +
                          packed->offsetScale[0][0];
                pos1[1] = static_cast<float>(static_cast<int>(shortPtr[1])) * packed->offsetScale[1][1] *
                              SHORT_TO_FLOAT_SCALE +
                          packed->offsetScale[1][0];
                pos1[2] = static_cast<float>(static_cast<int>(shortPtr[2])) * packed->offsetScale[2][1] *
                              SHORT_TO_FLOAT_SCALE +
                          packed->offsetScale[2][0];
            } else {
                const float* keyPos = posData + nextFrameIdx * 3;
                pos1[0] = keyPos[0];
                pos1[1] = keyPos[1];
                pos1[2] = keyPos[2];
            }
        }

        float oneMinusT = 1.0f - frac;
        outVec4[0] = pos1[0] * frac + pos0[0] * oneMinusT;
        outVec4[1] = pos1[1] * frac + pos0[1] * oneMinusT;
        outVec4[2] = pos1[2] * frac + pos0[2] * oneMinusT;
        // 4008686c `vmaddbc.xyz.w vf5,vf6,vf8` masks to xyz, so vf5.w survives from the
        // `lqc2 vf5,0(v0)` load (= pos1[3]); the sqc2 at 40086870 stores it verbatim.
        outVec4[3] = pos1[3];
    }

    // Always set w = 1.0 at the end
    outVec4[3] = 1.0f;
}

// Exact port of computeAnimPositionDelta (PREVIEW MANAGER 0x40236888)
// Name invented: not in the binary
// UPGRADED: mods -- computeAnimPositionDelta is hookable
inline void computeAnimPositionDelta(float endTime, float currentTime, float* outVec4, float* refVec4,
                                     int* keyframeDesc, int frameCount) {
    AOM_MOD_HOOK(computeAnimPositionDelta, endTime, currentTime, outVec4, refVec4, keyframeDesc, frameCount);
    // Get position at current time
    float posAtCurrent[4];
    lerpAnimPositionFromKeyframeDesc(currentTime, posAtCurrent, keyframeDesc);

    // 0x4023aa50 c.ole.s f20(f13),f21(f12); bc1fl to the wrap path: no wrap when f13 <= f12.
    if (currentTime <= endTime) {
        // 0x4023aa64 vsub.xyz: w keeps the reference's.
        outVec4[0] = refVec4[0] - posAtCurrent[0];
        outVec4[1] = refVec4[1] - posAtCurrent[1];
        outVec4[2] = refVec4[2] - posAtCurrent[2];
        outVec4[3] = refVec4[3];
        return;
    }

    // Get position at frame 0 (first frame)
    const uint32_t posWord = reinterpret_cast<const ::manager::AnimObjResourceNodeData*>(keyframeDesc)->translateKeys;
    const float* const posData = ::kernel::ps2mem::ps2ptr<const float>(posWord);
    const ::manager::AnimVec3PackedKeys* const packed =
        ::kernel::ps2mem::ps2ptr<const ::manager::AnimVec3PackedKeys>(posWord);
    float posFirst[4];

    if (posWord != 0) {
        posFirst[3] = 1.0f;
        uint8_t format = reinterpret_cast<const ::manager::AnimObjResourceNodeData*>(keyframeDesc)->translateFormat;

        if (format == 0) {
            posFirst[0] = posData[0];
            posFirst[1] = posData[1];
            posFirst[2] = posData[2];
        } else if (format == 2) {
            const int16_t* shortPtr = ::kernel::ps2mem::ps2ptr<const int16_t>(
                packed->frames);  // lw v1,24(a0) @0x40086920; frame 0: lh v0,0(v1)
            posFirst[0] =
                static_cast<float>(static_cast<int>(shortPtr[0])) * packed->offsetScale[0][1] * SHORT_TO_FLOAT_SCALE +
                packed->offsetScale[0][0];
            posFirst[1] =
                static_cast<float>(static_cast<int>(shortPtr[1])) * packed->offsetScale[1][1] * SHORT_TO_FLOAT_SCALE +
                packed->offsetScale[1][0];
            posFirst[2] =
                static_cast<float>(static_cast<int>(shortPtr[2])) * packed->offsetScale[2][1] * SHORT_TO_FLOAT_SCALE +
                packed->offsetScale[2][0];
        } else {
            posFirst[0] = posData[0];
            posFirst[1] = posData[1];
            posFirst[2] = posData[2];
        }
    }

    // Get position at last frame (frameCount - 1)
    int lastFrameIdx = frameCount - 1;
    uint32_t nextFormat = (static_cast<uint32_t>(keyframeDesc[0]) >> 16) & 0xff;
    float posLast[4];

    if (posWord != 0) {
        posLast[3] = 1.0f;

        if (nextFormat == 0) {
            posLast[0] = posData[0];
            posLast[1] = posData[1];
            posLast[2] = posData[2];
        } else if (nextFormat == 2) {
            const int16_t* shortPtr = ::kernel::ps2mem::ps2ptr<const int16_t>(
                packed->frames + static_cast<uint32_t>(lastFrameIdx) * 6u);  // lw v1,24(a0) @0x40086a08; addu v1,v1,v0
            posLast[0] =
                static_cast<float>(static_cast<int>(shortPtr[0])) * packed->offsetScale[0][1] * SHORT_TO_FLOAT_SCALE +
                packed->offsetScale[0][0];
            posLast[1] =
                static_cast<float>(static_cast<int>(shortPtr[1])) * packed->offsetScale[1][1] * SHORT_TO_FLOAT_SCALE +
                packed->offsetScale[1][0];
            posLast[2] =
                static_cast<float>(static_cast<int>(shortPtr[2])) * packed->offsetScale[2][1] * SHORT_TO_FLOAT_SCALE +
                packed->offsetScale[2][0];
        } else {
            const float* keyPos = posData + lastFrameIdx * 3;
            posLast[0] = keyPos[0];
            posLast[1] = keyPos[1];
            posLast[2] = keyPos[2];
        }
    }

    float delta1[4];
    delta1[0] = posLast[0] - posAtCurrent[0];
    delta1[1] = posLast[1] - posAtCurrent[1];
    delta1[2] = posLast[2] - posAtCurrent[2];
    delta1[3] = posLast[3] - posAtCurrent[3];

    float delta2[4];
    delta2[0] = refVec4[0] - posFirst[0];
    delta2[1] = refVec4[1] - posFirst[1];
    delta2[2] = refVec4[2] - posFirst[2];
    delta2[3] = refVec4[3] - posFirst[3];

    outVec4[0] = delta1[0] + delta2[0];
    outVec4[1] = delta1[1] + delta2[1];
    outVec4[2] = delta1[2] + delta2[2];
    outVec4[3] = delta1[3] + delta2[3];
}

// Forward declarations for unknown MANAGER functions

namespace kernel {
inline void iosJumpRecoverPoint(const char* fmt, ...);
}

namespace manager {

std::uint32_t getBlendLastMotion(const std::uint32_t* blendRef);  // 0x40233cf0

extern int DldSysUndefSymbol;  // 0x40032f94
}  // namespace manager
