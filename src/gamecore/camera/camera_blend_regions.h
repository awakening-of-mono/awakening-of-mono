#pragma once

#include "game_camera_struct.h"
#include <cstdint>
#include <cstring>                           // for memcpy
#include "../../kernel/memory/ps2_memory.h"  // ::kernel::ps2mem::ps2ptr
#include "cameraman_struct.h"
#include "../../manager/geometry/layout_class_struct.h"

// Forward declaration of DldSysUndefSymbol sentinel (defined in link_globals.cpp)
namespace gamecore {
extern int DldSysUndefSymbol;
int32_t GAMEUTIL_get_boss_obj();
}
namespace manager {
::manager::LayoutClass* GetLayoutClass(uint8_t* obj);
}

namespace gamecore {
namespace camera {

// Exact port of weightedBlendSetup (PREVIEW GAMECORE 0x401D5560)
// (30 instructions):
// Name invented: not in the binary
// UPGRADED: mods -- weightedBlendSetup is hookable
// UNRECOVERABLE: PS2 EABI draws GPR (a0-a3,t0-t3) and FP (f12-f19) from independent pools.
// The order of int vs float args is undecidable from the binary. Choice: group ints first,
// then floats, matching the caller's delay-slot pattern where t2 is set after f12 load.
//
// POINTER WIDTH FIX: Changed uint32_t to uintptr_t to avoid truncation on 64-bit host.
// =============================================================================
inline void weightedBlendSetup(int index,            // t0
                               uintptr_t basePtr,    // t1 - FIXED: was uint32_t
                               uintptr_t* ptrArray,  // t2 - FIXED: was uint32_t*
                               float* outWeight,     // a0
                               uintptr_t* outBaseA,  // a1 - FIXED: was uint32_t*
                               float* outWeightB,    // a2
                               uintptr_t* outBaseB,  // a3 - FIXED: was uint32_t*
                               float weight          // f12
) {
    AOM_MOD_HOOK(weightedBlendSetup, index, basePtr, ptrArray, outWeight, outBaseA, outWeightB, outBaseB, weight);
    // v0 = t0 << 2 = index * 4
    // v0 = v0 + t2 = &ptrArray[index]
    // v1 = v0 + 4 = &ptrArray[index + 1]
    uintptr_t* arraySlot = ptrArray + index;
    uintptr_t* nextSlot = arraySlot + 1;

    if (index == 0) {
        // t0 == 0 branch (taken at 0x401d5568)
        // lw v0, 0(t2) -> v0 = ptrArray[0]
        float* srcA = reinterpret_cast<float*>(ptrArray[0]);
        // lwc1 f0, 0(v0) -> f0 = *srcA
        // mul.s f0, f0, f12 -> f0 *= weight
        // swc1 f0, 0(a0) -> *outWeight = f0
        *outWeight = srcA[0] * weight;

        // lw v0, 0(t2) -> v0 = ptrArray[0]
        // addiu v0, v0, 8 -> v0 += 8
        // sw v0, 0(a1) -> *outBaseA = v0
        *outBaseA = ptrArray[0] + 8;

        // lw v1, 4(t2) -> v1 = ptrArray[1]
        float* srcB = reinterpret_cast<float*>(ptrArray[1]);
        // lwc1 f0, 0(v1) -> f0 = *srcB
        // mul.s f0, f0, f12 -> f0 *= weight
        // swc1 f0, 0(a2) -> *outWeightB = f0
        *outWeightB = srcB[0] * weight;

        // lw v0, 4(t2) -> v0 = ptrArray[1] (in delay slot, then falls through)
        // addiu v0, v0, 8
        // sw v0, 0(a3)
        *outBaseB = ptrArray[1] + 8;
    } else {
        *outWeight = 1.0f;

        // sw t1, 0(a1) -> *outBaseA = basePtr
        *outBaseA = basePtr;

        // lw v0, 0(v1) -> v0 = ptrArray[index + 1]
        float* srcNext = reinterpret_cast<float*>(*nextSlot);
        // lwc1 f0, 0(v0) -> f0 = *srcNext
        // mul.s f0, f0, f12 -> f0 *= weight
        // swc1 f0, 0(a2) -> *outWeightB = f0
        *outWeightB = srcNext[0] * weight;

        // lw v0, 0(v1) -> v0 = ptrArray[index + 1]
        // addiu v0, v0, 8
        // sw v0, 0(a3)
        *outBaseB = *nextSlot + 8;
    }
}

// Exact port of angleWrapInterpolation (RETAIL GAMECORE 0x401F3150)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401D50F0 -- the two angles sit at +0xC8/+0xCC of the retail mode-common record
// UPGRADED: mods -- angleWrapInterpolation is hookable
inline void angleWrapInterpolation(uint8_t* outStruct,   // a0
                                   uint8_t* srcStructA,  // a1
                                   uint8_t* srcStructB,  // a2
                                   float weightA,        // f12
                                   float weightB         // f13
) {
    AOM_MOD_HOOK(angleWrapInterpolation, outStruct, srcStructA, srcStructB, weightA, weightB);
    ::gamecore::SCameraModeCommonParam* const outP = reinterpret_cast<::gamecore::SCameraModeCommonParam*>(outStruct);
    const ::gamecore::SCameraModeCommonParam* const srcAP =
        reinterpret_cast<const ::gamecore::SCameraModeCommonParam*>(srcStructA);
    const ::gamecore::SCameraModeCommonParam* const srcBP =
        reinterpret_cast<const ::gamecore::SCameraModeCommonParam*>(srcStructB);
    // Read angles from offset 0xC8 (212)
    // lwc1 f5, 200(a2) -> f5 = srcStructB[0xC8]
    // lwc1 f3, 200(a1) -> f3 = srcStructA[0xC8]
    float angleB = srcBP->yawOffset;  // f5
    float angleA = srcAP->yawOffset;  // f3

    // mov.s f1, f5 -> f1 = angleB
    // mtc1 zero, f0 -> f0 = 0.0f
    // mov.s f4, f3 -> f4 = angleA
    float wrappedB = angleB;
    float wrappedA = angleA;

    // sub.s f2, f1, f4 -> f2 = angleB - angleA
    float diff = wrappedB - wrappedA;

    float result;

    // The first angle; a direct interpolation returns to do_second_angle.
    [&]() {
        // c.olt.s f2, f0 -> compare: diff < 0?
        // bc1f 0x401d5130 -> if diff >= 0, goto positive_diff_check
        if (diff < 0.0f) {
            if (-180.0f <= diff) {
                // Direct interpolation: -180 <= diff < 0
                wrappedB = weightA * angleA;  // delay slot of bc1tl
                // At 0x401d5148:
                // mul.s f0, f13, f5 -> f0 = weightB * angleB
                // add.s f1, f1, f0 -> f1 = weightA*angleA + weightB*angleB (delay slot of beq)
                result = wrappedB + weightB * angleB;
                outP->yawOffset = result;
                return;
            }
            // diff < -180: fall through to wrap_handling (beq at 0x401d5128)
        } else {
            if (diff <= 180.0f) {
                // Direct interpolation: 0 <= diff <= 180
                // At 0x401d5144:
                // mul.s f1, f12, f3 -> f1 = weightA * angleA
                wrappedB = weightA * angleA;
                // At 0x401d5148:
                // mul.s f0, f13, f5 -> f0 = weightB * angleB
                // add.s f1, f1, f0 -> f1 = weightA*angleA + weightB*angleB (delay slot)
                result = wrappedB + weightB * angleB;
                outP->yawOffset = result;
                return;
            }
            // diff > 180: fall through to wrap_handling
        }

        if (angleA < 0.0f) {
            // angleA < 0: add 360 to normalize
            // lui at, 0x43b4 -> 360.0f
            // add.s f4, f3, f0 -> f4 = angleA + 360.0f (delay slot of beq)
            wrappedA = angleA + 360.0f;
            // beq at 0x401d5170 -> goto 0x401d5190
            // At 0x401d5190:
            // mul.s f0, f12, f4 -> f0 = weightA * f4
            float weightedA = weightA * wrappedA;
            // At 0x401d5194:
            // mul.s f1, f13, f1 -> f1 = weightB * f1 (f1 is still angleB)
            // add.s f1, f0, f1 -> f1 = weightA*f4 + weightB*angleB
            result = weightedA + weightB * wrappedB;
        } else {
            if (angleB >= 0.0f) {
                // Both angles non-negative
                // delay slot executes: f0 = weightA * f4
                float weightedA = weightA * wrappedA;
                // At 0x401d5194:
                // mul.s f1, f13, f1 -> f1 = weightB * f1 (f1 is still angleB)
                // add.s f1, f0, f1 -> f1 = weightA*f4 + weightB*angleB
                result = weightedA + weightB * wrappedB;
            } else {
                wrappedB = angleB + 360.0f;
                // At 0x401d5190:
                // mul.s f0, f12, f4 -> f0 = weightA * f4
                float weightedA = weightA * wrappedA;
                // At 0x401d5194:
                // mul.s f1, f13, f1 -> f1 = weightB * f1
                // add.s f1, f0, f1 -> f1 = weightA*f4 + weightB*f1
                result = weightedA + weightB * wrappedB;
            }
        }

        if (result > 180.0f) {
            result = result - 360.0f;
            // At 0x401d51bc:
            // swc1 f1, 200(a0)
        }
        outP->yawOffset = result;
    }();

    // do_second_angle
    float angle2A = srcAP->pitchOffset;
    float angle2B = srcBP->pitchOffset;

    // mul.s f1, f12, f1 -> f1 = weightA * angle2A
    // mul.s f0, f13, f0 -> f0 = weightB * angle2B
    // add.s f1, f1, f0 -> f1 = weightA*angle2A + weightB*angle2B
    float result2 = weightA * angle2A + weightB * angle2B;

    // jr ra
    // swc1 f1, 204(a0) -> store at offset 0xCC (delay slot)
    outP->pitchOffset = result2;
}

// Exact port of initBlendStructFromSource (RETAIL GAMECORE 0x401EE750)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401D07B0 -- retail work block: records at +0x4C/+0x1E0/+0x2AC/+0x330/+0x400/+0x4E4/+0x5C8, mode-common 0x194 and rec_1E0 0xCC bytes
// UPGRADED: mods -- initBlendStructFromSource is hookable
// No null test on any decoded source: the binary copies from page 0 when a tag resolves to nothing.
inline void initBlendStructFromSource(uint8_t* dest, const uint8_t* source) {
    AOM_MOD_HOOK(initBlendStructFromSource, dest, source);
    using ::kernel::ps2mem::ps2ptr;
    ::gamecore::GameCameraParam* const destObj = reinterpret_cast<::gamecore::GameCameraParam*>(dest);
    const uint32_t undef = static_cast<uint32_t>(::gamecore::DldSysUndefSymbol);
    // source is a PS2 address and may be 0 (an unresolved camera-mode import): page-0 reads.
    const uint32_t a3addr = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(source));
    const ::gamecore::SCameraModeManagerParam* const modeManager =
        ps2ptr<const ::gamecore::SCameraModeManagerParam>(a3addr);

