#pragma once
#include "../manager_cells_scalar.h"

#include <cstdint>
#include <cmath>
#include <cstring>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/kernel.h"  // kernel::iosMakeLightColorMatrix / iosMakeNormalLightMatrix
#include "world_layout_struct.h"

#ifndef MAX_LIGHTS
constexpr int MAX_LIGHTS = 3;
#endif

namespace manager {
extern int32_t debugLineCurAttribute;  // defined src/link/link_globals.cpp

// Exact port of getSpecularity (PREVIEW MANAGER 0x40216458): `lui v0,%hi / jr ra / addiu v0,%lo`.
// UPGRADED: mods -- getSpecularity is hookable
inline int32_t* getSpecularity() {
    AOM_MOD_HOOK(getSpecularity);
    return reinterpret_cast<int32_t*>(&::specularity());
}

// Exact port of setSpecularity (PREVIEW MANAGER 0x40216468)
// UPGRADED: mods -- setSpecularity is hookable
inline void setSpecularity(float val) {
    AOM_MOD_HOOK(setSpecularity, val);
    *getSpecularity() = *reinterpret_cast<int32_t*>(&val);
}

constexpr uintptr_t kLightDir0 = cell::manager::lightDir0;  // .bss+0xd70
constexpr uintptr_t kLightDir1 = cell::manager::lightDir1;  // .bss+0xd80
constexpr uintptr_t kLightDir2 = cell::manager::lightDir2;  // .bss+0xd90
// MANAGER .data 0x4030f680, anonymous (sect6 symBase 0x40309a80 + addend 0x5c00).
inline constexpr float lightBaseDirection[4] = {0.0f, 0.0f, -1.0f, 0.0f};
// Exact port of rotLightVector (PREVIEW MANAGER 0x40216668)
// UPGRADED: mods -- rotLightVector is hookable
inline void rotLightVector(int32_t lightIndex, const float* angles) {
    AOM_MOD_HOOK(rotLightVector, lightIndex, angles);
    // 40066680: the matrix is built unconditionally; the index dispatch comes after.
    ::kernel::iosUnitCurrentMatrix();
    constexpr float K = 0x1.1df46ap-6f;                // f20 = 0x3C8EFA35 (pi/180)
    ::kernel::iosRotCurrentMatrixY(angles[0] * K);     // 40066694 lwc1 f12,0(s0)
    ::kernel::iosRotCurrentMatrixX((-angles[1]) * K);  // 400666a0/a4 lwc1 f12,4(s0); neg.s
    ::kernel::iosRotCurrentMatrixZ(angles[2] * K);     // 400666b0 lwc1 f12,8(s0)

    float* dst = nullptr;
    if (lightIndex == 1) {
        dst = reinterpret_cast<float*>(kLightDir1);
    }  // 400666d0 beq s1,1
    else if (lightIndex < 2) {  // 400666d4 slti v1,s1,2
        if (lightIndex == 0) {
            dst = reinterpret_cast<float*>(kLightDir0);
        }  // 400666e0 beq s1,zero
    } else if (lightIndex == 2) {
        dst = reinterpret_cast<float*>(kLightDir2);
    }  // 400666f0 beq s1,2
    if (dst == nullptr)
        return;  // 40066768 epilogue, no store

    ::kernel::iosApplyCurrentMatrix(dst, lightBaseDirection);  // j 0x4000c560 (tail)
}

void initSubsystemNames();  // render/init_subsystem_names.h (0x40215988)

// Exact port of setLightParamDefault (PREVIEW MANAGER 0x40216650)
// UPGRADED: mods -- setLightParamDefault is hookable
inline void setLightParamDefault() {
    AOM_MOD_HOOK(setLightParamDefault);
    initSubsystemNames();
}

extern float& ambientColorR;  // 0x4030F6C0
extern float& ambientColorG;  // 0x4030F6C4
extern float& ambientColorB;  // 0x4030F6C8

// Exact port of setLightParam (RETAIL MANAGER 0x402169D0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40215B40 -- the world-layout chip record fields sit 4 later
// UPGRADED: mods -- setLightParam is hookable
inline void setLightParam(const WorldLayout* param) {
    AOM_MOD_HOOK(setLightParam, param);
    using ::kernel::ps2mem::ps2ptr;
    std::int32_t* const enables = &lightSrcEnable();
    constexpr float kOne = 1.0f;  // f3 @40065b54/58

    enables[0] = param->lightSrc0Enable;  // 40065b6c sw v1,0(t2)

    float* const col0 = lightSrcCol0();
    col0[0] = param->lightSrc0Col[0];  // 40065b8c
    col0[1] = param->lightSrc0Col[1];  // 40065ba8
    col0[3] = kOne;                    // 40065bb0
    col0[2] = param->lightSrc0Col[2];  // 40065bb4

    float* const hpb0 = &lightSrcHpb0();
    hpb0[0] = param->lightSrc0Hpb[0];  // 40065bbc
    hpb0[1] = param->lightSrc0Hpb[1];  // 40065bc4
    hpb0[3] = kOne;                    // 40065bcc
    hpb0[2] = param->lightSrc0Hpb[2];  // 40065bd0

    enables[1] = param->lightSrc1Enable;  // 40065bd8 sw v0,4(t2)

    float* const col1 = lightSrcCol1();
    col1[0] = param->lightSrc1Col[0];  // 40065be0
    col1[1] = param->lightSrc1Col[1];  // 40065be8
    col1[3] = kOne;                    // 40065bf0
    col1[2] = param->lightSrc1Col[2];  // 40065bf4

    float* const hpb1 = &lightSrcHpb1();
    hpb1[0] = param->lightSrc1Hpb[0];  // 40065bfc
    hpb1[1] = param->lightSrc1Hpb[1];  // 40065c04
    hpb1[3] = kOne;                    // 40065c0c
    hpb1[2] = param->lightSrc1Hpb[2];  // 40065c10

    enables[2] = param->lightSrc2Enable;  // 40065c18 sw v0,8(t2)

    float* const col2 = lightSrcCol2();
    col2[0] = param->lightSrc2Col[0];  // 40065c24
    col2[1] = param->lightSrc2Col[1];  // 40065c2c
    col2[3] = kOne;                    // 40065c34
    col2[2] = param->lightSrc2Col[2];  // 40065c38

    float* const hpb2 = ps2ptr<float>(cell::manager::lightSrcHpb2);
    hpb2[0] = param->lightSrc2Hpb[0];  // 40065c40
    hpb2[1] = param->lightSrc2Hpb[1];  // 40065c48
    hpb2[3] = kOne;                    // 40065c50
    hpb2[2] = param->lightSrc2Hpb[2];  // 40065c54

    enables[3] = param->ambientEnable;  // 40065c5c sw v0,12(t2)

    // 0x4030F6C0..C8 go to the NAMED ambient globals (see STORAGE above); only the w lane
    // at 0x4030F6CC has no host object of its own and keeps the raw spelling.
    ambientColorR = param->ambientColorR;                // 40065c64
    ambientColorG = param->ambientColorG;                // 40065c6c
    *ps2ptr<float>(cell::manager::lightSrcAmbW) = kOne;  // 40065c74
    ambientColorB = param->ambientColorB;                // 40065c78

    ::specularity() = param->specularity;  // 40065c7c / 40065c80 swc1 f0,-2496(t3)

    initSubsystemNames();  // 40065c84 j 0x40215988 (TAIL CALL)
}

// UNRECOVERABLE: the C order of the integer slots relative to the four float slots.  The PS2
// EABI draws GPR and FP arguments from independent pools, so every interleaving compiles to
// byte-identical code and the binary cannot decide it.  CHOICE, labelled as a choice:
// `(int, uintptr_t, float, float, float, float, int)`.  Tie-breaker (CLAUDE.md rule 8 --
// "prefer whatever keeps existing call sites consistent"): the three gamecore call sites at
// gamecore/debug/debug_render_bone_transforms.h:128/166/204 already pass exactly that shape,
// `(1, saved_74, r, g, b, a, 0)`.  Their declaration is `extern "C"` and therefore a different
// entity from this one, so it cannot bind here -- but it can still anchor the ORDER, which is
// all the tie-breaker asks of it.
//
// f12=R, f13=G, f14=B, f15=A.  The f13/f14 cross at the entry (0x400667F8 `mov.s f23,f15`,
// 0x40066808 `mov.s f21,f14`) is not a typo: the pack below emits its four bytes in the order
// R, B, G, A (bits 0, 16, 8, 24).
//
// The tail, 0x40066BB0..0x40066BE0, is debugLineObjectSetAttribute inlined, on the same cell.
// UNRECOVERABLE: the C order of the three integer slots relative to the four float slots (the
// PS2 EABI draws GPR and FP arguments from independent pools, so every interleaving compiles to
// byte-identical code).  CHOICE, unchanged from the previous revision so no call site moves:
// `(int, uintptr_t, float, float, float, float, int)`, tie-broken by the three gamecore call
// sites at gamecore/debug/debug_render_bone_transforms.h:132/170/208 passing
// `(1, saved_74, r, g, b, a, 0)`.  Those are `extern "C"` and bind a different entity, but rule
// 8 asks only that they anchor the ORDER.
// RETURN TYPE `int32_t` -> `void`, and this one is DERIVED, not chosen: the three exits leave
// three unrelated values in v0 -- the recomputed key at 0x40066984, the PRE-update cell value
// loaded at 0x40066BB8 on the fall-through, and that same stale value on the `beql` exit.  No
// caller could use any of them, nothing writes v0 after 0x40066BB8, and the gamecore
// declaration already says `void`.  The `return 1;` it replaces was a rule-2 placeholder.
//
// FLOAT -> UNSIGNED.  Each `mul.s` is followed by the compiler's standard float->unsigned
// lowering, not by a game-specific clamp: `c.ole.s f1,f0` against 0x4F000000 (2147483648.0f),
// `cvt.w.s` + `mfc1` for the in-range half, and `sub.s` + `cvt.w.s` + `or 0x80000000` for the
// >= 2^31 half.  That whole ladder IS `(uint32_t)x` in C, so it is written that way.  The
// R5900's cvt.w.s truncates toward zero, which is what the C cast does.  The 64-bit
// `dsll32`/`dsrl32` and `dsll32`/`dsrl` pairs around each result are zero-extend-then-shift,
// reproduced as `(uint64_t)(uint32_t)v << k`.
inline void debugLineObjectCreateAndSetAttributreIfChange(int32_t modeSel, uintptr_t lineIndex, float r, float g,
                                                          float b, float a, int32_t flagSel) {
    // 400667E0: t0 = *(int32_t*)0x4030F748.
    const int32_t cached = debugLineCurAttribute;

    const uint64_t rgbaq = static_cast<uint64_t>(static_cast<uint32_t>(r * 255.0f)) |
                           (static_cast<uint64_t>(static_cast<uint32_t>(b * 255.0f)) << 16) |
                           (static_cast<uint64_t>(static_cast<uint32_t>(g * 255.0f)) << 8) |
                           (static_cast<uint64_t>(static_cast<uint32_t>(a * 128.0f)) << 24) |
                           (0x3F800000ull << ::kernel::gsp1::RGBAQ_Q_SHIFT);

    // 40066954 / 40066998: s1 = a1 + 1, computed identically on both paths.  `addiu` is a
    // 32-bit add sign-extended into the 64-bit register, and the shift below is `dsll` (64-bit),
    // so the sign extension is reproduced explicitly.
    const int32_t indexPlus1 = static_cast<int32_t>(static_cast<uint32_t>(lineIndex) + 1u);

    // 40066964/40066B34 `dsll v1,v0,17` then OR with 0x00011001 (s2 == 0) or 0x00011000
    // (s2 != 0) -- 40066960/40066B38 `bne s2,zero`.
    const uint64_t attrKey = (static_cast<uint64_t>(static_cast<int64_t>(indexPlus1)) << 17) |
                             (flagSel != 0 ? 0x00011000ull : 0x00011001ull);

    // 4006681C: if the cached packet exists, compare BOTH of its cached words; an exact match
    // is the whole point of the "IfChange" in the name and returns without allocating.
    if (cached != -1) {
        const uint64_t* const cachedPacket = ::kernel::ps2mem::ps2ptr<const uint64_t>(static_cast<uint32_t>(cached));
        // 40066944 `ld v1,48(t0)` / 40066950 `bne v1,v0` -> allocate on any colour change.
        if (cachedPacket[48 / 8] == rgbaq) {
            // 40066958 `ld a0,64(t0)` / 40066984 `beq a0,v0` -> nothing changed at all.
            if (cachedPacket[64 / 8] == attrKey) {
                return;  // 40066984 -> 40066BE4
            }
        }
    }

    // 4006699C: allocate the 96-byte attribute packet.
    const int32_t packet = ::kernel::iosAllocPacketPtrPath1(96);  // a0 = 96
    uint8_t* const p =
        reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(packet)));  // 400669B4 s0 = v0

    uint64_t* const pd = reinterpret_cast<uint64_t*>(p);
    uint32_t* const pw = reinterpret_cast<uint32_t*>(p);

    pd[0x00 / 8] = 0x0000000060000005ull;  // 400669F8 sd t1  (lui 0x6000 | ori 5)
    pw[0x08 / 4] = 0x10000000u;            // 400669FC sw a2  (lui 0x1000)
    pw[0x0C / 4] = 0x00000000u;            // 40066A24 sw zero -- the `bc1f` delay slot, so it
                                           //          runs on both arms of that branch
    pw[0x10 / 4] = 0x01000101u;
    pw[0x14 / 4] = 0x03000000u;
    pw[0x18 / 4] = 0x020001C0u;
    pw[0x1C / 4] = 0x50000004u;
    pd[0x20 / 8] = 0x1000000000008003ull;
    pd[0x28 / 8] = 14ull;
    pd[0x30 / 8] = rgbaq;
    pd[0x38 / 8] = 1ull;
    pd[0x40 / 8] = attrKey;
    pd[0x48 / 8] = 71ull;

    uint64_t modeWord;
    if (modeSel == 2) {
        modeWord = 0x0000008000000048ull;  // 40066B98..40066BA0
    } else if (modeSel != 3) {
        modeWord = 0x0000008000000044ull;  // 40066B74..40066B7C, selected by movn
    } else {
        modeWord = 0x0000008000000042ull;  // 40066B80..40066B88, movn not taken
    }
    pd[0x50 / 8] = modeWord;  // 40066BA8 sd a1
    pd[0x58 / 8] = 66ull;     // 40066BAC sd v0  (addiu v0,zero,66 = 0x42)

    const int32_t cur = debugLineCurAttribute;  // 40066BB8
    if (cur != -1 && packet == cur) {
        return;  // 40066BC4
    }
    if (packet == -1) {
        debugLineCurAttribute = packet;  // 40066BD0 (the taken delay slot)
        return;                          // -> 40066BE0
    }
    ::kernel::iosDlChainTailCurrent(packet);  // 40066BD4, a0 = s0
    debugLineCurAttribute = packet;           // 40066BDC
}

