#pragma once

#include "../../kernel/math/vu0_intrinsics.h"
#include "../../manager/input/pad_manager_data.h"
#include <cstdint>
#include <cmath>
#include "../../manager/geometry/layout_class_struct.h"

namespace gamecore {

// Exact port of DebugGetGlobalDiffWith2ndController (PREVIEW GAMECORE 0x40101DE0)
// UPGRADED: mods -- DebugGetGlobalDiffWith2ndController is hookable
// a0 is the output vec4 handed on to GetMoveVectorOnWV; the return is controller 2's
// "button bit 1 held" flag (s3).
inline bool DebugGetGlobalDiffWith2ndController(uint8_t* outDiff) {
    AOM_MOD_HOOK(DebugGetGlobalDiffWith2ndController, outDiff);
    uint32_t cam = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(::gamecore::get_main_cameraman_camera_obj()));
    ::manager::LayoutClass* camLayout =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(cam)));  // 40101e04, s1

    // sp+32: GetMoveVectorOnWV's source quad.  0x40101e6c and 0x40101f98/fb4 store the
    // controller-2 value into its lane 1 (sp+36); the other lanes stay as memset.
    alignas(16) float src[4];
    std::memset(reinterpret_cast<uint8_t*>(src), 0, 0x10);  // 40101e1c

    // 40101e24/28: padManagerData; controller 2's block is at +0xF98.
    const ::manager::PadManagerChannel* const pad = ::manager::padManagerData();
    bool held = false;
    if ((pad[1].state.held & ::kernel::kIosPadR2) != 0) {                       // 40101e2c-34
        held = true;                                                            // 40101e40
        src[1] = static_cast<float>(pad[1].state.rightStickY) / 127.5f - 1.0f;  // 40101e3c-6c
    }

    // 40101e70-78: a1 = iosDefaultPadData (KERNEL 0x40032E60) + 0x78, port 2's record.
    alignas(16) float stick[4];  // sp+16
    iosPadGetXZInputL(stick, ::kernel::ps2mem::ps2ptr<const ::kernel::IosPadData>(cell::kernel::iosDefaultPadData) + 1);

    // 40101e80-ec4: sign-preserving square of x and z; y and w cleared.
    stick[0] = (stick[0] < 0.0f) ? stick[0] * -stick[0] : stick[0] * stick[0];
    stick[2] = (stick[2] < 0.0f) ? stick[2] * -stick[2] : stick[2] * stick[2];
    stick[3] = 0.0f;                                                     // 40101ec8
    stick[1] = 0.0f;                                                     // 40101ed0
    alignas(16) float in[4] = {stick[0], stick[1], stick[2], stick[3]};  // 40101ed8/e0 lq/sq -> sp+0

    // 40101ec0-f88: +-0.4 dead band, rescaled by 0x3FD55554 (1.6666665f).
    const float y = src[1];
    float r;
    if ((y < 0.0f) ? (-0.39999998f < y) : (y < 0.39999998f)) {
        r = 0.0f;  // 40101f88
    } else {
        const float sign = (y < 0.0f) ? -1.0f : 1.0f;
        const float d = (y < 0.0f) ? (-0.39999998f - y) : (y - 0.39999998f);
        r = sign * (d * 1.6666665f);  // 40101f7c/84
    }
    src[1] = r;                            // 40101f98
    src[1] = (r < 0.0f) ? r * -r : r * r;  // 40101f9c-fb4

    in[0] = -in[0];  // 40101fbc/cc
    ::manager::GetMoveVectorOnWV(
        1.0f, outDiff, reinterpret_cast<const uint8_t*>(in), reinterpret_cast<uint8_t*>(src),
        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(camLayout->nodeMatrices10.addr)));
    return held;
}