    destObj->baseModeManager = static_cast<int32_t>(a3addr);
    std::memcpy(&destObj->modeManager04, modeManager, sizeof(destObj->modeManager04));

    auto copyRecord = [&](uint32_t ref, void* destPtr, std::size_t size) {
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        const uint32_t data = (base != 0 && base != undef)
                                  ? ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                                        tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize
                                  : 0u;
        std::memcpy(destPtr, ps2ptr<const uint8_t>(data), size);
    };
    copyRecord(modeManager->recordRefs[1], &destObj->commonParam, sizeof(destObj->commonParam));
    copyRecord(modeManager->recordRefs[3], destObj->rec1E0, sizeof(destObj->rec1E0));
    copyRecord(modeManager->recordRefs[5], &destObj->rec2AC, sizeof(destObj->rec2AC));
    copyRecord(modeManager->recordRefs[7], &destObj->rec330, sizeof(destObj->rec330));
    copyRecord(modeManager->recordRefs[9], &destObj->rec400, sizeof(destObj->rec400));
    copyRecord(modeManager->recordRefs[11], &destObj->rec4E4, sizeof(destObj->rec4E4));
    copyRecord(modeManager->recordRefs[13], &destObj->rec5C8, sizeof(destObj->rec5C8));
}

// Exact port of copyCameraBlendStruct (RETAIL GAMECORE 0x401EE120)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401D0188 -- the retail work block is 0x654 bytes (0x670 in preview)
// UPGRADED: mods -- copyCameraBlendStruct is hookable
inline void copyCameraBlendStruct(uint8_t* dest, const uint8_t* source) {
    AOM_MOD_HOOK(copyCameraBlendStruct, dest, source);
    // The binary copies it field group by field group with unaligned-safe loops; memcpy is the same bytes.
    std::memcpy(dest, source, sizeof(::gamecore::GameCameraParam));
}

// Exact port of blendFreeCameraParam (PREVIEW GAMECORE 0x401D4550)
// Name invented: not in the binary
// UPGRADED: mods -- blendFreeCameraParam is hookable
// UNRECOVERABLE: PS2 EABI draws GPR (a0-a3) and FP (f12-f19) from independent pools.
// The order of int vs float args is undecidable from the binary. Choice: three GPRs first
// then two floats, matching the parent copyRegionsDispatch signature (dest, srcA, srcB,
// mode, weightA, weightB). The floats are in f12/f13 as in angleWrapInterpolation.
// =============================================================================
inline void blendFreeCameraParam(::gamecore::SCameraFreeModeParam* dest,        // a0
                                 const ::gamecore::SCameraFreeModeParam* srcA,  // a1
                                 const ::gamecore::SCameraFreeModeParam* srcB,  // a2
                                 float weightA,                                 // f12
                                 float weightB                                  // f13
) {
    AOM_MOD_HOOK(blendFreeCameraParam, dest, srcA, srcB, weightA, weightB);
    // f3 = 0.0f for sentinel comparison later
    // mtc1 zero,f3 at 0x401d4560

    // Blend 33 floats at offsets 4-132 (0x04-0x84)
    // Pattern: lwc1 from srcA, lwc1 from srcB, mul by weights, add, store

    // Offset 4
    float valA = srcA->modeLocalParam0;
    float valB = srcB->modeLocalParam0;
    dest->modeLocalParam0 = weightA * valA + weightB * valB;

    // Offset 8
    valA = srcA->modeRatioStart;
    valB = srcB->modeRatioStart;
    dest->modeRatioStart = weightA * valA + weightB * valB;

    // Offset 12
    valA = srcA->modeRatioTime;
    valB = srcB->modeRatioTime;
    dest->modeRatioTime = weightA * valA + weightB * valB;

    // Offset 16
    valA = srcA->inputBorderYaw;
    valB = srcB->inputBorderYaw;
    dest->inputBorderYaw = weightA * valA + weightB * valB;

    // Offset 20
    valA = srcA->inputBorderPitch;
    valB = srcB->inputBorderPitch;
    dest->inputBorderPitch = weightA * valA + weightB * valB;

    // Offset 24
    valA = srcA->offsetYawMaxDeg;
    valB = srcB->offsetYawMaxDeg;
    dest->offsetYawMaxDeg = weightA * valA + weightB * valB;

    // Offset 28
    valA = srcA->offsetYawMinDeg;
    valB = srcB->offsetYawMinDeg;
    dest->offsetYawMinDeg = weightA * valA + weightB * valB;

    // Offset 32
    valA = srcA->offsetYawMoveInitVelocityDeg;
    valB = srcB->offsetYawMoveInitVelocityDeg;
    dest->offsetYawMoveInitVelocityDeg = weightA * valA + weightB * valB;

    // Offset 36
    valA = srcA->offsetYawMoveAccelDeg;
    valB = srcB->offsetYawMoveAccelDeg;
    dest->offsetYawMoveAccelDeg = weightA * valA + weightB * valB;

    // Offset 40
    valA = srcA->offsetYawMoveSlowDownAngleDeg;
    valB = srcB->offsetYawMoveSlowDownAngleDeg;
    dest->offsetYawMoveSlowDownAngleDeg = weightA * valA + weightB * valB;

    // Offset 44
    valA = srcA->offsetYawMoveSlowDownPower;
    valB = srcB->offsetYawMoveSlowDownPower;
    dest->offsetYawMoveSlowDownPower = weightA * valA + weightB * valB;

    // Offset 48
    valA = srcA->offsetYawMoveMaxVelocityDeg;
    valB = srcB->offsetYawMoveMaxVelocityDeg;
    dest->offsetYawMoveMaxVelocityDeg = weightA * valA + weightB * valB;

    // Offset 52
    valA = srcA->offsetYawMoveSlowMaxVelocityDeg;
    valB = srcB->offsetYawMoveSlowMaxVelocityDeg;
    dest->offsetYawMoveSlowMaxVelocityDeg = weightA * valA + weightB * valB;

    // Offset 56
    valA = srcA->offsetPitchMaxDeg;
    valB = srcB->offsetPitchMaxDeg;
    dest->offsetPitchMaxDeg = weightA * valA + weightB * valB;

    // Offset 60
    valA = srcA->offsetPitchMinDeg;
    valB = srcB->offsetPitchMinDeg;
    dest->offsetPitchMinDeg = weightA * valA + weightB * valB;

    // Offset 64
    valA = srcA->offsetPitchMoveInitVelocityDeg;
    valB = srcB->offsetPitchMoveInitVelocityDeg;
    dest->offsetPitchMoveInitVelocityDeg = weightA * valA + weightB * valB;

    // Offset 68
    valA = srcA->offsetPitchMoveAccelDeg;
    valB = srcB->offsetPitchMoveAccelDeg;
    dest->offsetPitchMoveAccelDeg = weightA * valA + weightB * valB;

    // Offset 72
    valA = srcA->offsetPitchMoveSlowDownAngleDeg;
    valB = srcB->offsetPitchMoveSlowDownAngleDeg;
    dest->offsetPitchMoveSlowDownAngleDeg = weightA * valA + weightB * valB;

    // Offset 76
    valA = srcA->offsetPitchMoveSlowDownPower;
    valB = srcB->offsetPitchMoveSlowDownPower;
    dest->offsetPitchMoveSlowDownPower = weightA * valA + weightB * valB;

    // Offset 80
    valA = srcA->offsetPitchMoveMaxVelocityDeg;
    valB = srcB->offsetPitchMoveMaxVelocityDeg;
    dest->offsetPitchMoveMaxVelocityDeg = weightA * valA + weightB * valB;

    // Offset 84
    valA = srcA->offsetPitchMoveSlowMaxVelocityDeg;
    valB = srcB->offsetPitchMoveSlowMaxVelocityDeg;
    dest->offsetPitchMoveSlowMaxVelocityDeg = weightA * valA + weightB * valB;

    // Offset 88
    valA = srcA->baseYawWeight0Deg;
    valB = srcB->baseYawWeight0Deg;
    dest->baseYawWeight0Deg = weightA * valA + weightB * valB;

    // Offset 92
    valA = srcA->baseYawWeight1Deg;
    valB = srcB->baseYawWeight1Deg;
    dest->baseYawWeight1Deg = weightA * valA + weightB * valB;

    // Offset 96
    valA = srcA->baseYawWeight2Deg;
    valB = srcB->baseYawWeight2Deg;
    dest->baseYawWeight2Deg = weightA * valA + weightB * valB;

    // Offset 100
    valA = srcA->baseYawWeight3Deg;
    valB = srcB->baseYawWeight3Deg;
    dest->baseYawWeight3Deg = weightA * valA + weightB * valB;

    // Offset 104
    valA = srcA->basePitchWeight0Deg;
    valB = srcB->basePitchWeight0Deg;
    dest->basePitchWeight0Deg = weightA * valA + weightB * valB;

    // Offset 108
    valA = srcA->basePitchWeight1Deg;
    valB = srcB->basePitchWeight1Deg;
    dest->basePitchWeight1Deg = weightA * valA + weightB * valB;

    // Offset 112
    valA = srcA->basePitchWeight2Deg;
    valB = srcB->basePitchWeight2Deg;
    dest->basePitchWeight2Deg = weightA * valA + weightB * valB;

    // Offset 116
    valA = srcA->basePitchWeight3Deg;
    valB = srcB->basePitchWeight3Deg;
    dest->basePitchWeight3Deg = weightA * valA + weightB * valB;

    // Offset 120
    valA = srcA->basePitchLimitRangeDeg;
    valB = srcB->basePitchLimitRangeDeg;
    dest->basePitchLimitRangeDeg = weightA * valA + weightB * valB;

    // Offset 124
    valA = srcA->basePitchLimitExp;
    valB = srcB->basePitchLimitExp;
    dest->basePitchLimitExp = weightA * valA + weightB * valB;

    // Offset 128
    valA = srcA->maxPitchDeg;
    valB = srcB->maxPitchDeg;
    dest->maxPitchDeg = weightA * valA + weightB * valB;

    // Offset 132
    valA = srcA->minPitchDeg;
    valB = srcB->minPitchDeg;
    dest->minPitchDeg = weightA * valA + weightB * valB;

    float srcAVal = srcA->warpDistThresh;
    if (!(srcAVal > 0.0f)) {
        return;  // srcA[136] <= 0, skip blending this field
    }

    // At 0x401d487c: lwc1 f1,136(a2) -> f1 = srcB[136]
    // At 0x401d4880: c.olt.s f3,f1 -> compare 0.0 < f1
    // At 0x401d4884: bc1f 0x401d48b4 -> if f1 <= 0, skip
    float srcBVal = srcB->warpDistThresh;
    if (!(srcBVal > 0.0f)) {
        return;  // srcB[136] <= 0, skip blending this field
    }

    constexpr float kSentinel = 0x1.0624dc0000000p-10;  // 0x3a83126e = ~0.001f
    if (srcBVal == kSentinel) {
        return;  // srcB[136] is sentinel value, skip
    }

    dest->warpDistThresh = weightA * srcAVal + weightB * srcBVal;
}

// Exact port of blendLookAroundCameraParam (RETAIL GAMECORE 0x401F0C60)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401D2DB0 -- retail record layout; the srcB/mode-common choice also tests the game camera's mode and the boss (t0 = game camera)
// UPGRADED: mods -- blendLookAroundCameraParam is hookable
// UNRECOVERABLE: PS2 EABI draws GPR and FP arguments from independent pools, so where the two
// floats sit among the five pointers is not in the binary. Choice: pointers first, as the siblings.
inline void blendLookAroundCameraParam(::gamecore::SCameraLookAroundModeParam* dest,
                                       const ::gamecore::SCameraLookAroundModeParam* srcA,
                                       const ::gamecore::SCameraLookAroundModeParam* srcB, uint8_t* altSrc,
                                       uint8_t* gameCam, float weightA, float weightB) {
    AOM_MOD_HOOK(blendLookAroundCameraParam, dest, srcA, srcB, altSrc, gameCam, weightA, weightB);
    const ::gamecore::SCameraModeCommonParam* const altP =
        reinterpret_cast<const ::gamecore::SCameraModeCommonParam*>(altSrc);

    dest->modeLocalParam0 = weightA * srcA->modeLocalParam0 + weightB * srcB->modeLocalParam0;
    dest->modeRatioStart = weightA * srcA->modeRatioStart + weightB * srcB->modeRatioStart;
    dest->modeRatioTime = weightA * srcA->modeRatioTime + weightB * srcB->modeRatioTime;
    if (0.0f < srcA->springKA && 0.0f < srcB->springKA) {
        dest->springKA = weightA * srcA->springKA + weightB * srcB->springKA;
    }
    if (0.0f < srcA->springKB && 0.0f < srcB->springKB) {
        dest->springKB = weightA * srcA->springKB + weightB * srcB->springKB;
    }
    if (0.0f < srcA->springMaxSpeedADeg && 0.0f < srcB->springMaxSpeedADeg) {
        dest->springMaxSpeedADeg = weightA * srcA->springMaxSpeedADeg + weightB * srcB->springMaxSpeedADeg;
    }
    dest->regionHoldTime = weightA * srcA->regionHoldTime + weightB * srcB->regionHoldTime;
    dest->yawOuterWidthDeg = weightA * srcA->yawOuterWidthDeg + weightB * srcB->yawOuterWidthDeg;
    dest->yawInnerWidthDeg = weightA * srcA->yawInnerWidthDeg + weightB * srcB->yawInnerWidthDeg;
    dest->yawRegionWidthDeg = weightA * srcA->yawRegionWidthDeg + weightB * srcB->yawRegionWidthDeg;
    dest->yawRateFar0 = weightA * srcA->yawRateFar0 + weightB * srcB->yawRateFar0;
    dest->yawRateNear0 = weightA * srcA->yawRateNear0 + weightB * srcB->yawRateNear0;
    dest->yawBlendRange0 = weightA * srcA->yawBlendRange0 + weightB * srcB->yawBlendRange0;
    dest->yawBlendExp0 = weightA * srcA->yawBlendExp0 + weightB * srcB->yawBlendExp0;
    dest->yawRateFar1 = weightA * srcA->yawRateFar1 + weightB * srcB->yawRateFar1;
    dest->yawRateNear1 = weightA * srcA->yawRateNear1 + weightB * srcB->yawRateNear1;
    dest->yawBlendRange1 = weightA * srcA->yawBlendRange1 + weightB * srcB->yawBlendRange1;
    dest->yawBlendExp1 = weightA * srcA->yawBlendExp1 + weightB * srcB->yawBlendExp1;
    {
        // Angles in degrees, blended across the +-180 seam.
        const float angleB = srcB->lookAroundYawSpeedDeg;
        const float angleA = srcA->lookAroundYawSpeedDeg;
        float a = angleA;
        float b = angleB;
        const float diff = b - a;
        const bool direct = (diff < 0.0f) ? (-180.0f <= diff) : (diff <= 180.0f);
        if (direct) {
            dest->lookAroundYawSpeedDeg = weightA * angleA + weightB * angleB;
        } else {
            if (angleA < 0.0f) {
                a = angleA + 360.0f;
            } else if (angleB < 0.0f) {
                b = angleB + 360.0f;
            }
            float r = weightA * a + weightB * b;
            if (180.0f < r) {
                r = r - 360.0f;
            }
            dest->lookAroundYawSpeedDeg = r;
        }
    }
    dest->pitchOuterWidthDeg = weightA * srcA->pitchOuterWidthDeg + weightB * srcB->pitchOuterWidthDeg;
    dest->pitchInnerWidthDeg = weightA * srcA->pitchInnerWidthDeg + weightB * srcB->pitchInnerWidthDeg;
    dest->pitchRegionSizeDeg = weightA * srcA->pitchRegionSizeDeg + weightB * srcB->pitchRegionSizeDeg;
    dest->pitchRateFar0 = weightA * srcA->pitchRateFar0 + weightB * srcB->pitchRateFar0;
    dest->pitchRateNear0 = weightA * srcA->pitchRateNear0 + weightB * srcB->pitchRateNear0;
    dest->pitchBlendRange0 = weightA * srcA->pitchBlendRange0 + weightB * srcB->pitchBlendRange0;
    dest->pitchBlendExp0 = weightA * srcA->pitchBlendExp0 + weightB * srcB->pitchBlendExp0;
    dest->pitchRateFar1 = weightA * srcA->pitchRateFar1 + weightB * srcB->pitchRateFar1;
    dest->pitchRateNear1 = weightA * srcA->pitchRateNear1 + weightB * srcB->pitchRateNear1;
    dest->pitchBlendRange1 = weightA * srcA->pitchBlendRange1 + weightB * srcB->pitchBlendRange1;
    dest->pitchBlendExp1 = weightA * srcA->pitchBlendExp1 + weightB * srcB->pitchBlendExp1;
    dest->lookAroundPitchMaxDeg = weightA * srcA->lookAroundPitchMaxDeg + weightB * srcB->lookAroundPitchMaxDeg;
    dest->lookAroundPitchMinDeg = weightA * srcA->lookAroundPitchMinDeg + weightB * srcB->lookAroundPitchMinDeg;
    dest->lookAroundPitchSpeedDeg = weightA * srcA->lookAroundPitchSpeedDeg + weightB * srcB->lookAroundPitchSpeedDeg;
    if (0.0f < srcA->warpDistThresh && 0.0f < srcB->warpDistThresh && srcB->warpDistThresh != 0x1.0624dcp-10f) {
        dest->warpDistThresh = weightA * srcA->warpDistThresh + weightB * srcB->warpDistThresh;
    }
    if (0.0f < srcA->warpAngleThresh && 0.0f < srcB->warpAngleThresh && srcB->warpAngleThresh != 0x1.0624dcp-10f) {
        dest->warpAngleThresh = weightA * srcA->warpAngleThresh + weightB * srcB->warpAngleThresh;
    }

    // Whether the remaining fields blend toward srcB (1) or toward the mode-common record (0).
    bool useSrcB;
    const int32_t mode = srcB->localParamMode;
    if (mode == 0) {
        useSrcB = false;
    } else if (mode == 1) {
        useSrcB = true;
    } else if (reinterpret_cast<const ::gamecore::GameCamera*>(gameCam)->curMode != kGameCameraModeBossInterest) {
        useSrcB = true;
    } else {
        const int32_t boss = GAMEUTIL_get_boss_obj();
        if (boss == 0) {
            useSrcB = false;
        } else {
            ::manager::LayoutClass* layout =
                ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(boss)));
            const char* name = ::kernel::ps2mem::ps2ptr<const char>(layout->name.addr);
            // Two boss layout names (EUC-JP) in GAMECORE .rodata.
            if (std::strcmp(name, ::kernel::ps2mem::ps2ptr<const char>(
                                      static_cast<std::uint32_t>(cell::gamecore::strLionBoss))) == 0) {
                useSrcB = false;
            } else {
                useSrcB = std::strcmp(name, ::kernel::ps2mem::ps2ptr<const char>(
                                                static_cast<std::uint32_t>(cell::gamecore::strCerberusBoss))) != 0;
            }
        }
    }

    if (useSrcB) {
        dest->vsSideOfst = weightA * srcA->vsSideOfst + weightB * srcB->vsSideOfst;
        dest->vsSideOfstScaled = weightA * srcA->vsSideOfstScaled + weightB * srcB->vsSideOfstScaled;
        dest->sideOfst = weightA * srcA->sideOfst + weightB * srcB->sideOfst;
        dest->sideOfstScaled = weightA * srcA->sideOfstScaled + weightB * srcB->sideOfstScaled;
        dest->upOfst = weightA * srcA->upOfst + weightB * srcB->upOfst;
        dest->upOfstScaled = weightA * srcA->upOfstScaled + weightB * srcB->upOfstScaled;
        dest->baseDistToLookAt = weightA * srcA->baseDistToLookAt + weightB * srcB->baseDistToLookAt;
        dest->warpRiseMinX = weightA * srcA->warpRiseMinX + weightB * srcB->warpRiseMinX;
        dest->warpRiseMinY = weightA * srcA->warpRiseMinY + weightB * srcB->warpRiseMinY;
        dest->warpRiseMinZ = weightA * srcA->warpRiseMinZ + weightB * srcB->warpRiseMinZ;
        dest->warpRiseDivisorX = weightA * srcA->warpRiseDivisorX + weightB * srcB->warpRiseDivisorX;
        dest->warpRiseDivisorY = weightA * srcA->warpRiseDivisorY + weightB * srcB->warpRiseDivisorY;
        dest->warpRiseDivisorZ = weightA * srcA->warpRiseDivisorZ + weightB * srcB->warpRiseDivisorZ;
        dest->viewAngle = weightA * srcA->viewAngle + weightB * srcB->viewAngle;
        dest->zoomScale = weightA * srcA->zoomScale + weightB * srcB->zoomScale;
    } else {
        dest->vsSideOfst = weightA * srcA->vsSideOfst + weightB * altP->vsSideOfst;
        dest->vsSideOfstScaled = weightA * srcA->vsSideOfstScaled + weightB * altP->vsSideOfstScaled;
        dest->sideOfst = weightA * srcA->sideOfst + weightB * altP->sideOfst;
        dest->sideOfstScaled = weightA * srcA->sideOfstScaled + weightB * altP->sideOfstScaled;
        dest->upOfst = weightA * srcA->upOfst + weightB * altP->upOfst;
        dest->upOfstScaled = weightA * srcA->upOfstScaled + weightB * altP->upOfstScaled;
        dest->baseDistToLookAt = weightA * srcA->baseDistToLookAt + weightB * altP->filterBaseDistToLookAt;
        dest->warpRiseMinX = weightA * srcA->warpRiseMinX + weightB * altP->warpRiseMinX;
        dest->warpRiseMinY = weightA * srcA->warpRiseMinY + weightB * altP->warpRiseMinY;
        dest->warpRiseMinZ = weightA * srcA->warpRiseMinZ + weightB * altP->warpRiseMinZ;
        dest->warpRiseDivisorX = weightA * srcA->warpRiseDivisorX + weightB * altP->warpRiseDivisorX;
        dest->warpRiseDivisorY = weightA * srcA->warpRiseDivisorY + weightB * altP->warpRiseDivisorY;
        dest->warpRiseDivisorZ = weightA * srcA->warpRiseDivisorZ + weightB * altP->warpRiseDivisorZ;
        dest->viewAngle = weightA * srcA->viewAngle + weightB * altP->viewAngle;
        dest->zoomScale = weightA * srcA->zoomScale + weightB * altP->zoomScale;
    }
}

