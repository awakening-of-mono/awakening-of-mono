#pragma once

#include "../../debug/debug_hooks_backend.h"
#include "../kernel_decls.h"
#include "../render/render_backend.h"
#include "ios_pad_data_struct.h"
#include "pad_sys_record_struct.h"
#include "shock_request_struct.h"
#include <bgfx/bgfx.h>
#include <algorithm>
#include <cstdlib>

namespace kernel {

// Exact port of Init_Controler (PREVIEW KERNEL 0x400075A0):
// UPGRADED: mods -- Init_Controler is hookable
inline void Init_Controler(void* pad) {
    AOM_MOD_HOOK(Init_Controler, pad);
    std::int16_t* p = static_cast<std::int16_t*>(pad);
    p[0] = 0;
    p[1] = 0;
}

// Exact port of Init_Player (PREVIEW KERNEL 0x40007560).  PORTED 2026-09-01 (KERNEL skip second pass).
// UPGRADED: mods -- Init_Player is hookable
inline void Init_Player(void* pad) {
    AOM_MOD_HOOK(Init_Player, pad);
    std::int32_t* rec = static_cast<std::int32_t*>(pad);
    rec[0] = 0;  // 4000757c
    rec[1] = static_cast<std::int32_t>(
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::kernel::shockPoolAlloc));  // 40007584
    rec[3] = static_cast<std::int32_t>(cell::kernel::shockNodePoolHeader);                        // 40007594
    rec[2] = static_cast<std::int32_t>(
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::kernel::shockPoolFree));  // 4000759c
}

// Exact port of Init_Shock (PREVIEW KERNEL 0x40007468). No calls -- it builds two shock registries in
// UPGRADED: mods -- Init_Shock is hookable
inline void Init_Shock() {
    AOM_MOD_HOOK(Init_Shock);
    // --- block 1: the published voice-set registry ---
    ShockVoiceSetRegistry* const regA =
        ::kernel::ps2mem::ps2ptr<ShockVoiceSetRegistry>(cell::kernel::shockVoiceSetRegistryHeader);
    std::int32_t* arrA =
        ::kernel::ps2mem::ps2ptr<std::int32_t>(static_cast<std::uint32_t>(cell::kernel::shockVoiceSetSlots));
    regA->slots = cell::kernel::shockVoiceSetSlots;  // sw v1,4(a1)
    regA->capacity = 2;
    reinterpret_cast<std::int32_t&>(shockVoiceSetRegistry()) =
        static_cast<std::int32_t>(cell::kernel::shockVoiceSetRegistryHeader);  // publish the registry
    for (int i = 0; i < 2; ++i) {
        arrA[i] = 0;
    }
    regA->decodeHook = 0;

    // --- block 2: a second registry, 16 entries of 64 bytes, not published ---
    std::int32_t* regB = &shockNodePoolHeader();
    std::uint8_t* arrB =
        ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(cell::kernel::shockNodePool));
    regB[0] = 16;  // capacity
    regB[1] = static_cast<std::int32_t>(cell::kernel::shockNodePool);
    for (int i = 0; i < 16; ++i) {
        arrB[i * 64] = 0;  // sb zero,0(a0); a0 += 64
    }
}

// Exact port of Init_ShockVoiceSet (PREVIEW KERNEL 0x40007430). Fourteen instructions, no calls, no
// UPGRADED: mods -- Init_ShockVoiceSet is hookable
inline void Init_ShockVoiceSet(void* vset, const void* buf) {
    AOM_MOD_HOOK(Init_ShockVoiceSet, vset, buf);
    std::int32_t* dst = static_cast<std::int32_t*>(vset);
    const std::uint8_t* src = static_cast<const std::uint8_t*>(buf);
    const ShockVoiceSetFile* const file = reinterpret_cast<const ShockVoiceSetFile*>(src);
    const std::uint32_t base = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(src));
    dst[0] = static_cast<std::int32_t>(base);
    dst[3] = static_cast<std::int32_t>(base + file->entryTableOffset * 4u);
    dst[1] = static_cast<std::int32_t>(base + file->flagsTableOffset * 4u);
    dst[2] = static_cast<std::int32_t>(base + file->levelTableOffset * 4u);
}

inline void iosPadEntryTickFunc(void* func) {
    *::kernel::ps2mem::ps2ptr<void*>(static_cast<std::uint32_t>(cell::kernel::padTickHook)) = func;
}