// Exact port of getLightVector (PREVIEW MANAGER 0x40216798)
// UPGRADED: mods -- getLightVector is hookable
//   One argument: the source is the .bss cell 0x4031BF70 (sect 13 + 0xD70), not a parameter.
//   No zero-length test: 0x400667B4 is an unguarded vrsqrt.
inline void getLightVector(vu0::vec4f* out) {
    AOM_MOD_HOOK(getLightVector, out);
    using namespace vu0;
    vec4f vf5 = load(reinterpret_cast<const float*>(kLightDir0));  // 400667a0 lqc2 vf5,0(v0)
    const float w = vf5.w;
    vec4f vf7 = vmul(vf5, vf5);             // 400667a4 vmul.xyz
    vec4f acc = vmulabc_x(VF00, vf7);       // 400667a8
    acc = vmaddabc_y(acc, VF00, vf7);       // 400667ac
    vf7 = vmaddbc_z(acc, VF00, vf7);        // 400667b0 vf7.w = |v|^2
    const float Q = vrsqrt(VF00.w, vf7.w);  // 400667b4
    vf5 = vmulq(vf5, Q);                    // 400667bc vmulq.xyz
    vf5.w = w;
    *out = vf5;  // 400667c0 sqc2 vf5,0(a0)
}

// Exact port of setLight (PREVIEW MANAGER 0x40215C90)
// UPGRADED: mods -- setLight is hookable
inline void setLight(uint8_t* colorMatrixOut, uint8_t* normalMatrixOut) {
    AOM_MOD_HOOK(setLight, colorMatrixOut, normalMatrixOut);
    using namespace vu0;

    // Stack frame (addiu sp,-128; s0 at +112, ra at +120):
    //   sp+0/+16/+32   = normalized light directions 0/1/2
    //   sp+48/+64/+80/+96 = light colour quads 0/1/2/3 (or vf0 when disabled)
    alignas(16) float normLightDir0[4];
    alignas(16) float normLightDir1[4];
    alignas(16) float normLightDir2[4];
    alignas(16) float lightColor0[4];
    alignas(16) float lightColor1[4];
    alignas(16) float lightColor2[4];
    alignas(16) float ambientColor[4];

    // 40065c98/40065cd4/40065d04/40065d34 `lw` of the four enable switches, each
    // `beq ..,zero` -> `sqc2 vf0` (= 0,0,0,1) when OFF, else `lq`/`sq` the colour quad.
    if (lightEnable() != 0) {  // .bss +0xde0 / +0xda0  light 0
        std::memcpy(lightColor0, lightCol0(), 16);
    } else {
        store(lightColor0, VF00);
    }
    if (lightEnable1() != 0) {  // .bss +0xde4 / +0xdb0  light 1
        std::memcpy(lightColor1, lightCol1(), 16);
    } else {
        store(lightColor1, VF00);
    }
    if (lightEnable2() != 0) {  // .bss +0xde8 / +0xdc0  light 2
        std::memcpy(lightColor2, lightCol2(), 16);
    } else {
        store(lightColor2, VF00);
    }
    if (lightEnable3() != 0) {  // .bss +0xdec / +0xdd0  ambient
        std::memcpy(ambientColor, lightAmb(), 16);
    } else {
        store(ambientColor, VF00);
    }

    kernel::iosMakeLightColorMatrix(reinterpret_cast<float*>(colorMatrixOut), lightColor0, lightColor1, lightColor2,
                                    ambientColor);

    {  // 40065d6c addend 0x0d70
        vec4f vf5 = load(reinterpret_cast<const float*>(kLightDir0));
        const float w = vf5.w;
        vec4f vf7 = vmul(vf5, vf5);
        vec4f acc = vmulabc_x(VF00, vf7);
        acc = vmaddabc_y(acc, VF00, vf7);
        vf7 = vmaddbc_z(acc, VF00, vf7);
        const float Q = vrsqrt(VF00.w, vf7.w);
        vf5 = vmulq(vf5, Q);
        vf5.w = w;
        store(normLightDir0, vf5);
    }
    {  // 40065d9c addend 0x0d80
        vec4f vf5 = load(reinterpret_cast<const float*>(kLightDir1));
        const float w = vf5.w;
        vec4f vf7 = vmul(vf5, vf5);
        vec4f acc = vmulabc_x(VF00, vf7);
        acc = vmaddabc_y(acc, VF00, vf7);
        vf7 = vmaddbc_z(acc, VF00, vf7);
        const float Q = vrsqrt(VF00.w, vf7.w);
        vf5 = vmulq(vf5, Q);
        vf5.w = w;
        store(normLightDir1, vf5);
    }
    {  // 40065dcc addend 0x0d90
        vec4f vf5 = load(reinterpret_cast<const float*>(kLightDir2));
        const float w = vf5.w;
        vec4f vf7 = vmul(vf5, vf5);
        vec4f acc = vmulabc_x(VF00, vf7);
        acc = vmaddabc_y(acc, VF00, vf7);
        vf7 = vmaddbc_z(acc, VF00, vf7);
        const float Q = vrsqrt(VF00.w, vf7.w);
        vf5 = vmulq(vf5, Q);
        vf5.w = w;
        store(normLightDir2, vf5);
    }

    kernel::iosMakeNormalLightMatrix(reinterpret_cast<float*>(normalMatrixOut), normLightDir0, normLightDir1,
                                     normLightDir2, normLightDir0);
}

}  // namespace manager

#include "../root_dynamics/root_dynamics_motion.h"
// === end transitional wrapper ===