// Exact port of blendInterestCameraParam (PREVIEW GAMECORE 0x401D2988)
// Name invented: not in the binary
// UPGRADED: mods -- blendInterestCameraParam is hookable
// UNRECOVERABLE: PS2 EABI draws GPR (a0-a3) and FP (f12-f19) from independent pools.
// The order of int vs float args is undecidable from the binary. Choice: three GPRs first
// then two floats, matching the parent copyRegionsDispatch signature.
// =============================================================================
inline void blendInterestCameraParam(::gamecore::SCameraInterestModeParam* dest,        // a0
                                     const ::gamecore::SCameraInterestModeParam* srcA,  // a1
                                     const ::gamecore::SCameraInterestModeParam* srcB,  // a2
                                     float weightA,                                     // f12
                                     float weightB                                      // f13
) {
    AOM_MOD_HOOK(blendInterestCameraParam, dest, srcA, srcB, weightA, weightB);
    float valA, valB;

    // Offsets 4-60: unconditional blend
    valA = srcA->modeLocalParam0;
    valB = srcB->modeLocalParam0;
    dest->modeLocalParam0 = weightA * valA + weightB * valB;

    valA = srcA->modeRatioStart;
    valB = srcB->modeRatioStart;
    dest->modeRatioStart = weightA * valA + weightB * valB;

    valA = srcA->modeRatioTime;
    valB = srcB->modeRatioTime;
    dest->modeRatioTime = weightA * valA + weightB * valB;

    valA = srcA->regionHoldTime;
    valB = srcB->regionHoldTime;
    dest->regionHoldTime = weightA * valA + weightB * valB;

    valA = srcA->yawOuterWidthDeg;
    valB = srcB->yawOuterWidthDeg;
    dest->yawOuterWidthDeg = weightA * valA + weightB * valB;

    valA = srcA->yawInnerWidthDeg;
    valB = srcB->yawInnerWidthDeg;
    dest->yawInnerWidthDeg = weightA * valA + weightB * valB;

    valA = srcA->yawRegionWidthDeg;
    valB = srcB->yawRegionWidthDeg;
    dest->yawRegionWidthDeg = weightA * valA + weightB * valB;

    valA = srcA->yawRateFar0;
    valB = srcB->yawRateFar0;
    dest->yawRateFar0 = weightA * valA + weightB * valB;

    valA = srcA->yawRateNear0;
    valB = srcB->yawRateNear0;
    dest->yawRateNear0 = weightA * valA + weightB * valB;

    valA = srcA->yawBlendRange0;
    valB = srcB->yawBlendRange0;
    dest->yawBlendRange0 = weightA * valA + weightB * valB;

    valA = srcA->yawBlendExp0;
    valB = srcB->yawBlendExp0;
    dest->yawBlendExp0 = weightA * valA + weightB * valB;

    valA = srcA->yawRateFar1;
    valB = srcB->yawRateFar1;
    dest->yawRateFar1 = weightA * valA + weightB * valB;

    valA = srcA->yawRateNear1;
    valB = srcB->yawRateNear1;
    dest->yawRateNear1 = weightA * valA + weightB * valB;

    valA = srcA->yawBlendRange1;
    valB = srcB->yawBlendRange1;
    dest->yawBlendRange1 = weightA * valA + weightB * valB;

    valA = srcA->yawBlendExp1;
    valB = srcB->yawBlendExp1;
    dest->yawBlendExp1 = weightA * valA + weightB * valB;

    // Offset 64: angle wrap interpolation
    // At 0x401d2af4 - mirrors angleWrapInterpolation logic; a direct interpolation returns to after_angle64.
    [&]() {
        float angleB = srcB->yawOffsetDeg;  // f5
        float angleA = srcA->yawOffsetDeg;  // f4
        float wrappedB = angleB;
        float wrappedA = angleA;
        float diff = wrappedB - wrappedA;

        float result;

        if (diff < 0.0f) {
            // Negative diff
            if (-180.0f <= diff) {
                // Direct interpolation
                result = weightA * angleA + weightB * angleB;
                dest->yawOffsetDeg = result;
                return;
            }
            // diff < -180: wrap handling needed
        } else {
            // Positive diff
            if (diff <= 180.0f) {
                // Direct interpolation
                result = weightA * angleA + weightB * angleB;
                dest->yawOffsetDeg = result;
                return;
            }
            // diff > 180: wrap handling needed
        }

        // Wrap handling path
        if (angleA < 0.0f) {
            wrappedA = angleA + 360.0f;
            result = weightA * wrappedA + weightB * wrappedB;
        } else if (angleB >= 0.0f) {
            result = weightA * wrappedA + weightB * wrappedB;
        } else {
            // angleB < 0
            wrappedB = angleB + 360.0f;
            result = weightA * wrappedA + weightB * wrappedB;
        }

        // Normalize result to ±180
        if (result > 180.0f) {
            result -= 360.0f;
        }
        dest->yawOffsetDeg = result;
    }();

    // Offsets 68-120: unconditional blend
    valA = srcA->pitchOuterWidthDeg;
    valB = srcB->pitchOuterWidthDeg;
    dest->pitchOuterWidthDeg = weightA * valA + weightB * valB;

    valA = srcA->pitchInnerWidthDeg;
    valB = srcB->pitchInnerWidthDeg;
    dest->pitchInnerWidthDeg = weightA * valA + weightB * valB;

    valA = srcA->pitchRegionSizeDeg;
    valB = srcB->pitchRegionSizeDeg;
    dest->pitchRegionSizeDeg = weightA * valA + weightB * valB;

    valA = srcA->pitchRateFar0;
    valB = srcB->pitchRateFar0;
    dest->pitchRateFar0 = weightA * valA + weightB * valB;

    valA = srcA->pitchRateNear0;
    valB = srcB->pitchRateNear0;
    dest->pitchRateNear0 = weightA * valA + weightB * valB;

    valA = srcA->pitchBlendRange0;
    valB = srcB->pitchBlendRange0;
    dest->pitchBlendRange0 = weightA * valA + weightB * valB;

    valA = srcA->pitchBlendExp0;
    valB = srcB->pitchBlendExp0;
    dest->pitchBlendExp0 = weightA * valA + weightB * valB;

    valA = srcA->pitchRateFar1;
    valB = srcB->pitchRateFar1;
    dest->pitchRateFar1 = weightA * valA + weightB * valB;

    valA = srcA->pitchRateNear1;
    valB = srcB->pitchRateNear1;
    dest->pitchRateNear1 = weightA * valA + weightB * valB;

    valA = srcA->pitchBlendRange1;
    valB = srcB->pitchBlendRange1;
    dest->pitchBlendRange1 = weightA * valA + weightB * valB;

    valA = srcA->pitchBlendExp1;
    valB = srcB->pitchBlendExp1;
    dest->pitchBlendExp1 = weightA * valA + weightB * valB;

    valA = srcA->pitchMaxUpDeg;
    valB = srcB->pitchMaxUpDeg;
    dest->pitchMaxUpDeg = weightA * valA + weightB * valB;

    valA = srcA->pitchMaxDownDeg;
    valB = srcB->pitchMaxDownDeg;
    dest->pitchMaxDownDeg = weightA * valA + weightB * valB;

    valA = srcA->pitchOffsetDeg;
    valB = srcB->pitchOffsetDeg;
    dest->pitchOffsetDeg = weightA * valA + weightB * valB;

    // Offset 124: sentinel check
    constexpr float kSentinel = 0x1.0624dc0000000p-10;  // 0x3a83126e

    {
        float srcAVal = srcA->warpDistThresh;
        if (srcAVal > 0.0f) {
            float srcBVal = srcB->warpDistThresh;
            if (srcBVal > 0.0f && srcBVal != kSentinel) {
                dest->warpDistThresh = weightA * srcAVal + weightB * srcBVal;
            }
        }
    }

    // Offset 128: sentinel check
    {
        float srcAVal = srcA->warpAngleThresh;
        if (srcAVal > 0.0f) {
            float srcBVal = srcB->warpAngleThresh;
            if (srcBVal > 0.0f && srcBVal != kSentinel) {
                dest->warpAngleThresh = weightA * srcAVal + weightB * srcBVal;
            }
        }
    }
}