// Exact port of iosPadGetXZInputL (PREVIEW KERNEL 0x40005870)
// frameless
// UPGRADED: mods -- iosPadGetXZInputL is hookable
inline void iosPadGetXZInputL(float* out, const void* padData) {
    AOM_MOD_HOOK(iosPadGetXZInputL, out, padData);
    const IosPadData* const rec = static_cast<const IosPadData*>(padData);
    constexpr float SCALE = 0x1.0101p-7f;  // 0x3C008080
    constexpr float ONE = 1.0f;            // 0x3F800000
    constexpr float DZ = 0x1.47ae1p-3f;    // 0x3E23D708
    constexpr float K = 0x1.999998p-2f;    // 0x3ECCCCCC
    // The binary reloads the +4 cell it zeroed at 40005890 wherever a 0.0f is needed
    // (400058dc, 40005920); the literal below is that same value.

    out[1] = 0.0f;                                                      // 40005890 sw zero,4(a0)
    const float x = static_cast<float>(rec->leftStickX) * SCALE - ONE;  // 40005870..58a4
    out[0] = x;                                                         // 400058a8
    float lenSq = x * x;                                                // 400058ac
    out[3] = 0.0f;                                                      // 400058b4 sw zero,12(a0)
    const float z = static_cast<float>(rec->leftStickY) * SCALE - ONE;  // 400058b0..58c4
    lenSq += z * z;                                                     // 400058c8/58cc
    out[2] = z;                                                         // 400058d8 (delay slot, always)
    if (lenSq < DZ) {                                                   // 400058d0/58d4
        out[0] = 0.0f;                                                  // 400058dc/58e0
        out[2] = 0.0f;                                                  // 400058e8
        return;
    }
    const float len = ::vu0::ps2_sqrt(lenSq);    // 400058f0
    const float inv = ::vu0::ps2_div(ONE, len);  // 400058fc
    const float nz = z * inv;                    // 40005904
    const float nx = x * inv;                    // 4000590c (delay slot, always)
    if (ONE < len) {                             // 40005900/5908
        out[2] = nz;                             // 40005910
        out[0] = nx;                             // 40005918
        return;
    }
    const float ax = (nx < 0.0f) ? -nx : nx;  // 40005924..5930
    const float az = (nz < 0.0f) ? -nz : nz;  // 40005934..5940
    const float tz = az * K;                  // 40005954
    const float tx = ax * K;                  // 4000595c (delay slot, always)

    const float absX = (x < 0.0f) ? -x : x;  // 40005944/5960
    float ox;
    if (absX < tx) {  // 40005964/5970/5974
        ox = 0.0f;    // 400059d0 mtc1 zero,f1
    } else {
        const float sgnX = (x < 0.0f) ? -1.0f : 1.0f;                 // 40005990 + 40005988/59a8
        ox = sgnX * ((absX - tx) * (::vu0::ps2_div(ax, (ax - tx))));  // 40005980/599c/59b8..59cc
    }
    out[0] = ox;  // 400059e4 (delay slot, always)

    const float rz = out[2];                    // 400059d4 lwc1 f2,8(a0)
    const float absZ = (rz < 0.0f) ? -rz : rz;  // 400059dc/59e8
    if (absZ < tz) {                            // 400059ec/59f8/59fc
        out[2] = 0.0f;                          // 40005a58 -> 400058e4/58e8
    } else {
        const float sgnZ = (rz < 0.0f) ? -1.0f : 1.0f;                    // 40005a14 + 40005a0c/5a2c
        out[2] = sgnZ * ((absZ - tz) * (::vu0::ps2_div(az, (az - tz))));  // 40005a08/5a20/5a3c..5a54
    }
}

