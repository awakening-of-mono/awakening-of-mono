#pragma once
#include "../manager_cells_scalar.h"

#include <cstdint>
#include <cstring>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/math/ios_math.h"

namespace manager {

inline const float* GetGeometryPointerSurfacePlane(::manager::GeometryPointer* geo);  // 0x402ac758
inline float GetPointDistanceFromPlane(const float* plane, const float* point);       // 0x402ae0a0

inline void GetPlaneFittingPoint(vu0::vec4f* out, const vu0::vec4f& plane, const vu0::vec4f& point);

extern "C" int32_t aomcc_avgNormal_execPlaneJudge(uint32_t ps2CodeWord,
                                                  ::manager::GeometryPointer* a0);  // link_bridges.h

// Exact port of getAverageNormal (RETAIL MANAGER 0x4025C978)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402574C0 -- direction mode 3 fits the plane without the judge or the plane test
// UPGRADED: mods -- getAverageNormal is hookable
inline int32_t getAverageNormal(float* outNormal,      // a0
                                uint8_t* outAvgQuads,  // a1  four-quadword accumulator, OUT
                                uint8_t* srcQuat,      // a2  source quaternion
                                float radiusX, float radiusY, float radiusZ,
                                uint8_t* centerPos,    // a3
                                uint8_t* collisionDB,  // t0  forwarded to a2 of 0x40257180
                                uint8_t* dirParams,    // t1  direction params: see the map
                                uint8_t* plane) {      // t2  forwarded to a1 of GetPlaneFittingPoint
    AOM_MOD_HOOK(getAverageNormal, outNormal, outAvgQuads, srcQuat, radiusX, radiusY, radiusZ, centerPos, collisionDB,
                 dirParams, plane);
    using namespace vu0;

    // Low-4GB arena: frame goes out as a 4-byte word.
    static thread_local const std::uintptr_t s_frame = ::kernel::ps2mem::createPartition(sizeof(uint8_t) * 464, 0x10);
    uint8_t* const frame = reinterpret_cast<uint8_t*>(s_frame);
    std::uint8_t* const sp0 = frame;
    std::uint8_t* const sp10 = frame + 0x10;
    std::uint8_t* const sp20 = frame + 0x20;
    std::uint8_t* const sp30 = frame + 0x30;
    float* const sp40 = reinterpret_cast<float*>(frame + 0x40);
    std::uint8_t* const sp50 = frame + 0x50;
    std::uint8_t* const sp90 = frame + 0x90;
    std::uint8_t* const spD0 = frame + 0xd0;
    float* const spE0 = reinterpret_cast<float*>(frame + 0xe0);
    float* const sp110 = reinterpret_cast<float*>(frame + 0x110);
    std::uint8_t* const sp120 = frame + 0x120;
    float* const sp130 = reinterpret_cast<float*>(frame + 0x130);

    uint8_t* const probeFrame = sp50;
    uint8_t* const dirScratch = spD0;
    uint8_t* const outQuads = outAvgQuads;
    uint8_t* const center = centerPos;
    uint8_t* const dirParam = dirParams;
    uint8_t* s0 = srcQuat;  // the quaternion until the loop rebinds it to sp+288
    float* const outDist = sp130;

    const float f24 = radiusX;  // 0x400a74e8
    const float f23 = radiusY;  // 0x400a74f0
    const float f21 = radiusZ;  // 0x400a74f8

    // The three sect6 cells (see the GLOBALS block above), via the project's 1:1 PS2 memory model.
    float* const g_5f0 = avgNormalProbeAxisX();
    float* const g_604 = &avgNormalProbeAxisYLaneY();
    float* const g_618 = &avgNormalProbeAxisZLaneZ();

    // ---- Angle -> cosine threshold (0x400a7520-0x400a757c) ----
    float cosLimit;
    if (*reinterpret_cast<int32_t*>(dirParam + 0) != 0) {             // 0x400a7520 / 0x400a7528
        const float angle = *reinterpret_cast<float*>(dirParam + 4);  // 0x400a7538 `c6c00004`
        const float scaled = (angle * 32768.0f) / 3.1415925f;         // 0x400a7548 mul.s / 0x400a7554 div.s
        const int32_t idx = static_cast<int32_t>(scaled);             // 0x400a7558 cvt.w.s
        // 0x400a7560 `sll a0,a0,16` + 0x400a7568 `sra a0,a0,16` -- sign-extend the low halfword.
        cosLimit = ::kernel::iosGetTableCos(static_cast<int16_t>(idx));  // 0x400a7564, reloc-named
    } else {
        cosLimit = 0.0f;  // 0x400a7578 `4480a000 mtc1 zero,f20`
    }

    bool anyHit = false;
    *g_5f0 = f24;
    *g_604 = f23;
    *g_618 = f21;

    vec4f vf12;  // 0x4bc00303: vaddbc.xyz.w vf12,vf0,vf0
    vf12.x = VF00.w;
    vf12.y = VF00.w;
    vf12.z = VF00.w;
    vf12.w = 0.0f;
    vec4f vf11 = load(s0);  // 0x400a75a0 `da0b0000 lqc2 vf11,0(s0)`  <- a2, the quaternion
    const vec4f vf0 = VF00;

    vec4f vf14 = vmr32(vf0);  // 0x4a2e033d
    vec4f vf15 = vmr32(vf0);  // 0x4a2f033d
    vec4f vf16 = vmr32(vf0);  // 0x4a30033d

    vec4f acc = vopmula(vf11, vf12);       // 0x4bcc5afe
    vf11 = {acc.x, acc.y, acc.z, vf11.w};  // 0x4bc002e9
    vec4f vf10 = vmadd(acc, vf11, vf12);   // 0x4bcc5aa9
    vec4f vf13 = vmul(vf11, vf10);         // 0x4bca5b6a

    acc = vopmula(vf11, vf10);          // 0x4bca5afe
    vf15 = vmaddbc_w(acc, vf10, vf11);  // 0x4bcb53cb
    vf16 = vmsubbc_w(acc, vf10, vf11);  // 0x4bcb540f

    acc = vopmula(vf13, vf12);            // 0x4bcc6afe
    vec4f vf17 = vmadd(acc, vf13, vf12);  // 0x4bcc6c69

    acc = vopmula(vf15, vf12);    // 0x4bcc7afe
    vf15 = vmadd(acc, vf0, vf0);  // 0x4bc003e9

    vf14 = vsub(vf12, vf17);  // 0x4bd163ac

    vf17 = vmove_yz(vf17, vf14);  // 0x4ad1733c
    vf14 = vmove_y(vf14, vf16);   // 0x4a8e833c
    vf16 = vmove_y(vf16, vf15);   // 0x4a907b3c
    vf15 = vmove_y(vf15, vf17);   // 0x4a8f8b3c
    vf14 = vmove_z(vf14, vf15);   // 0x4a4e7b3c
    vf15 = vmove_z(vf15, vf16);   // 0x4a4f833c
    vf16 = vmove_z(vf16, vf17);   // 0x4a508b3c

    store(probeFrame + 0, vf14);   // 0x400a75fc `f86e0000 sqc2 vf14,0(v1)`  v1 = sp+80
    store(probeFrame + 16, vf15);  // 0x400a7600
    store(probeFrame + 32, vf16);  // 0x400a7604
    store(probeFrame + 48, vf0);   // 0x400a760c `f8400000 sqc2 vf0,0(v0)`   v0 = sp+128 == s8+48

    // ---- Transpose sp+80 into sp+144 via EE MMI pext/pcpy (0x400a7608-0x400a7688) ----
    vec4f vf24 = load(probeFrame + 48);  // 0x400a7618 `dbd80030 lqc2 vf24,48(s8)`

    vec4f vf25;              // 0x400a761c `4b000647 vsubbc.x.w vf25,vf0,vf0` -- lane x only
    vf25.x = vf0.x - vf0.w;  //   = -1.0f
    vf25.y = 0.0f;
    vf25.z = 0.0f;
    vf25.w = 0.0f;  // dead lanes, never read

    vec4f vf28;  // 0x400a7620 `4bd9c718 vmulbc.xyz.x vf28,vf24,vf25`
    vf28.x = vf24.x * vf25.x;
    vf28.y = vf24.y * vf25.x;
    vf28.z = vf24.z * vf25.x;
    vf28.w = 0.0f;  // 0x400a7624 `4a3ce72c vsub.w vf28,vf28,vf28`

    uint64_t t0q[2], t1q[2], t2q[2], t3q[2], t4q[2], t5q[2], t6q[2], t7q[2];
    std::memcpy(t0q, probeFrame + 0, 16);   // 0x400a7628 `7bc80000 lq t0,0(s8)`
    std::memcpy(t1q, probeFrame + 16, 16);  // 0x400a762c
    std::memcpy(t2q, probeFrame + 32, 16);  // 0x400a7630
    std::memcpy(t3q, &vf0, 16);             // 0x400a7634 `482b0000 qmfc2 t3,vf0`

    uint32_t* const t0w = reinterpret_cast<uint32_t*>(t0q);
    uint32_t* const t1w = reinterpret_cast<uint32_t*>(t1q);
    uint32_t* const t2w = reinterpret_cast<uint32_t*>(t2q);
    uint32_t* const t3w = reinterpret_cast<uint32_t*>(t3q);
    uint32_t* const t4w = reinterpret_cast<uint32_t*>(t4q);
    uint32_t* const t5w = reinterpret_cast<uint32_t*>(t5q);
    uint32_t* const t6w = reinterpret_cast<uint32_t*>(t6q);
    uint32_t* const t7w = reinterpret_cast<uint32_t*>(t7q);

    t4w[0] = t0w[0];
    t4w[1] = t1w[0];
    t4w[2] = t0w[1];
    t4w[3] = t1w[1];  // 0x400a7638 pextlw
    t5w[0] = t0w[2];
    t5w[1] = t1w[2];
    t5w[2] = t0w[3];
    t5w[3] = t1w[3];  // 0x400a763c pextuw
    t6w[0] = t2w[0];
    t6w[1] = t3w[0];
    t6w[2] = t2w[1];
    t6w[3] = t3w[1];  // 0x400a7640 pextlw
    t7w[0] = t2w[2];
    t7w[1] = t3w[2];
    t7w[2] = t2w[3];
    t7w[3] = t3w[3];  // 0x400a7644 pextuw

    uint64_t t8d[2], t9d[2], t10d[2];
    t8d[0] = t4q[0];
    t8d[1] = t6q[0];  // 0x400a7648 `71cc4389 pcpyld t0,t6,t4`
    t9d[0] = t4q[1];
    t9d[1] = t6q[1];  // 0x400a764c `718e4ba9 pcpyud t1,t4,t6`
    t10d[0] = t5q[0];
    t10d[1] = t7q[0];  // 0x400a7650 `71ed5389 pcpyld t2,t7,t5`

    vec4f vf24n, vf25n, vf26;
    std::memcpy(&vf24n, t8d, 16);  // 0x400a7658 qmtc2 t0,vf24
    std::memcpy(&vf25n, t9d, 16);  // 0x400a765c qmtc2 t1,vf25
    std::memcpy(&vf26, t10d, 16);  // 0x400a7660 qmtc2 t2,vf26

    acc = vmulabc_x(vf24n, vf28);            // 0x400a7664 `4bfcc1bc vmulabc.xyzw.x`
    acc = vmaddabc_y(acc, vf25n, vf28);      // 0x400a7668 `4bfcc8bd`
    acc = vmaddabc_z(acc, vf26, vf28);       // 0x400a766c `4bfcd0be`
    vec4f vf29 = vmaddbc_w(acc, vf0, vf28);  // 0x400a7670 `4bfc074b`
    vf29.w = vf29.w - vf29.w;                // 0x400a7674 `4a3def6c vsub.w`
    vf29.w = vf29.w + vf0.w;                 // 0x400a7678 `4a20ef68 vadd.w`

    uint8_t* const mT = sp90;  // 0x400a7614 `27a20090 addiu v0,sp,144`
    store(mT + 0, vf24n);      // 0x400a767c
    store(mT + 16, vf25n);     // 0x400a7680
    store(mT + 32, vf26);      // 0x400a7684
    store(mT + 48, vf29);      // 0x400a7688

    // ---- Two matrix*vector probes, each around the centre (0x400a768c-0x400a7738) ----
    // Pass 1 reads the sect6 quadword at 0x403105F0 (lane .x is f24); pass 2 reads the DIFFERENT
    // quadword at 0x40310610 (lane .z is f21).  See the GLOBALS block.
    float* const scratch64 = sp40;  // 0x400a7694

    for (int pass = 0; pass < 2; ++pass) {
        // pass 0: vf8 = *(vec4*)0x403105F0   (0x400a7698 `d8480000 lqc2 vf8,0(v0)`)
        // pass 1: vf8 = *(vec4*)0x40310610   (0x400a76f0 `d8480000 lqc2 vf8,0(v0)`)
        const vec4f vf8 = load(reinterpret_cast<const float*>(static_cast<uintptr_t>(
            pass == 0 ? cell::manager::avgNormalProbeAxisX : cell::manager::avgNormalProbeAxisZ)));

        vf14 = load(probeFrame + 0);   // 0x400a769c / 0x400a76f4
        vf15 = load(probeFrame + 16);  // 0x400a76a0 / 0x400a76f8
        vf16 = load(probeFrame + 32);  // 0x400a76a4 / 0x400a76fc
        vf17 = load(probeFrame + 48);  // 0x400a76a8 / 0x400a7700

        acc = vmulabc_x(vf14, vf8);        // 0x400a76ac / 0x400a7704 `4be871bc` xyzw
        acc = vmaddabc_y(acc, vf15, vf8);  // 0x400a76b0 / 0x400a7708 `4be878bd`
        acc = vmaddabc_z(acc, vf16, vf8);  // 0x400a76b4 / 0x400a770c `4be880be`
        vf10 = vmaddbc_w(acc, vf17, vf8);  // 0x400a76b8 / 0x400a7710 `4be88a8b`

        store(scratch64, vf10);  // 0x400a76bc / 0x400a7714 `f86a0000 sqc2 vf10,0(v1)`

        // sp+16 / sp+0  = centre + offset ; sp+48 / sp+32 = centre - offset.
        uint8_t* const plusSlot = (pass == 0) ? sp10 : sp0;
        uint8_t* const minusSlot = (pass == 0) ? sp30 : sp20;

        vec4f vf5 = load(center);     // 0x400a76c4 / 0x400a7718
        vec4f vf6 = load(scratch64);  // 0x400a76c8 / 0x400a771c
        // 0x400a76cc / 0x400a7720 `4bc62968 vadd.xyz vf5,vf5,vf6` -- vfd == vfs == vf5, so
        // vu0::vadd_xyz's "returns vfs's w" caveat is exactly right here.
        vf5 = vadd_xyz(vf5, vf6);
        store(plusSlot, vf5);  // 0x400a76d0 / 0x400a7724

        vf5 = load(center);     // 0x400a76d8 / 0x400a772c
        vf6 = load(scratch64);  // 0x400a76dc / 0x400a7730
        vf5 = {vf5.x - vf6.x, vf5.y - vf6.y, vf5.z - vf6.z, vf5.w};
        store(minusSlot, vf5);  // 0x400a76e4 / 0x400a7738
    }

    // ---- Rebuild the 3x3 at sp+80, this time with the centre as row 3 (0x400a773c-0x400a77b4) ----
    vf12.x = VF00.w;
    vf12.y = VF00.w;
    vf12.z = VF00.w;
    vf12.w = 0.0f;    // 0x400a7740 `4bc00303`
    vf11 = load(s0);  // 0x400a7744 `da0b0000 lqc2 vf11,0(s0)`  <- a2, the quaternion

    vf14 = vmr32(vf0);  // 0x4a2e033d
    vf15 = vmr32(vf0);  // 0x4a2f033d
    vf16 = vmr32(vf0);  // 0x4a30033d

    acc = vopmula(vf11, vf12);             // 0x4bcc5afe
    vf11 = {acc.x, acc.y, acc.z, vf11.w};  // 0x4bc002e9
    vf10 = vmadd(acc, vf11, vf12);         // 0x4bcc5aa9
    vf13 = vmul(vf11, vf10);               // 0x4bca5b6a

    acc = vopmula(vf11, vf10);          // 0x4bca5afe
    vf15 = vmaddbc_w(acc, vf10, vf11);  // 0x4bcb53cb
    vf16 = vmsubbc_w(acc, vf10, vf11);  // 0x4bcb540f

    acc = vopmula(vf13, vf12);      // 0x4bcc6afe
    vf17 = vmadd(acc, vf13, vf12);  // 0x4bcc6c69

    acc = vopmula(vf15, vf12);    // 0x4bcc7afe
    vf15 = vmadd(acc, vf0, vf0);  // 0x4bc003e9

    vf14 = vsub(vf12, vf17);  // 0x4bd163ac

    vf17 = vmove_yz(vf17, vf14);  // 0x4ad1733c
    vf14 = vmove_y(vf14, vf16);   // 0x4a8e833c
    vf16 = vmove_y(vf16, vf15);   // 0x4a907b3c
    vf15 = vmove_y(vf15, vf17);   // 0x4a8f8b3c
    vf14 = vmove_z(vf14, vf15);   // 0x4a4e7b3c
    vf15 = vmove_z(vf15, vf16);   // 0x4a4f833c
    vf16 = vmove_z(vf16, vf17);   // 0x4a508b3c

    store(probeFrame + 0, vf14);   // 0x400a77a0
    store(probeFrame + 16, vf15);  // 0x400a77a4
    store(probeFrame + 32, vf16);  // 0x400a77a8

    vec4f vf4 = load(center);     // 0x400a77ac `da440000 lqc2 vf4,0(s2)`  <- a3, the centre
    vf4 = vmove_w(vf4, vf0);      // 0x400a77b0 `4a24033c vmove.w vf4,vf0`
    store(probeFrame + 48, vf4);  // 0x400a77b4 `f8440030 sqc2 vf4,48(v0)`

    // ---- Four radial passes (0x400a77b8-0x400a795c) ----
    const float f22 = 0.0f;  // 0x400a77b8 `4480b000 mtc1 zero,f22`
    int32_t outOffset = 0;   // 0x400a77c4 `0000982d daddu s3,zero,zero`

    for (int32_t dirIdx = 0; dirIdx < 4; ++dirIdx, outOffset += 16) {
        const int32_t hit =
            testRadialCollision8Dir(dirScratch, outDist, collisionDB, f24, f23, f21, probeFrame, dirIdx);

        // 0x400a77ec `10400054 beq v0,zero,0x400a7940`
        if (hit == 0) {
            GetPlaneFittingPoint(reinterpret_cast<vu0::vec4f*>(outQuads + outOffset),
                                 *reinterpret_cast<const vu0::vec4f*>(plane),
                                 *reinterpret_cast<const vu0::vec4f*>(frame + outOffset));
            continue;
        }

        bool doFit = false;                                              // 0x400a77fc `0000882d`
        const int32_t flag = *reinterpret_cast<int32_t*>(dirParam + 0);  // 0x400a77f4 `8ec30000`
        // Loaded once: 0x400a7810 `8ec20008 lw v0,8(s6)` is the ALWAYS-EXECUTED delay slot of the
        // `beq v1,zero` at 0x400a780c, and 0x400a7824 is the same cell on the other three paths.
        const uint32_t cb = *reinterpret_cast<uint32_t*>(dirParam + 8);

        if (flag >= 2) {
            doFit = flag == 2;
        }

        if (flag == 3) {
            // 4025cce0 `beq v1,v0,0x4025cda0`: straight to the fit with s1 = 0.
            s0 = sp120;  // 4025cce4 (delay slot)
        } else if (flag == 0) {
            if (cb != 0) {  // 0x400a78b8 `beq v0,zero,0x400a78d0`
                // 0x400a78c0 `jalr` (a0 = s5), 0x400a78c8 `sltiu s1,v0,1`
                doFit =
                    aomcc_avgNormal_execPlaneJudge(cb, reinterpret_cast<::manager::GeometryPointer*>(dirScratch)) == 0;
            }
            s0 = sp120;  // 0x400a78bc / 0x400a78cc
        } else if (cb != 0 &&
                   aomcc_avgNormal_execPlaneJudge(cb, reinterpret_cast<::manager::GeometryPointer*>(dirScratch)) == 0) {
            doFit = true;  // 0x400a7844 (delay slot)
            s0 = sp120;    // 0x400a78cc
            // 0x400a7840 `beq zero,zero,0x400a78cc` -> 0x400a78d0 -> the fit call below.
        } else {
            // ---- 0x400a7848..0x400a78ac -- the plane path ----
            s0 = sp120;  // 0x400a782c / 0x400a783c `27a30120 addiu v1,sp,288`
                         // -> 0x400a7850 `0060802d daddu s0,v1,zero` (the jal's delay slot)

            const float* const surf =
                GetGeometryPointerSurfacePlane(reinterpret_cast<::manager::GeometryPointer*>(dirScratch));

            vec4f vf8 = load(surf);  // 0x400a785c `d8480000`
            vf14 = load(mT + 0);     // 0x400a7860 (v1 = sp+144)
            vf15 = load(mT + 16);    // 0x400a7864
            vf16 = load(mT + 32);    // 0x400a7868
            vf17 = load(mT + 48);    // 0x400a786c

            acc = vmulabc_x(vf14, vf8);        // 0x400a7870 `4be871bc` xyzw
            acc = vmaddabc_y(acc, vf15, vf8);  // 0x400a7874
            acc = vmaddabc_z(acc, vf16, vf8);  // 0x400a7878
            vf10 = vmaddbc_w(acc, vf17, vf8);  // 0x400a787c

            store(s0, vf10);  // 0x400a7880 `f88a0000 sqc2 vf10,0(a0)` a0 = sp+288

            // 0x400a7884 `c7a00124 lwc1 f0,292(sp)` -- lane .y of the quadword just stored.
            if (*reinterpret_cast<float*>(sp120 + 0x4) < cosLimit) {  // 0x400a7888/788c (bc1fl)
                // 0x400a7894/7898/789c jal GetPointDistanceFromPlane, a0 = surf, a1 = s2 (a3).
                const float dist = GetPointDistanceFromPlane(surf, reinterpret_cast<const float*>(center));
                if (f22 < dist) {  // 0x400a78a0/78a4 (bc1tl)
                    doFit = true;  // 0x400a78a8 (delay slot)
                }
                // Both arms converge on 0x400a78d4 -- there is only ONE GetPlaneFittingPoint call
                // on this path.  The old body had a second `call_fitting:` copy which ALSO skipped
                // the `s1 == 0` test below.
            }
        }

        GetPlaneFittingPoint(reinterpret_cast<vu0::vec4f*>(s0), *reinterpret_cast<const vu0::vec4f*>(plane),
                             *reinterpret_cast<const vu0::vec4f*>(frame + outOffset));

        // 0x400a78e0 `12200005 beq s1,zero,0x400a78f8`
        if (doFit) {
            // 0x400a78e4 `7ba20120 lq v0,288(sp)` (delay slot) / 0x400a78e8 `addu v1,s3,s4` /
            // 0x400a78f0 `7c620000 sq v0,0(v1)` (delay slot) -> 0x400a7950.
            std::memcpy(outQuads + outOffset, sp120, 16);
            continue;
        }

        // 0x400a78f8 `c7a00130 lwc1 f0,304(sp)` -- the distance the callee wrote.
        float w = *outDist;
        if (w < f22) {  // 0x400a78fc/7900 (bc1tl)
            w = -w;     // 0x400a7904 `46000007 neg.s`
        }

        vec4f vf7w{};
        vf7w.x = w;

        vec4f vf5 = load(sp110);  // 0x400a7918 `d8850000` a0 = sp+272 == s5 + 0x40
        vec4f vf6 = load(s0);     // 0x400a791c `da060000 lqc2 vf6,0(s0)`

        vec4f vf8b{};             // 0x400a7920 `4a270204 vsubbc.w.x vf8,vf0,vf7`
        vf8b.w = vf0.w - vf7w.x;  //   dest mask is w ONLY; the other lanes are dead.

        vf5 = {vf5.x * vf7w.x + vf6.x * vf8b.w, vf5.y * vf7w.x + vf6.y * vf8b.w, vf5.z * vf7w.x + vf6.z * vf8b.w,
               vf5.w};

        store(outQuads + outOffset, vf5);  // 0x400a792c `f8450000 sqc2 vf5,0(v0)` v0 = s3+s4
        anyHit = true;                     // 0x400a7930/7938 `afa20140 sw v0,320(sp)`
    }

    // ---- Cross product of the two accumulated diagonals, normalized (0x400a7960-0x400a79cc) ----
    float* const sp224 = spE0;  // 0x400a7978 (inside s5, now dead)

    vec4f vf5 = load(outQuads + 16);  // 0x400a7968 (a0 = s4+16)
    vec4f vf6 = load(outQuads + 48);  // 0x400a796c (v1 = s4+48)
    vec4f vf7 = vsub(vf5, vf6);       // 0x400a7970 `4be629ec vsub.xyzw`
    store(dirScratch, vf7);           // 0x400a7974 `faa70000 sqc2 vf7,0(s5)`

    vf5 = load(outQuads + 0);   // 0x400a7980 `da850000 lqc2 vf5,0(s4)`
    vf6 = load(outQuads + 32);  // 0x400a7984 (v1 = s4+32)
    vf7 = vsub(vf5, vf6);       // 0x400a7988 `4be629ec vsub.xyzw`
    store(sp224, vf7);          // 0x400a798c

    vf5 = load(sp224);       // 0x400a7994
    vf6 = load(dirScratch);  // 0x400a7998

    acc = vopmula(vf5, vf6);       // 0x400a799c `4bc62afe`
    vf7 = vopmsub(acc, vf6, vf5);  // 0x400a79a0 `4bc531ee`
    vf7.w = vf7.w - vf7.w;         // 0x400a79a4 `4a2739ec vsub.w`

    // 0x400a7990 `8fa30134 lw v1,308(sp)` -- the a0 spill; every store below goes through it.
    store(outNormal, vf7);  // 0x400a79a8 `f8670000 sqc2 vf7,0(v1)`

    vf5 = load(outNormal);  // 0x400a79ac `d8650000`

    vf7 = vmul(vf5, vf5);  // 0x400a79b0 `4bc529ea vmul.xyz`

    acc = vmulabc_x(vf0, vf7);        // 0x400a79b4 `4a2701bc vmulabc.w.x`
    acc = vmaddabc_y(acc, vf0, vf7);  // 0x400a79b8 `4a2700bd vmaddabc.w.y`
    vf7 = vmaddbc_z(acc, vf0, vf7);   // 0x400a79bc `4a2701ca vmaddbc.w.z`

    // 0x400a79c0 `4be703be vrsqrt Q,vf0w,vf7w` (vf0.w = 1.0), 0x400a79c4 `vwaitq`,
    // 0x400a79c8 `4bc0295c vmulq.xyz vf5,vf5,Q` -- xyz mask, so lane w survives.
    vf5 = normalize3(vf5);

    store(outNormal, vf5);  // 0x400a79cc `f8650000 sqc2 vf5,0(v1)`

    return anyHit;  // 0x400a79d0 `8fa20140 lw v0,320(sp)`
}

}  // namespace manager

#include "../root_dynamics/root_dynamics_motion.h"
// === end transitional wrapper ===