// Exact port of blendObjectInterestCameraParam (RETAIL GAMECORE 0x401F1DA0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401D3D48 -- retail record layout; the srcB/mode-common choice also tests the game camera's mode and the boss (t0 = game camera)
// UPGRADED: mods -- blendObjectInterestCameraParam is hookable
// UNRECOVERABLE: PS2 EABI draws GPR and FP arguments from independent pools, so where the two
// floats sit among the five pointers is not in the binary. Choice: pointers first, as the siblings.
inline void blendObjectInterestCameraParam(::gamecore::SCameraBossInterestModeParam* dest,
                                           const ::gamecore::SCameraBossInterestModeParam* srcA,
                                           const ::gamecore::SCameraBossInterestModeParam* srcB, uint8_t* altSrc,
                                           uint8_t* gameCam, float weightA, float weightB) {
    AOM_MOD_HOOK(blendObjectInterestCameraParam, dest, srcA, srcB, altSrc, gameCam, weightA, weightB);
    const ::gamecore::SCameraModeCommonParam* const altP =
        reinterpret_cast<const ::gamecore::SCameraModeCommonParam*>(altSrc);

    dest->modeLocalParam0 = weightA * srcA->modeLocalParam0 + weightB * srcB->modeLocalParam0;
    dest->modeRatioStart = weightA * srcA->modeRatioStart + weightB * srcB->modeRatioStart;
    dest->modeRatioTime = weightA * srcA->modeRatioTime + weightB * srcB->modeRatioTime;
    if (0.0f < srcA->aimSpringK1 && 0.0f < srcB->aimSpringK1) {
        dest->aimSpringK1 = weightA * srcA->aimSpringK1 + weightB * srcB->aimSpringK1;
    }
    if (0.0f < srcA->aimSpringK2 && 0.0f < srcB->aimSpringK2) {
        dest->aimSpringK2 = weightA * srcA->aimSpringK2 + weightB * srcB->aimSpringK2;
    }
    if (0.0f < srcA->aimSpringMaxSpeed1 && 0.0f < srcB->aimSpringMaxSpeed1) {
        dest->aimSpringMaxSpeed1 = weightA * srcA->aimSpringMaxSpeed1 + weightB * srcB->aimSpringMaxSpeed1;
    }
    dest->aimDirRadius = weightA * srcA->aimDirRadius + weightB * srcB->aimDirRadius;
    dest->regionHoldTime = weightA * srcA->regionHoldTime + weightB * srcB->regionHoldTime;
    dest->yawOuterWidthDeg = weightA * srcA->yawOuterWidthDeg + weightB * srcB->yawOuterWidthDeg;
    dest->yawInnerWidthDeg = weightA * srcA->yawInnerWidthDeg + weightB * srcB->yawInnerWidthDeg;
    dest->yawRegionWidthDeg = weightA * srcA->yawRegionWidthDeg + weightB * srcB->yawRegionWidthDeg;
    dest->yawRateFar0 = weightA * srcA->yawRateFar0 + weightB * srcB->yawRateFar0;
    dest->yawRateNear0 = weightA * srcA->yawRateNear0 + weightB * srcB->yawRateNear0;
    dest->yawBlendRange0 = weightA * srcA->yawBlendRange0 + weightB * srcB->yawBlendRange0;
    dest->yawBlendExp0 = weightA * srcA->yawBlendExp0 + weightB * srcB->yawBlendExp0;
    dest->yawRateFar1 = weightA * srcA->yawRateFar1 + weightB * srcB->yawRateFar1;
    dest->yawRateNear1 = weightA * srcA->yawRateNear1 + weightB * srcB->yawRateNear1;
    dest->yawBlendRange1 = weightA * srcA->yawBlendRange1 + weightB * srcB->yawBlendRange1;
    dest->yawBlendExp1 = weightA * srcA->yawBlendExp1 + weightB * srcB->yawBlendExp1;
    {
        // Angles in degrees, blended across the +-180 seam.
        const float angleB = srcB->yawOffsetDeg;
        const float angleA = srcA->yawOffsetDeg;
        float a = angleA;
        float b = angleB;
        const float diff = b - a;
        const bool direct = (diff < 0.0f) ? (-180.0f <= diff) : (diff <= 180.0f);
        if (direct) {
            dest->yawOffsetDeg = weightA * angleA + weightB * angleB;
        } else {
            if (angleA < 0.0f) {
                a = angleA + 360.0f;
            } else if (angleB < 0.0f) {
                b = angleB + 360.0f;
            }
            float r = weightA * a + weightB * b;
            if (180.0f < r) {
                r = r - 360.0f;
            }
            dest->yawOffsetDeg = r;
        }
    }
    dest->pitchOuterWidthDeg = weightA * srcA->pitchOuterWidthDeg + weightB * srcB->pitchOuterWidthDeg;
    dest->pitchInnerWidthDeg = weightA * srcA->pitchInnerWidthDeg + weightB * srcB->pitchInnerWidthDeg;
    dest->pitchRegionSizeDeg = weightA * srcA->pitchRegionSizeDeg + weightB * srcB->pitchRegionSizeDeg;
    dest->pitchRateFar0 = weightA * srcA->pitchRateFar0 + weightB * srcB->pitchRateFar0;
    dest->pitchRateNear0 = weightA * srcA->pitchRateNear0 + weightB * srcB->pitchRateNear0;
    dest->pitchBlendRange0 = weightA * srcA->pitchBlendRange0 + weightB * srcB->pitchBlendRange0;
    dest->pitchBlendExp0 = weightA * srcA->pitchBlendExp0 + weightB * srcB->pitchBlendExp0;
    dest->pitchRateFar1 = weightA * srcA->pitchRateFar1 + weightB * srcB->pitchRateFar1;
    dest->pitchRateNear1 = weightA * srcA->pitchRateNear1 + weightB * srcB->pitchRateNear1;
    dest->pitchBlendRange1 = weightA * srcA->pitchBlendRange1 + weightB * srcB->pitchBlendRange1;
    dest->pitchBlendExp1 = weightA * srcA->pitchBlendExp1 + weightB * srcB->pitchBlendExp1;
    dest->pitchMaxUpDeg = weightA * srcA->pitchMaxUpDeg + weightB * srcB->pitchMaxUpDeg;
    dest->pitchMaxDownDeg = weightA * srcA->pitchMaxDownDeg + weightB * srcB->pitchMaxDownDeg;
    dest->pitchOffsetDeg = weightA * srcA->pitchOffsetDeg + weightB * srcB->pitchOffsetDeg;
    if (0.0f < srcA->warpDistThresh && 0.0f < srcB->warpDistThresh && srcB->warpDistThresh != 0x1.0624dcp-10f) {
        dest->warpDistThresh = weightA * srcA->warpDistThresh + weightB * srcB->warpDistThresh;
    }
    if (0.0f < srcA->warpAngleThresh && 0.0f < srcB->warpAngleThresh && srcB->warpAngleThresh != 0x1.0624dcp-10f) {
        dest->warpAngleThresh = weightA * srcA->warpAngleThresh + weightB * srcB->warpAngleThresh;
    }
    dest->vsOfstMinAngleDeg = weightA * srcA->vsOfstMinAngleDeg + weightB * srcB->vsOfstMinAngleDeg;
    dest->vsOfstBlendStartDeg = weightA * srcA->vsOfstBlendStartDeg + weightB * srcB->vsOfstBlendStartDeg;
    dest->vsOfstBlendRangeDeg = weightA * srcA->vsOfstBlendRangeDeg + weightB * srcB->vsOfstBlendRangeDeg;
    dest->vsOfstNearRatio = weightA * srcA->vsOfstNearRatio + weightB * srcB->vsOfstNearRatio;

    // Whether the remaining fields blend toward srcB (1) or toward the mode-common record (0).
    bool useSrcB;
    const int32_t mode = srcB->localParamMode;
    if (mode == 0) {
        useSrcB = false;
    } else if (mode == 1) {
        useSrcB = true;
    } else if (reinterpret_cast<const ::gamecore::GameCamera*>(gameCam)->curMode != kGameCameraModeBossInterest) {
        useSrcB = true;
    } else {
        const int32_t boss = GAMEUTIL_get_boss_obj();
        if (boss == 0) {
            useSrcB = false;
        } else {
            ::manager::LayoutClass* layout =
                ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(boss)));
            const char* name = ::kernel::ps2mem::ps2ptr<const char>(layout->name.addr);
            // Two boss layout names (EUC-JP) in GAMECORE .rodata.
            if (std::strcmp(name, ::kernel::ps2mem::ps2ptr<const char>(
                                      static_cast<std::uint32_t>(cell::gamecore::strLionBoss))) == 0) {
                useSrcB = false;
            } else {
                useSrcB = std::strcmp(name, ::kernel::ps2mem::ps2ptr<const char>(
                                                static_cast<std::uint32_t>(cell::gamecore::strCerberusBoss))) != 0;
            }
        }
    }

    if (useSrcB) {
        dest->vsSideOfst = weightA * srcA->vsSideOfst + weightB * srcB->vsSideOfst;
        dest->vsSideOfstScaled = weightA * srcA->vsSideOfstScaled + weightB * srcB->vsSideOfstScaled;
        dest->sideOfst = weightA * srcA->sideOfst + weightB * srcB->sideOfst;
        dest->sideOfstScaled = weightA * srcA->sideOfstScaled + weightB * srcB->sideOfstScaled;
        dest->upOfst = weightA * srcA->upOfst + weightB * srcB->upOfst;
        dest->upOfstScaled = weightA * srcA->upOfstScaled + weightB * srcB->upOfstScaled;
        dest->baseDistToLookAt = weightA * srcA->baseDistToLookAt + weightB * srcB->baseDistToLookAt;
        dest->warpRiseMinX = weightA * srcA->warpRiseMinX + weightB * srcB->warpRiseMinX;
        dest->warpRiseMinY = weightA * srcA->warpRiseMinY + weightB * srcB->warpRiseMinY;
        dest->warpRiseMinZ = weightA * srcA->warpRiseMinZ + weightB * srcB->warpRiseMinZ;
        dest->warpRiseDivisorX = weightA * srcA->warpRiseDivisorX + weightB * srcB->warpRiseDivisorX;
        dest->warpRiseDivisorY = weightA * srcA->warpRiseDivisorY + weightB * srcB->warpRiseDivisorY;
        dest->warpRiseDivisorZ = weightA * srcA->warpRiseDivisorZ + weightB * srcB->warpRiseDivisorZ;
        dest->viewAngle = weightA * srcA->viewAngle + weightB * srcB->viewAngle;
        dest->zoomScale = weightA * srcA->zoomScale + weightB * srcB->zoomScale;
    } else {
        dest->vsSideOfst = weightA * srcA->vsSideOfst + weightB * altP->vsSideOfst;
        dest->vsSideOfstScaled = weightA * srcA->vsSideOfstScaled + weightB * altP->vsSideOfstScaled;
        dest->sideOfst = weightA * srcA->sideOfst + weightB * altP->sideOfst;
        dest->sideOfstScaled = weightA * srcA->sideOfstScaled + weightB * altP->sideOfstScaled;
        dest->upOfst = weightA * srcA->upOfst + weightB * altP->upOfst;
        dest->upOfstScaled = weightA * srcA->upOfstScaled + weightB * altP->upOfstScaled;
        dest->baseDistToLookAt = weightA * srcA->baseDistToLookAt + weightB * altP->filterBaseDistToLookAt;
        dest->warpRiseMinX = weightA * srcA->warpRiseMinX + weightB * altP->warpRiseMinX;
        dest->warpRiseMinY = weightA * srcA->warpRiseMinY + weightB * altP->warpRiseMinY;
        dest->warpRiseMinZ = weightA * srcA->warpRiseMinZ + weightB * altP->warpRiseMinZ;
        dest->warpRiseDivisorX = weightA * srcA->warpRiseDivisorX + weightB * altP->warpRiseDivisorX;
        dest->warpRiseDivisorY = weightA * srcA->warpRiseDivisorY + weightB * altP->warpRiseDivisorY;
        dest->warpRiseDivisorZ = weightA * srcA->warpRiseDivisorZ + weightB * altP->warpRiseDivisorZ;
        dest->viewAngle = weightA * srcA->viewAngle + weightB * altP->viewAngle;
        dest->zoomScale = weightA * srcA->zoomScale + weightB * altP->zoomScale;
    }
}