// Exact port of iosPadGetXZInputLwithThreshold (PREVIEW KERNEL 0x40005A68)
// iosPadGetXZInputL word for word, except the radial deadzone is thresh^2 (40005a6c
// `mul.s f3,f12,f12`) and the soft-tail factor K is thresh (40005b38/b40).
// UPGRADED: mods -- iosPadGetXZInputLwithThreshold is hookable
inline void iosPadGetXZInputLwithThreshold(float* out, const void* padData, float thresh) {
    AOM_MOD_HOOK(iosPadGetXZInputLwithThreshold, out, padData, thresh);
    const IosPadData* const rec = static_cast<const IosPadData*>(padData);
    constexpr float SCALE = 0x1.0101p-7f;  // 0x3C008080
    constexpr float ONE = 1.0f;            // 0x3F800000

    const float dz = thresh * thresh;                                   // 40005a6c
    out[1] = 0.0f;                                                      // 40005a8c sw zero,4(a0)
    const float x = static_cast<float>(rec->leftStickX) * SCALE - ONE;  // 40005a68..5a94
    out[0] = x;                                                         // 40005a98
    float lenSq = x * x;                                                // 40005a9c
    out[3] = 0.0f;                                                      // 40005aa4 sw zero,12(a0)
    const float z = static_cast<float>(rec->leftStickY) * SCALE - ONE;  // 40005aa0..5ab4
    lenSq += z * z;                                                     // 40005ab8/5abc
    out[2] = z;                                                         // 40005ac8 (delay slot, always)
    if (lenSq < dz) {                                                   // 40005ac0/5ac4
        out[0] = 0.0f;                                                  // 40005acc/5ad0
        out[2] = 0.0f;                                                  // 40005ad8
        return;
    }
    const float len = ::vu0::ps2_sqrt(lenSq);    // 40005ae0
    const float inv = ::vu0::ps2_div(ONE, len);  // 40005aec
    const float nz = z * inv;                    // 40005af4
    const float nx = x * inv;                    // 40005afc (delay slot, always)
    if (ONE < len) {                             // 40005af0/5af8
        out[2] = nz;                             // 40005b00
        out[0] = nx;                             // 40005b08
        return;
    }
    const float ax = (nx < 0.0f) ? -nx : nx;  // 40005b14..5b20
    const float az = (nz < 0.0f) ? -nz : nz;  // 40005b24..5b30
    const float tz = thresh * az;             // 40005b38
    const float tx = thresh * ax;             // 40005b40 (delay slot, always)

    const float absX = (x < 0.0f) ? -x : x;  // 40005b34/5b44
    float ox;
    if (absX < tx) {  // 40005b48/5b58/5b5c
        ox = 0.0f;    // 40005bb8
    } else {
        const float sgnX = (x < 0.0f) ? -1.0f : 1.0f;                 // 40005b70..5b98
        ox = sgnX * ((absX - tx) * (::vu0::ps2_div(ax, (ax - tx))));  // 40005b68/5b84/5ba4..5bb4
    }
    out[0] = ox;  // 40005bcc (delay slot, always)

    const float rz = out[2];                    // 40005bbc
    const float absZ = (rz < 0.0f) ? -rz : rz;  // 40005bc4/5bd0
    if (absZ < tz) {                            // 40005bd4/5be0/5be4
        out[2] = 0.0f;                          // 40005c40 -> 40005ad4/5ad8
    } else {
        const float sgnZ = (rz < 0.0f) ? -1.0f : 1.0f;                    // 40005bf4..5c18
        out[2] = sgnZ * ((absZ - tz) * (::vu0::ps2_div(az, (az - tz))));  // 40005bf0/5c08/5c28..5c3c
    }
}

// Exact port of iosPadGetXZInputLwithThresholdIndepAxis (PREVIEW KERNEL 0x40005C50)
// UPGRADED: mods -- iosPadGetXZInputLwithThresholdIndepAxis is hookable
// No radial deadzone and no clamp: each axis is thresholded on its own against f12.
inline void iosPadGetXZInputLwithThresholdIndepAxis(float* out, const void* padData, float thresh) {
    AOM_MOD_HOOK(iosPadGetXZInputLwithThresholdIndepAxis, out, padData, thresh);
    const IosPadData* const rec = static_cast<const IosPadData*>(padData);
    constexpr float SCALE = 0x1.0101p-7f;  // 0x3C008080
    constexpr float ONE = 1.0f;            // 0x3F800000

    out[1] = 0.0f;                                                      // 40005c70 sw zero,4(a0)
    const float x = static_cast<float>(rec->leftStickX) * SCALE - ONE;  // 40005c50..5c7c
    out[0] = x;                                                         // 40005c80
    out[3] = out[1];                                                    // 40005c74/5c8c
    const float z = static_cast<float>(rec->leftStickY) * SCALE - ONE;  // 40005c88..5c9c
    out[2] = z;                                                         // 40005ca4 (delay slot, always)

    const float scale = ::vu0::ps2_div(ONE, (ONE - thresh));  // 40005cd4/5cec
    const float absX = (x < 0.0f) ? -x : x;                   // 40005c84/5ca8
    float ox;
    if (absX < thresh) {  // 40005cac/5cb8/5cbc
        ox = 0.0f;        // 40005d20
    } else {
        const float sgnX = (x < 0.0f) ? -1.0f : 1.0f;  // 40005cdc/5cf0/5cf4
        ox = sgnX * ((absX - thresh) * scale);         // 40005d0c/5d10/5d14/5d1c
    }
    out[0] = ox;  // 40005d34 (delay slot, always)

    const float rz = out[2];                    // 40005d24
    const float absZ = (rz < 0.0f) ? -rz : rz;  // 40005d2c/5d38
    float oz;
    if (absZ < thresh) {  // 40005d3c/5d48/5d4c
        oz = 0.0f;        // 40005db0
    } else {
        const float sgnZ = (rz < 0.0f) ? -1.0f : 1.0f;  // 40005d68/5d7c/5d80
        oz = sgnZ * ((absZ - thresh) * scale);          // 40005d98/5da0/5da4/5dac
    }
    out[2] = oz;  // 40005db8 (delay slot)
}