// Exact port of DebugGlobalMoveWith1stController (PREVIEW GAMECORE 0x40101FF8):
// UPGRADED: mods -- DebugGlobalMoveWith1stController is hookable
inline uint32_t DebugGlobalMoveWith1stController(float* outPos, const float* pos) {
    AOM_MOD_HOOK(DebugGlobalMoveWith1stController, outPos, pos);
    ::manager::LayoutClass* camLayout;
    uint32_t camObj;
    float absComp;
    uint8_t stickXZ[16];
    float stickR[4];
    bool inDeadZone;
    float vertInput;
    uint8_t moveVec[16];
    uint8_t vertical[16];
    // VU operands (128-bit) — synthesized by vu0_intrinsics
    float vu5[4], vu6[4], vu5b[4], vu6b[4];

    // Same handle narrowing as DebugGetGlobalDiffWith2ndController above -- see the note there.
    camObj = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(::gamecore::get_main_cameraman_camera_obj()));
    camLayout = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(static_cast<std::uint32_t>(reinterpret_cast<uintptr_t>(
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(camObj))))));

    // Middle argument is the FILL VALUE, not a source pointer (see the deleted-block note).
    std::memset(stickXZ, 0, 0x10);
    std::memset(vertical, 0, 0x10);

    // 40102050-58: a1 = iosDefaultPadData (KERNEL 0x40032E60), port 1's record.
    iosPadGetXZInputR(stickR, ::kernel::ps2mem::ps2ptr<const ::kernel::IosPadData>(cell::kernel::iosDefaultPadData));

    // Square x component with sign preserved
    absComp = stickR[0];
    if (stickR[0] < 0.0f) {
        absComp = -stickR[0];
    }
    stickR[0] = absComp * stickR[0];

    // Square z component with sign preserved
    absComp = stickR[2];
    if (stickR[2] < 0.0f) {
        absComp = -stickR[2];
    }
    stickR[2] = absComp * stickR[2];

    stickR[3] = 0.0f;
    stickR[1] = 0.0f;

    // VU0 SIMD: vf5 = load(stickXZ), vf6 = {stickR[0], 0, stickR[2], 0}
    // vf6 = vf5 + vf6 (vadd.xyz), store back to stickXZ
    memcpy(vu5, stickXZ, 16);
    vu6[0] = stickR[0];
    vu6[1] = 0.0f;
    vu6[2] = stickR[2];
    vu6[3] = 0.0f;
    vu6[0] = vu5[0] + vu6[0];
    vu6[1] = vu5[1] + vu6[1];
    vu6[2] = vu5[2] + vu6[2];
    vu6[3] = vu5[3] + vu6[3];
    memcpy(stickXZ, vu6, 16);

    vertInput = *reinterpret_cast<float*>(vertical);

    // Dead zone at ±0.4 with non-linear response (same pattern)
    if (vertInput < 0.0f) {
        inDeadZone = -0.39999998f < vertInput;
    } else {
        inDeadZone = vertInput < 0.39999998f;
    }
    float vertResponse;
    if (inDeadZone) {
        vertResponse = 0.0f;
    } else {
        vertResponse = -1.0f;
        if (0.0f <= vertInput) {
            vertResponse = 1.0f;
            vertInput = vertInput - 0.39999998f;
        } else {
            vertInput = -0.39999998f - vertInput;
        }
        vertResponse = vertResponse * vertInput * 1.6666665f;
    }

    vertInput = vertResponse;
    if (vertResponse < 0.0f) {
        vertInput = -vertResponse;
    }
    vertInput = vertInput * vertResponse;

    // Negate the x component of the combined vector
    *reinterpret_cast<float*>(stickXZ) = -*reinterpret_cast<float*>(stickXZ);

    ::manager::GetMoveVectorOnWV(
        GetGameAnimeTimeScaleRatio() * 30.0f, moveVec, stickXZ, vertical,
        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(camLayout->nodeMatrices10.addr)));

    // VU0 SIMD: result = pos + moveVec
    memcpy(vu5b, moveVec, 16);
    memcpy(vu6b, pos, 16);
    vu5b[0] = vu6b[0] + vu5b[0];
    vu5b[1] = vu6b[1] + vu5b[1];
    vu5b[2] = vu6b[2] + vu5b[2];
    vu5b[3] = vu6b[3] + vu5b[3];
    memcpy(outPos, vu5b, 16);

    return 0;
}

// Exact port of DebugGlobalMoveWith2ndController (PREVIEW GAMECORE 0x40106A48)
// UPGRADED: mods -- DebugGlobalMoveWith2ndController is hookable
// The scale is NOT a parameter: 40106a6c `lwc1 f0,-28304(v1)` relocates to gcGlobalVar+0x170
// = 0x40209170.  The delta is NOT a parameter either -- 40106a60 `jal 0x40101de0` fills a
// stack quadword with it.  Two arguments, a0 and a1.
inline void DebugGlobalMoveWith2ndController(float* outPos, const float* currentPos) {
    AOM_MOD_HOOK(DebugGlobalMoveWith2ndController, outPos, currentPos);
    using namespace vu0;
    alignas(16) std::uint8_t delta[16];
    DebugGetGlobalDiffWith2ndController(delta);  // 40106a60, a0 = sp
    const float scale = gcGlobal()->systemDelta * 30.0f;
    vec4f d = load(delta);
    d.x *= scale;
    d.y *= scale;
    d.z *= scale;  // 40106a88 vmulbc.xyz.x, w untouched
    vec4f p = load(currentPos);
    p.x += d.x;
    p.y += d.y;
    p.z += d.z;        // 40106a98 vadd.xyz -- w comes from
    store(outPos, p);  // currentPos, it is NOT computed
}

}  // namespace gamecore