// Exact port of blendBossInterestCameraParam (RETAIL GAMECORE 0x401F14C8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401D3540 -- retail record layout; the srcB/mode-common choice also tests the game camera's mode and the boss (t0 = game camera)
// UPGRADED: mods -- blendBossInterestCameraParam is hookable
// UNRECOVERABLE: PS2 EABI draws GPR and FP arguments from independent pools, so where the two
// floats sit among the five pointers is not in the binary. Choice: pointers first, as the siblings.
inline void blendBossInterestCameraParam(::gamecore::SCameraBossInterestModeParam* dest,
                                         const ::gamecore::SCameraBossInterestModeParam* srcA,
                                         const ::gamecore::SCameraBossInterestModeParam* srcB, uint8_t* altSrc,
                                         uint8_t* gameCam, float weightA, float weightB) {
    AOM_MOD_HOOK(blendBossInterestCameraParam, dest, srcA, srcB, altSrc, gameCam, weightA, weightB);
    const ::gamecore::SCameraModeCommonParam* const altP =
        reinterpret_cast<const ::gamecore::SCameraModeCommonParam*>(altSrc);

    dest->modeLocalParam0 = weightA * srcA->modeLocalParam0 + weightB * srcB->modeLocalParam0;
    dest->modeRatioStart = weightA * srcA->modeRatioStart + weightB * srcB->modeRatioStart;
    dest->modeRatioTime = weightA * srcA->modeRatioTime + weightB * srcB->modeRatioTime;
    if (0.0f < srcA->aimSpringK1 && 0.0f < srcB->aimSpringK1) {
        dest->aimSpringK1 = weightA * srcA->aimSpringK1 + weightB * srcB->aimSpringK1;
    }
    if (0.0f < srcA->aimSpringK2 && 0.0f < srcB->aimSpringK2) {
        dest->aimSpringK2 = weightA * srcA->aimSpringK2 + weightB * srcB->aimSpringK2;
    }
    if (0.0f < srcA->aimSpringMaxSpeed1 && 0.0f < srcB->aimSpringMaxSpeed1) {
        dest->aimSpringMaxSpeed1 = weightA * srcA->aimSpringMaxSpeed1 + weightB * srcB->aimSpringMaxSpeed1;
    }
    dest->aimDirRadius = weightA * srcA->aimDirRadius + weightB * srcB->aimDirRadius;
    dest->regionHoldTime = weightA * srcA->regionHoldTime + weightB * srcB->regionHoldTime;
    dest->yawOuterWidthDeg = weightA * srcA->yawOuterWidthDeg + weightB * srcB->yawOuterWidthDeg;
    dest->yawInnerWidthDeg = weightA * srcA->yawInnerWidthDeg + weightB * srcB->yawInnerWidthDeg;
    dest->yawRegionWidthDeg = weightA * srcA->yawRegionWidthDeg + weightB * srcB->yawRegionWidthDeg;
    dest->yawRateFar0 = weightA * srcA->yawRateFar0 + weightB * srcB->yawRateFar0;
    dest->yawRateNear0 = weightA * srcA->yawRateNear0 + weightB * srcB->yawRateNear0;
    dest->yawBlendRange0 = weightA * srcA->yawBlendRange0 + weightB * srcB->yawBlendRange0;
    dest->yawBlendExp0 = weightA * srcA->yawBlendExp0 + weightB * srcB->yawBlendExp0;
    dest->yawRateFar1 = weightA * srcA->yawRateFar1 + weightB * srcB->yawRateFar1;
    dest->yawRateNear1 = weightA * srcA->yawRateNear1 + weightB * srcB->yawRateNear1;
    dest->yawBlendRange1 = weightA * srcA->yawBlendRange1 + weightB * srcB->yawBlendRange1;
    dest->yawBlendExp1 = weightA * srcA->yawBlendExp1 + weightB * srcB->yawBlendExp1;
    {
        // Angles in degrees, blended across the +-180 seam.
        const float angleB = srcB->yawOffsetDeg;
        const float angleA = srcA->yawOffsetDeg;
        float a = angleA;
        float b = angleB;
        const float diff = b - a;
        const bool direct = (diff < 0.0f) ? (-180.0f <= diff) : (diff <= 180.0f);
        if (direct) {
            dest->yawOffsetDeg = weightA * angleA + weightB * angleB;
        } else {
            if (angleA < 0.0f) {
                a = angleA + 360.0f;
            } else if (angleB < 0.0f) {
                b = angleB + 360.0f;
            }
            float r = weightA * a + weightB * b;
            if (180.0f < r) {
                r = r - 360.0f;
            }
            dest->yawOffsetDeg = r;
        }
    }
    dest->pitchOuterWidthDeg = weightA * srcA->pitchOuterWidthDeg + weightB * srcB->pitchOuterWidthDeg;
    dest->pitchInnerWidthDeg = weightA * srcA->pitchInnerWidthDeg + weightB * srcB->pitchInnerWidthDeg;
    dest->pitchRegionSizeDeg = weightA * srcA->pitchRegionSizeDeg + weightB * srcB->pitchRegionSizeDeg;
    dest->pitchRateFar0 = weightA * srcA->pitchRateFar0 + weightB * srcB->pitchRateFar0;
    dest->pitchRateNear0 = weightA * srcA->pitchRateNear0 + weightB * srcB->pitchRateNear0;
    dest->pitchBlendRange0 = weightA * srcA->pitchBlendRange0 + weightB * srcB->pitchBlendRange0;
    dest->pitchBlendExp0 = weightA * srcA->pitchBlendExp0 + weightB * srcB->pitchBlendExp0;
    dest->pitchRateFar1 = weightA * srcA->pitchRateFar1 + weightB * srcB->pitchRateFar1;
    dest->pitchRateNear1 = weightA * srcA->pitchRateNear1 + weightB * srcB->pitchRateNear1;
    dest->pitchBlendRange1 = weightA * srcA->pitchBlendRange1 + weightB * srcB->pitchBlendRange1;
    dest->pitchBlendExp1 = weightA * srcA->pitchBlendExp1 + weightB * srcB->pitchBlendExp1;
    dest->pitchMaxUpDeg = weightA * srcA->pitchMaxUpDeg + weightB * srcB->pitchMaxUpDeg;
    dest->pitchMaxDownDeg = weightA * srcA->pitchMaxDownDeg + weightB * srcB->pitchMaxDownDeg;
    dest->pitchOffsetDeg = weightA * srcA->pitchOffsetDeg + weightB * srcB->pitchOffsetDeg;
    if (0.0f < srcA->warpDistThresh && 0.0f < srcB->warpDistThresh && srcB->warpDistThresh != 0x1.0624dcp-10f) {
        dest->warpDistThresh = weightA * srcA->warpDistThresh + weightB * srcB->warpDistThresh;
    }
    if (0.0f < srcA->warpAngleThresh && 0.0f < srcB->warpAngleThresh && srcB->warpAngleThresh != 0x1.0624dcp-10f) {
        dest->warpAngleThresh = weightA * srcA->warpAngleThresh + weightB * srcB->warpAngleThresh;
    }
    dest->vsOfstMinAngleDeg = weightA * srcA->vsOfstMinAngleDeg + weightB * srcB->vsOfstMinAngleDeg;
    dest->vsOfstBlendStartDeg = weightA * srcA->vsOfstBlendStartDeg + weightB * srcB->vsOfstBlendStartDeg;
    dest->vsOfstBlendRangeDeg = weightA * srcA->vsOfstBlendRangeDeg + weightB * srcB->vsOfstBlendRangeDeg;
    dest->vsOfstNearRatio = weightA * srcA->vsOfstNearRatio + weightB * srcB->vsOfstNearRatio;

    // Whether the remaining fields blend toward srcB (1) or toward the mode-common record (0).
    bool useSrcB;
    const int32_t mode = srcB->localParamMode;
    if (mode == 0) {
        useSrcB = false;
    } else if (mode == 1) {
        useSrcB = true;
    } else if (reinterpret_cast<const ::gamecore::GameCamera*>(gameCam)->curMode != kGameCameraModeBossInterest) {
        useSrcB = true;
    } else {
        const int32_t boss = GAMEUTIL_get_boss_obj();
        if (boss == 0) {
            useSrcB = false;
        } else {
            ::manager::LayoutClass* layout =
                ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(boss)));
            const char* name = ::kernel::ps2mem::ps2ptr<const char>(layout->name.addr);
            // Two boss layout names (EUC-JP) in GAMECORE .rodata.
            if (std::strcmp(name, ::kernel::ps2mem::ps2ptr<const char>(
                                      static_cast<std::uint32_t>(cell::gamecore::strLionBoss))) == 0) {
                useSrcB = false;
            } else {
                useSrcB = std::strcmp(name, ::kernel::ps2mem::ps2ptr<const char>(
                                                static_cast<std::uint32_t>(cell::gamecore::strCerberusBoss))) != 0;
            }
        }
    }

    if (useSrcB) {
        dest->vsSideOfst = weightA * srcA->vsSideOfst + weightB * srcB->vsSideOfst;
        dest->vsSideOfstScaled = weightA * srcA->vsSideOfstScaled + weightB * srcB->vsSideOfstScaled;
        dest->sideOfst = weightA * srcA->sideOfst + weightB * srcB->sideOfst;
        dest->sideOfstScaled = weightA * srcA->sideOfstScaled + weightB * srcB->sideOfstScaled;
        dest->upOfst = weightA * srcA->upOfst + weightB * srcB->upOfst;
        dest->upOfstScaled = weightA * srcA->upOfstScaled + weightB * srcB->upOfstScaled;
        dest->baseDistToLookAt = weightA * srcA->baseDistToLookAt + weightB * srcB->baseDistToLookAt;
        dest->warpRiseMinX = weightA * srcA->warpRiseMinX + weightB * srcB->warpRiseMinX;
        dest->warpRiseMinY = weightA * srcA->warpRiseMinY + weightB * srcB->warpRiseMinY;
        dest->warpRiseMinZ = weightA * srcA->warpRiseMinZ + weightB * srcB->warpRiseMinZ;
        dest->warpRiseDivisorX = weightA * srcA->warpRiseDivisorX + weightB * srcB->warpRiseDivisorX;
        dest->warpRiseDivisorY = weightA * srcA->warpRiseDivisorY + weightB * srcB->warpRiseDivisorY;
        dest->warpRiseDivisorZ = weightA * srcA->warpRiseDivisorZ + weightB * srcB->warpRiseDivisorZ;
        dest->viewAngle = weightA * srcA->viewAngle + weightB * srcB->viewAngle;
        dest->zoomScale = weightA * srcA->zoomScale + weightB * srcB->zoomScale;
    } else {
        dest->vsSideOfst = weightA * srcA->vsSideOfst + weightB * altP->vsSideOfst;
        dest->vsSideOfstScaled = weightA * srcA->vsSideOfstScaled + weightB * altP->vsSideOfstScaled;
        dest->sideOfst = weightA * srcA->sideOfst + weightB * altP->sideOfst;
        dest->sideOfstScaled = weightA * srcA->sideOfstScaled + weightB * altP->sideOfstScaled;
        dest->upOfst = weightA * srcA->upOfst + weightB * altP->upOfst;
        dest->upOfstScaled = weightA * srcA->upOfstScaled + weightB * altP->upOfstScaled;
        dest->baseDistToLookAt = weightA * srcA->baseDistToLookAt + weightB * altP->filterBaseDistToLookAt;
        dest->warpRiseMinX = weightA * srcA->warpRiseMinX + weightB * altP->warpRiseMinX;
        dest->warpRiseMinY = weightA * srcA->warpRiseMinY + weightB * altP->warpRiseMinY;
        dest->warpRiseMinZ = weightA * srcA->warpRiseMinZ + weightB * altP->warpRiseMinZ;
        dest->warpRiseDivisorX = weightA * srcA->warpRiseDivisorX + weightB * altP->warpRiseDivisorX;
        dest->warpRiseDivisorY = weightA * srcA->warpRiseDivisorY + weightB * altP->warpRiseDivisorY;
        dest->warpRiseDivisorZ = weightA * srcA->warpRiseDivisorZ + weightB * altP->warpRiseDivisorZ;
        dest->viewAngle = weightA * srcA->viewAngle + weightB * altP->viewAngle;
        dest->zoomScale = weightA * srcA->zoomScale + weightB * altP->zoomScale;
    }
}

}  // namespace camera