// Exact port of iosPadGetXZInputR (PREVIEW KERNEL 0x40005DC0)
// frameless
// UPGRADED: mods -- iosPadGetXZInputR is hookable
inline void iosPadGetXZInputR(float* out, const void* padData) {
    AOM_MOD_HOOK(iosPadGetXZInputR, out, padData);
    const IosPadData* const rec = static_cast<const IosPadData*>(padData);
    constexpr float SCALE = 0x1.0101p-7f;  // 0x3C008080
    constexpr float ONE = 1.0f;            // 0x3F800000
    constexpr float DZ = 0x1.47ae1p-3f;    // 0x3E23D708
    constexpr float K = 0x1.999998p-2f;    // 0x3ECCCCCC
    // The binary reloads the +4 cell it zeroed at 40005de0 wherever a 0.0f is needed
    // (40005e2c, 40005e70); the literal below is that same value.

    out[1] = 0.0f;                                                       // 40005de0 sw zero,4(a0)
    const float x = static_cast<float>(rec->rightStickX) * SCALE - ONE;  // 40005dc0..df4
    out[0] = x;                                                          // 40005df8
    float lenSq = x * x;                                                 // 40005dfc
    out[3] = 0.0f;                                                       // 40005e04 sw zero,12(a0)
    const float z = static_cast<float>(rec->rightStickY) * SCALE - ONE;  // 40005e00..e14
    lenSq += z * z;                                                      // 40005e18/e1c
    out[2] = z;                                                          // 40005e28 (delay slot, always)
    if (lenSq < DZ) {                                                    // 40005e20/e24
        out[0] = 0.0f;                                                   // 40005e2c/e30
        out[2] = 0.0f;                                                   // 40005e38
        return;
    }
    const float len = ::vu0::ps2_sqrt(lenSq);    // 40005e40
    const float inv = ::vu0::ps2_div(ONE, len);  // 40005e4c
    const float nz = z * inv;                    // 40005e54
    const float nx = x * inv;                    // 40005e5c (delay slot, always)
    if (ONE < len) {                             // 40005e50/e58
        out[2] = nz;                             // 40005e60
        out[0] = nx;                             // 40005e68
        return;
    }
    const float ax = (nx < 0.0f) ? -nx : nx;  // 40005e74..e80
    const float az = (nz < 0.0f) ? -nz : nz;  // 40005e84..e90
    const float tz = az * K;                  // 40005ea4
    const float tx = ax * K;                  // 40005eac (delay slot, always)

    const float absX = (x < 0.0f) ? -x : x;  // 40005e94/eb0
    float ox;
    if (absX < tx) {  // 40005eb4/ec0/ec4
        ox = 0.0f;    // 40005f20 mtc1 zero,f1
    } else {
        const float sgnX = (x < 0.0f) ? -1.0f : 1.0f;                 // 40005ee0 + 40005ed8/ef8
        ox = sgnX * ((absX - tx) * (::vu0::ps2_div(ax, (ax - tx))));  // 40005ed0/eec/f08..f1c
    }
    out[0] = ox;  // 40005f34 (delay slot, always)

    const float rz = out[2];                    // 40005f24 lwc1 f2,8(a0)
    const float absZ = (rz < 0.0f) ? -rz : rz;  // 40005f2c/f38
    if (absZ < tz) {                            // 40005f3c/f48/f4c
        out[2] = 0.0f;                          // 40005fa8 -> 40005e34/e38
    } else {
        const float sgnZ = (rz < 0.0f) ? -1.0f : 1.0f;                    // 40005f64 + 40005f5c/f7c
        out[2] = sgnZ * ((absZ - tz) * (::vu0::ps2_div(az, (az - tz))));  // 40005f58/f70/f8c..fa4
    }
}

// Exact port of iosPadInit (PREVIEW KERNEL 0x400060E0)
// UPGRADED: mods -- iosPadInit is hookable
inline void iosPadInit() {
    AOM_MOD_HOOK(iosPadInit);
    Init_Shock();
    Shock_SetShockVoiceSet(0, reinterpret_cast<void*>(static_cast<std::uintptr_t>(ShockVoiceSetCommon())));
    IosPadData* const padData = ::kernel::ps2mem::ps2ptr<IosPadData>(cell::kernel::iosDefaultPadData);
    Init_Controler(&padData[0].motorRamp);
    Init_Controler(&padData[1].motorRamp);
    Init_Player(&padData[0].shockList);
    Init_Player(&padData[1].shockList);
}

// Exact port of iosPadRead (PREVIEW KERNEL 0x40005FC8)
// frameless
// UPGRADED: mods -- iosPadRead is hookable
inline void iosPadRead(int32_t padId, void* buf) {
    AOM_MOD_HOOK(iosPadRead, padId, buf);
    const IosPadData* const src = ::kernel::ps2mem::ps2ptr<IosPadData>(cell::kernel::iosDefaultPadData) + padId;
    std::memcpy(buf, src, sizeof(IosPadData));
}

inline void Shock_Decode(void* listHead, std::uint8_t* outOrFlags, std::uint8_t* outSum);
namespace ios {
inline void Shock_SetMotor(int motorA, int motorB, std::uint8_t* rampingState);
}

// Exact port of iosPadTickProc (PREVIEW KERNEL 0x40005688)
// UPGRADED: mods -- iosPadTickProc is hookable
inline void iosPadTickProc() {
    AOM_MOD_HOOK(iosPadTickProc);
    const float now = iosGetSecondFromTCount(  // 400056c4/d8
        static_cast<std::int64_t>(::kernel::platform::iosGetTCountExtension()));
    constexpr float kRepeatDelay = 0x1.999998p-2f;  // 0x3ECCCCCC
    constexpr float kRepeatRate = 0x1.47ae14p-4f;   // 0x3DA3D70A
    padSysTickProc();                               // 400056ec

    for (std::int32_t port = 0; port < 2; ++port) {
        IosPadData* const w = ::kernel::ps2mem::ps2ptr<IosPadData>(cell::kernel::iosDefaultPadData) + port;
        const std::uint8_t* const d = padSysGet(port, 0);  // 40005704
        const PadSysRecord* const rec = reinterpret_cast<const PadSysRecord*>(d);
        float* const deadline = w->repeatDeadline;

        const std::uint32_t old = w->held;
        w->prevHeld = old;  // 40005718
        w->repeat = 0;      // 4000572c
        const std::uint32_t v = (static_cast<std::uint32_t>(rec->buttons[0]) << 8) | rec->buttons[1];
        const std::uint32_t changed = v ^ old;
        w->pressed = changed & v;    // 40005744
        w->released = changed & ~v;  // 40005748
        w->held = v;                 // 4000574c

        for (std::int32_t i = 0; i < 16; ++i) {
            const std::uint32_t bit = 1u << i;
            if ((w->pressed & bit) != 0) {
                deadline[i] = now + kRepeatDelay;  // 4000576c/94
                w->repeat |= bit;
            } else if ((w->held & bit) != 0 && deadline[i] < now) {  // 40005770..88
                deadline[i] = now + kRepeatRate;                     // 40005790/94
                w->repeat |= bit;
            }
        }

        w->rightStickX = rec->sticks[0];                                // 400057bc
        w->rightStickY = rec->sticks[1];                                // 400057c8
        w->leftStickX = rec->sticks[2];                                 // 400057d0
        w->leftStickY = rec->sticks[3];                                 // 400057dc
        ::kernel::Shock_Decode(&w->shockList, &w->motorA, &w->motorB);  // 400057d8
        if (rec->state == 1) {                                          // 400057e0/e4
            ::kernel::ios::Shock_SetMotor(w->motorA, w->motorB,         // 400057fc
                                          reinterpret_cast<std::uint8_t*>(&w->motorRamp));
            padSysVibSetAcrParam(d, &w->actuatorParams);  // 40005808
        }
    }

    // 0x40005824 is `lw`, FOUR bytes; this load is eight, matching the 8-byte store in
    // iosPadEntryTickFunc -- narrowing one without the other is a frame-1 crash.
    void* f = *::kernel::ps2mem::ps2ptr<void*>(static_cast<std::uint32_t>(cell::kernel::padTickHook));
    if (f)
        reinterpret_cast<void (*)()>(f)();  // 40005830
}

}  // namespace kernel