// Exact port of blendModeCommonCameraParam (RETAIL GAMECORE 0x401EF948)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401D19A0 -- retail mode-common record (0x194 bytes): fields moved, removed and re-conditioned
// UPGRADED: mods -- blendModeCommonCameraParam is hookable
// UNRECOVERABLE: PS2 EABI draws GPR and FP arguments from independent pools. Choice: three
// pointers then the two floats, matching the parent copyRegionsDispatch and the siblings.
inline void blendModeCommonCameraParam(uint8_t* dest, uint8_t* srcA, uint8_t* srcB, float weightA, float weightB) {
    AOM_MOD_HOOK(blendModeCommonCameraParam, dest, srcA, srcB, weightA, weightB);
    SCameraModeCommonParam* const destP = reinterpret_cast<SCameraModeCommonParam*>(dest);
    const SCameraModeCommonParam* const srcAP = reinterpret_cast<const SCameraModeCommonParam*>(srcA);
    const SCameraModeCommonParam* const srcBP = reinterpret_cast<const SCameraModeCommonParam*>(srcB);

    if (0.0f < srcAP->targetOfstSpringK1 && 0.0f < srcBP->targetOfstSpringK1) {
        destP->targetOfstSpringK1 = weightA * srcAP->targetOfstSpringK1 + weightB * srcBP->targetOfstSpringK1;
    }
    if (0.0f < srcAP->targetOfstSpringK2 && 0.0f < srcBP->targetOfstSpringK2) {
        destP->targetOfstSpringK2 = weightA * srcAP->targetOfstSpringK2 + weightB * srcBP->targetOfstSpringK2;
    }
    if (0.0f < srcAP->targetOfstMaxSpeed1 && 0.0f < srcBP->targetOfstMaxSpeed1) {
        destP->targetOfstMaxSpeed1 = weightA * srcAP->targetOfstMaxSpeed1 + weightB * srcBP->targetOfstMaxSpeed1;
    }
    destP->targetOfstSideSpringScale =
        weightA * srcAP->targetOfstSideSpringScale + weightB * srcBP->targetOfstSideSpringScale;
    destP->vsOfstMinAngleDeg = weightA * srcAP->vsOfstMinAngleDeg + weightB * srcBP->vsOfstMinAngleDeg;
    destP->vsOfstBlendStartDeg = weightA * srcAP->vsOfstBlendStartDeg + weightB * srcBP->vsOfstBlendStartDeg;
    destP->vsOfstBlendRangeDeg = weightA * srcAP->vsOfstBlendRangeDeg + weightB * srcBP->vsOfstBlendRangeDeg;
    destP->vsOfstNearRatio = weightA * srcAP->vsOfstNearRatio + weightB * srcBP->vsOfstNearRatio;
    if (0.0f < srcAP->offsetLimitX && 0.0f < srcBP->offsetLimitX) {
        destP->offsetLimitX = weightA * srcAP->offsetLimitX + weightB * srcBP->offsetLimitX;
    }
    if (0.0f < srcAP->offsetLimitY && 0.0f < srcBP->offsetLimitY) {
        destP->offsetLimitY = weightA * srcAP->offsetLimitY + weightB * srcBP->offsetLimitY;
    }
    destP->vsSideOfst = weightA * srcAP->vsSideOfst + weightB * srcBP->vsSideOfst;
    destP->vsSideOfstScaled = weightA * srcAP->vsSideOfstScaled + weightB * srcBP->vsSideOfstScaled;
    destP->sideOfst = weightA * srcAP->sideOfst + weightB * srcBP->sideOfst;
    destP->sideOfstScaled = weightA * srcAP->sideOfstScaled + weightB * srcBP->sideOfstScaled;
    destP->upOfst = weightA * srcAP->upOfst + weightB * srcBP->upOfst;
    destP->upOfstScaled = weightA * srcAP->upOfstScaled + weightB * srcBP->upOfstScaled;
    destP->followTargetSpringK = weightA * srcAP->followTargetSpringK + weightB * srcBP->followTargetSpringK;
    destP->followYawWeight = weightA * srcAP->followYawWeight + weightB * srcBP->followYawWeight;
    destP->followYawDirScale = weightA * srcAP->followYawDirScale + weightB * srcBP->followYawDirScale;
    if (0.0f < srcAP->targetAngleMinDeg && 0.0f < srcBP->targetAngleMinDeg) {
        destP->targetAngleMinDeg = weightA * srcAP->targetAngleMinDeg + weightB * srcBP->targetAngleMinDeg;
    }
    if (0.0f < srcAP->targetAngleMaxDeg && 0.0f < srcBP->targetAngleMaxDeg) {
        destP->targetAngleMaxDeg = weightA * srcAP->targetAngleMaxDeg + weightB * srcBP->targetAngleMaxDeg;
    }
    destP->targetYawOffsetMaxDeg = weightA * srcAP->targetYawOffsetMaxDeg + weightB * srcBP->targetYawOffsetMaxDeg;
    if (0.0f < srcAP->followYawRegionWidthDeg && 0.0f < srcBP->followYawRegionWidthDeg) {
        destP->followYawRegionWidthDeg =
            weightA * srcAP->followYawRegionWidthDeg + weightB * srcBP->followYawRegionWidthDeg;
    }
    destP->followPitchWeight = weightA * srcAP->followPitchWeight + weightB * srcBP->followPitchWeight;
    destP->followPitchUpperLimit = weightA * srcAP->followPitchUpperLimit + weightB * srcBP->followPitchUpperLimit;
    destP->followPitchLowerLimit = weightA * srcAP->followPitchLowerLimit + weightB * srcBP->followPitchLowerLimit;
    destP->targetPitchMaxUp = weightA * srcAP->targetPitchMaxUp + weightB * srcBP->targetPitchMaxUp;
    destP->targetPitchMaxDown = weightA * srcAP->targetPitchMaxDown + weightB * srcBP->targetPitchMaxDown;
    if (0.0f < srcAP->defaultYawInterpSpeed && 0.0f < srcBP->defaultYawInterpSpeed) {
        destP->defaultYawInterpSpeed = weightA * srcAP->defaultYawInterpSpeed + weightB * srcBP->defaultYawInterpSpeed;
    }
    if (0.0f < srcAP->defaultYawInterpMaxAngle && 0.0f < srcBP->defaultYawInterpMaxAngle) {
        destP->defaultYawInterpMaxAngle =
            weightA * srcAP->defaultYawInterpMaxAngle + weightB * srcBP->defaultYawInterpMaxAngle;
    }
    if (0.0f < srcAP->defaultPitchInterpSpeed && 0.0f < srcBP->defaultPitchInterpSpeed) {
        destP->defaultPitchInterpSpeed =
            weightA * srcAP->defaultPitchInterpSpeed + weightB * srcBP->defaultPitchInterpSpeed;
    }
    if (0.0f < srcAP->defaultPitchInterpMaxAngle && 0.0f < srcBP->defaultPitchInterpMaxAngle) {
        destP->defaultPitchInterpMaxAngle =
            weightA * srcAP->defaultPitchInterpMaxAngle + weightB * srcBP->defaultPitchInterpMaxAngle;
    }
    if (0.0f < srcAP->slopePitchSpringKA && 0.0f < srcBP->slopePitchSpringKA) {
        destP->slopePitchSpringKA = weightA * srcAP->slopePitchSpringKA + weightB * srcBP->slopePitchSpringKA;
    }
    if (0.0f < srcAP->slopePitchSpringKB && 0.0f < srcBP->slopePitchSpringKB) {
        destP->slopePitchSpringKB = weightA * srcAP->slopePitchSpringKB + weightB * srcBP->slopePitchSpringKB;
    }
    if (0.0f < srcAP->slopePitchSpringMaxSpeedA && 0.0f < srcBP->slopePitchSpringMaxSpeedA) {
        destP->slopePitchSpringMaxSpeedA =
            weightA * srcAP->slopePitchSpringMaxSpeedA + weightB * srcBP->slopePitchSpringMaxSpeedA;
    }
    destP->slopePitchMaxDeg = weightA * srcAP->slopePitchMaxDeg + weightB * srcBP->slopePitchMaxDeg;
    destP->slopePitchMinDeg = weightA * srcAP->slopePitchMinDeg + weightB * srcBP->slopePitchMinDeg;
    destP->slopeAngleThresholdDeg = weightA * srcAP->slopeAngleThresholdDeg + weightB * srcBP->slopeAngleThresholdDeg;
    destP->slopeRateUp = weightA * srcAP->slopeRateUp + weightB * srcBP->slopeRateUp;
    destP->slopeRateDown = weightA * srcAP->slopeRateDown + weightB * srcBP->slopeRateDown;
    destP->slopeSnapStepDeg = weightA * srcAP->slopeSnapStepDeg + weightB * srcBP->slopeSnapStepDeg;
    destP->riseAngleThresholdDeg = weightA * srcAP->riseAngleThresholdDeg + weightB * srcBP->riseAngleThresholdDeg;
    destP->riseAngleScale = weightA * srcAP->riseAngleScale + weightB * srcBP->riseAngleScale;
    destP->riseSnapStepDeg = weightA * srcAP->riseSnapStepDeg + weightB * srcBP->riseSnapStepDeg;
    destP->riseReach = weightA * srcAP->riseReach + weightB * srcBP->riseReach;
    destP->riseNearDistance = weightA * srcAP->riseNearDistance + weightB * srcBP->riseNearDistance;
    if (0.0f < srcAP->warpRiseSpringK1 && 0.0f < srcBP->warpRiseSpringK1) {
        destP->warpRiseSpringK1 = weightA * srcAP->warpRiseSpringK1 + weightB * srcBP->warpRiseSpringK1;
    }
    if (0.0f < srcAP->warpRiseSpringK2 && 0.0f < srcBP->warpRiseSpringK2) {
        destP->warpRiseSpringK2 = weightA * srcAP->warpRiseSpringK2 + weightB * srcBP->warpRiseSpringK2;
    }
    if (0.0f < srcAP->warpRiseMaxSpeed1 && 0.0f < srcBP->warpRiseMaxSpeed1) {
        destP->warpRiseMaxSpeed1 = weightA * srcAP->warpRiseMaxSpeed1 + weightB * srcBP->warpRiseMaxSpeed1;
    }
    destP->warpRiseMinX = weightA * srcAP->warpRiseMinX + weightB * srcBP->warpRiseMinX;
    destP->warpRiseMinY = weightA * srcAP->warpRiseMinY + weightB * srcBP->warpRiseMinY;
    destP->warpRiseMinZ = weightA * srcAP->warpRiseMinZ + weightB * srcBP->warpRiseMinZ;
    destP->warpRiseDivisorX = weightA * srcAP->warpRiseDivisorX + weightB * srcBP->warpRiseDivisorX;
    destP->warpRiseDivisorY = weightA * srcAP->warpRiseDivisorY + weightB * srcBP->warpRiseDivisorY;
    destP->warpRiseDivisorZ = weightA * srcAP->warpRiseDivisorZ + weightB * srcBP->warpRiseDivisorZ;
    if (0.0f < srcAP->distSpringK1 && 0.0f < srcBP->distSpringK1) {
        destP->distSpringK1 = weightA * srcAP->distSpringK1 + weightB * srcBP->distSpringK1;
    }
    if (0.0f < srcAP->distSpringK2 && 0.0f < srcBP->distSpringK2) {
        destP->distSpringK2 = weightA * srcAP->distSpringK2 + weightB * srcBP->distSpringK2;
    }
    if (0.0f < srcAP->distMaxSpeed1 && 0.0f < srcBP->distMaxSpeed1) {
        destP->distMaxSpeed1 = weightA * srcAP->distMaxSpeed1 + weightB * srcBP->distMaxSpeed1;
    }
    if (srcBP->baseDistToLookAtMode == 1) {
        destP->filterBaseDistToLookAt = srcAP->filterBaseDistToLookAt;
    } else {
        destP->filterBaseDistToLookAt =
            weightA * srcAP->filterBaseDistToLookAt + weightB * srcBP->filterBaseDistToLookAt;
    }
    if (0.0f < srcAP->viewAngleSpringK1 && 0.0f < srcBP->viewAngleSpringK1) {
        destP->viewAngleSpringK1 = weightA * srcAP->viewAngleSpringK1 + weightB * srcBP->viewAngleSpringK1;
    }
    if (0.0f < srcAP->viewAngleSpringK2 && 0.0f < srcBP->viewAngleSpringK2) {
        destP->viewAngleSpringK2 = weightA * srcAP->viewAngleSpringK2 + weightB * srcBP->viewAngleSpringK2;
    }
    if (0.0f < srcAP->viewAngleMaxSpeed1 && 0.0f < srcBP->viewAngleMaxSpeed1) {
        destP->viewAngleMaxSpeed1 = weightA * srcAP->viewAngleMaxSpeed1 + weightB * srcBP->viewAngleMaxSpeed1;
    }
    destP->viewAngle = weightA * srcAP->viewAngle + weightB * srcBP->viewAngle;
    destP->zoomScale = weightA * srcAP->zoomScale + weightB * srcBP->zoomScale;
    destP->targetRollScale = weightA * srcAP->targetRollScale + weightB * srcBP->targetRollScale;
    if (0.0f < srcAP->rollSpringK1 && 0.0f < srcBP->rollSpringK1) {
        destP->rollSpringK1 = weightA * srcAP->rollSpringK1 + weightB * srcBP->rollSpringK1;
    }
    if (0.0f < srcAP->rollSpringK2 && 0.0f < srcBP->rollSpringK2) {
        destP->rollSpringK2 = weightA * srcAP->rollSpringK2 + weightB * srcBP->rollSpringK2;
    }
    if (0.0f < srcAP->rollMaxSpeed1 && 0.0f < srcBP->rollMaxSpeed1) {
        destP->rollMaxSpeed1 = weightA * srcAP->rollMaxSpeed1 + weightB * srcBP->rollMaxSpeed1;
    }
    if (0.0f < srcAP->timeScaleSpringK1 && 0.0f < srcBP->timeScaleSpringK1) {
        destP->timeScaleSpringK1 = weightA * srcAP->timeScaleSpringK1 + weightB * srcBP->timeScaleSpringK1;
    }
    if (0.0f < srcAP->timeScaleSpringK2 && 0.0f < srcBP->timeScaleSpringK2) {
        destP->timeScaleSpringK2 = weightA * srcAP->timeScaleSpringK2 + weightB * srcBP->timeScaleSpringK2;
    }
    if (0.0f < srcAP->timeScaleMaxSpeed1 && 0.0f < srcBP->timeScaleMaxSpeed1) {
        destP->timeScaleMaxSpeed1 = weightA * srcAP->timeScaleMaxSpeed1 + weightB * srcBP->timeScaleMaxSpeed1;
    }
    destP->timeScaleRatio = weightA * srcAP->timeScaleRatio + weightB * srcBP->timeScaleRatio;
}

}  // namespace gamecore
