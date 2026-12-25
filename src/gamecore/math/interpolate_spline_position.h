#pragma once

#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/math/ios_math_constants.h"  // ::ZUnitVector
#include <cstdint>
#include <cmath>
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls
#include "../boss/worm/worm_ik_work_struct.h"
#include "../../manager/motion/motion_ik_struct.h"
#include "../../manager/geometry/layout_class_struct.h"

namespace kernel {
int GetLimitationQuaternion(float* out, const float* q,
                            float maxAngle);  // KERNEL 0x400108F0, 0 = copied through / 1 = clamped
float iosFloatModulo(float a, float b);
// a3 is NOT unused: 0x4000FF90 `lqc2 vf5,0(a3)` reads it on the antiparallel (dot <= -1) arm.
void GetDifferencialQuaternionWithNoRegularize(float* out, const float* a, const float* b, const float* fallbackAxis);
}

namespace manager {
void GetMotionMatrixOfTargetFromParent(float* outMatrices, float* outQuats, int32_t skelInfo, const float* quatArray,
                                       const float* rootPos, const float* globalScale, uint32_t targetNode);
}

// Exact port of interpolateSplinePosition (RETAIL GAMECORE 0x402291A8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40206268 -- 48-byte ring entries; also blends the entries' axes into outDir
// UPGRADED: mods -- interpolateSplinePosition is hookable
// ring: 32 entries of {pos, axis, tangent}, then +0x600 segment length, +0x604 head, +0x608 tail, +0x60D valid[32].
// Walks the tail forward until `dist` is passed, then writes the Hermite point between the two entries.
inline int interpolateSplinePosition(uint8_t* out, uint8_t* outDir, ::gamecore::WormIKRing* ring, const uint8_t* pos,
                                     float dist) {
    AOM_MOD_HOOK(interpolateSplinePosition, out, outDir, ring, pos, dist);
    using namespace vu0;
    auto mod32 = [](int32_t v) {  // the `addiu 32 / 63, movn, sra 5, sll 5, subu` wrap
        const int32_t w = v < 0 ? v + 31 : v;
        return v - ((w >> 5) << 5);
    };
    int32_t* const head = &ring->head;
    int32_t* const tail = &ring->tail;
    const int8_t* const valid = ring->valid;

    const int32_t h = *head;  // t0
    int32_t t = *tail;        // a2
    int32_t e0Idx = mod32(h - t + 32);
    const vec4f d = vsub(load(ring->entry[e0Idx].pos), load(pos));
    float acc = vsqrt(dot3(d, d));  // 40229224 vsqrt / cfc2 vc22
    const float segLen = ring->segLength;
    if (valid[e0Idx] != 0) {  // 4022923c
        return 0;
    }
    const float lead = segLen - acc;  // 40229248 (delay slot)
    if (!(t < 31)) {
        return 0;
    }
    for (;;) {  // 40229258
        e0Idx = mod32(h - t + 32);
        if (dist < acc) {
            break;
        }
        // 40229458-4022946c: the tail store is the bne delay slot, so it lands on both arms.
        const int32_t next = t + 1;
        acc = acc + segLen;
        *tail = next;
        if (!(next < 31)) {
            return 0;
        }
        t = next;
    }

    // 40229284-402292c4: the parameter along the segment, clamped to [0, 1].
    float u = ps2_div(::kernel::iosFloatModulo(lead + dist, segLen), ring->segLength);
    const float segLen2 = ring->segLength;  // f7
    if (!(u <= 1.0f)) {
        u = 1.0f;
    }
    if (!(0.0f <= u)) {
        u = 0.0f;
    }

    const float u2 = u * u;
    const float u3 = u * u2;
    const float twoU3m3U2 = (u3 + u3) - u2 * 3.0f;
    float basis[4];                   // sp+0..12
    basis[3] = u3 - u2;               // 40229328
    basis[2] = (u3 - (u2 + u2)) + u;  // 40229344
    basis[1] = -twoU3m3U2;            // 40229348
    basis[0] = twoU3m3U2 + 1.0f;      // 4022934c

    const int32_t e1Idx = mod32(*head - *tail + 65);                    // 402292d4-4022931c
    const ::gamecore::WormIKRingEntry* const e1 = &ring->entry[e1Idx];  // a1
    const ::gamecore::WormIKRingEntry* const e0 = &ring->entry[e0Idx];  // v1

    store(out, vmulbc_x(load(e1->pos), qmtc2(basis[0])));  // 40229360
    store(out, vmove_xyz(load(out), vadd(load(out), vmulbc_x(load(e0->pos), qmtc2(basis[1])))));
    store(out, vmove_xyz(load(out), vadd(load(out), vmulbc_x(load(e1->tangent), qmtc2(basis[2] * segLen2)))));
    store(out, vmove_xyz(load(out), vadd(load(out), vmulbc_x(load(e0->tangent), qmtc2(basis[3] * segLen2)))));
    reinterpret_cast<float*>(out)[3] = 1.0f;  // 40229400 swc1 f5,12(s1)

    // 4022940c-4022944c: outDir.xyz = e0.axis * u + e1.axis * (1 - u), normalised.
    const vec4f k = qmtc2(u);
    const vec4f e0Axis = load(e0->axis);
    const vec4f vf8 = vmove_w(VF00, vsubbc_x(VF00, k));
    vec4f dir = vmove_xyz(e0Axis, vmaddbc_w(vmulabc_x(e0Axis, k), load(e1->axis), vf8));
    store(outDir, dir);
    dir = load(outDir);
    store(outDir, vmove_xyz(dir, vmulq(dir, vrsqrt(VF00.w, dot3(dir, dir)))));
    return 1;
}

// Exact port of interpSplinePosition (RETAIL GAMECORE 0x40229998)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40206888 -- a ninth argument (t2) turns the node toward a reference axis, limited to 15 degrees
// UPGRADED: mods -- interpSplinePosition is hookable
inline void interpSplinePosition(uint8_t* outPos, uint8_t* workObj, uint8_t* fromPos, uint8_t* toPos, uint8_t* quatPtr,
                                 uint8_t* refVec, float angleScale, uint8_t* axisRef) {
    AOM_MOD_HOOK(interpSplinePosition, outPos, workObj, fromPos, toPos, quatPtr, refVec, angleScale, axisRef);
    using namespace vu0;
    const ::manager::MotIkCtrlWork* const ik = reinterpret_cast<const ::manager::MotIkCtrlWork*>(workObj);

    alignas(16) float stepVec[4];
    alignas(16) float scaledNodePos[4];
    alignas(16) float placeMtx[16];
    alignas(16) float invPlaceMtx[16];
    alignas(16) float zDir[4];
    alignas(16) float spB0[4];
    alignas(16) float yDir[4];
    alignas(16) float dirZYQuat[4];
    alignas(16) float limitQuat[4];

    // ---- Step 0 (0x402068d0-0x402068f0): GetMotionMatrixOfTargetFromParent(workObj's
    // own skeleton fields). All six fields are plain 4-byte `lw`s from workObj -- see
    // the "PS2 pointers are 4 bytes" project convention (not an 8-byte host read).
    ::manager::GetMotionMatrixOfTargetFromParent(
        reinterpret_cast<float*>(::kernel::ps2mem::ps2ptr<uint8_t>(ik->matrices)),          // a0 outMatrices
        reinterpret_cast<float*>(::kernel::ps2mem::ps2ptr<uint8_t>(ik->quats)),             // a1 outQuats
        static_cast<int32_t>(ik->skeleton),                                                 // a2 skelInfo
        reinterpret_cast<const float*>(::kernel::ps2mem::ps2ptr<uint8_t>(ik->localQuats)),  // a3 quatArray
        reinterpret_cast<const float*>(::kernel::ps2mem::ps2ptr<uint8_t>(ik->rootTrans)),   // t0 rootPos
        reinterpret_cast<const float*>(::kernel::ps2mem::ps2ptr<uint8_t>(ik->scale)),       // t1 globalScale
        static_cast<uint32_t>(ik->nodeIndex));                                              // t2 targetNode

    uint8_t* objData = ::kernel::ps2mem::ps2ptr<uint8_t>(ik->characterObj);  // 402068f0 lw s2,0(s1)

    // ---- Step 1 (0x402068f4-0x4020699c): interpolated position ----
    vec4f delta = vsub(load(toPos), load(fromPos));  // 402068f4-fc
    store(stepVec, delta);                           // 40206900

    // skelTable = *(skelInfo + 8); nodePos = skelTable + targetNode*0x40 + 0x10 --
    // matches GetMotionMatrixOfTargetFromParent's OWN internal computation (see banner).
    const ::manager::SkeletonRec* skelInfo =
        ::kernel::ps2mem::ps2ptr<::manager::SkeletonRec>(ik->skeleton);  // 40206904
    uint32_t targetNode = static_cast<uint32_t>(ik->nodeIndex);          // 40206910
    const ::manager::SkeletonNode* skelTable =
        ::kernel::ps2mem::ps2ptr<::manager::SkeletonNode>(skelInfo->nodes);  // 40206914
    const float* nodePos = skelTable[targetNode].localOffset;                // 4020691c-928

    uint8_t* layoutObjRaw = reinterpret_cast<uint8_t*>(::manager::GetLayoutClass(objData));      // 4020690c
    const float* layoutVecPtr = reinterpret_cast<::manager::LayoutClass*>(layoutObjRaw)->scale;  // 40206918

    // product = nodePos * layoutVec (componentwise); numerator = sum of the SQUARE of each
    // product component (NOT a plain dot product -- matches the instruction stream exactly).
    vec4f product = vmul(load(nodePos), load(layoutVecPtr));  // 4020692c-938
    store(scaledNodePos, product);
    vec4f sq = vmul(load(scaledNodePos), load(scaledNodePos));  // 4020693c-948
    float numerator = sq.x + sq.y + sq.z;                       // vaddbc.x.y / .x.z
    vec4f dSq = vmul(load(stepVec), load(stepVec));             // 40206954-960
    float denom = dSq.x + dSq.y + dSq.z;
    float ratio = ::vu0::ps2_sqrt(::vu0::ps2_div(numerator, denom));              // 40206974/978 div.s/sqrt.s
    vec4f scaledDelta = vmulbc_x(load(stepVec), vec4f{ratio, 0.0f, 0.0f, 0.0f});  // 40206980-98c
    store(stepVec, scaledDelta);

    vec4f interpPos = vadd_xyz(load(fromPos), load(stepVec));  // 40206990-998
    store(outPos, interpPos);                                  // 4020699c

    // ---- Step 2 (0x402069a0-0x40206a1c): quaternion -> 4x4 transform matrix at sp+32.
    // IDENTICAL sequence to manager/geometry/geometry_pointer/direction_matrix.h's
    // iosRotMatrixAxis body (see banner); the only difference is the 4th row.
    {
        vec4f vf12 = {VF00.x + VF00.w, VF00.y + VF00.w, VF00.z + VF00.w, 0.0f};  // 402069a4
        vec4f vf11 = load(quatPtr);                                              // 402069a8
        vec4f vf14 = {0.0f, 0.0f, 0.0f, vmr32(VF00).w};                          // 402069ac
        vec4f vf15 = {0.0f, 0.0f, 0.0f, vmr32(VF00).w};                          // 402069b0
        vec4f vf16 = {0.0f, 0.0f, 0.0f, vmr32(VF00).w};                          // 402069b4

        vec4f ACC = vopmula(vf11, vf12);   // 402069b8
        vf11.x = ACC.x + VF00.x * VF00.x;  // 402069bc
        vf11.y = ACC.y + VF00.y * VF00.y;
        vf11.z = ACC.z + VF00.z * VF00.z;

        vec4f vf10;  // 402069c0
        vf10.x = ACC.x + vf11.x * vf12.x;
        vf10.y = ACC.y + vf11.y * vf12.y;
        vf10.z = ACC.z + vf11.z * vf12.z;
        vf10.w = 0.0f;

        vec4f vf13 = vmul(vf11, vf10);  // 402069c4

        ACC = vopmula(vf11, vf10);         // 402069c8
        vf15.x = ACC.x + vf10.x * vf11.w;  // 402069cc
        vf15.y = ACC.y + vf10.y * vf11.w;
        vf15.z = ACC.z + vf10.z * vf11.w;
        vf16.x = ACC.x - vf10.x * vf11.w;  // 402069d0
        vf16.y = ACC.y - vf10.y * vf11.w;
        vf16.z = ACC.z - vf10.z * vf11.w;

        ACC = vopmula(vf13, vf12);  // 402069d4
        vec4f vf17 = {0.0f, 0.0f, 0.0f, 0.0f};
        vf17.x = ACC.x + vf13.x * vf12.x;  // 402069d8
        vf17.y = ACC.y + vf13.y * vf12.y;
        vf17.z = ACC.z + vf13.z * vf12.z;

        ACC = vopmula(vf15, vf12);         // 402069dc
        vf15.x = ACC.x + VF00.x * VF00.x;  // 402069e0
        vf15.y = ACC.y + VF00.y * VF00.y;
        vf15.z = ACC.z + VF00.z * VF00.z;

        vf14.x = vf12.x - vf17.x;  // 402069e4
        vf14.y = vf12.y - vf17.y;
        vf14.z = vf12.z - vf17.z;

        vec4f vf17_copy = vf17;
        vf17_copy.y = vf14.y;
        vf17_copy.z = vf14.z;  // 402069e8
        vf14.y = vf16.y;       // 402069ec
        vf16.y = vf15.y;       // 402069f0
        vf15.y = vf17_copy.y;  // 402069f4
        vf14.z = vf15.z;       // 402069f8
        vf15.z = vf16.z;       // 402069fc
        vf16.z = vf17_copy.z;  // 40206a00

        store(placeMtx, vf14);      // 40206a04
        store(&placeMtx[4], vf15);  // 40206a08
        store(&placeMtx[8], vf16);  // 40206a0c

        vec4f destVec = load(outPos);   // 40206a10
        destVec.w = VF00.w;             // 40206a14 (1.0)
        store(&placeMtx[12], destVec);  // 40206a18
    }

    // ---- Step 3 (0x40206a1c-0x40206a94): transpose the 3x3 (PS2 MMI idiom) and build
    // the inverse-rigid-transform 4th row (-R^T * translation) at sp+96.
    {
        vec4f row3 = load(&placeMtx[12]);                                  // 40206a24 (translation row)
        float negOneX = VF00.x - VF00.w;                                   // 40206a28 vsubbc.x.w: -1.0
        vec4f negRow3 = vmulbc_x(row3, vec4f{negOneX, 0.0f, 0.0f, 0.0f});  // 40206a2c
        negRow3.w = negRow3.w - negRow3.w;                                 // 40206a30 (= 0)

        vec4i row0i = load_i(placeMtx);      // 40206a34
        vec4i row1i = load_i(&placeMtx[4]);  // 40206a38
        vec4i row2i = load_i(&placeMtx[8]);  // 40206a3c
        alignas(16) float vf0Bits[4] = {VF00.x, VF00.y, VF00.z, VF00.w};
        vec4i vf0i = load_i(vf0Bits);  // 40206a40 qmfc2 t3,vf0

        vec4i t4 = pextlw(row1i, row0i);  // 40206a44
        vec4i t5 = pextuw(row1i, row0i);  // 40206a48
        vec4i t6 = pextlw(vf0i, row2i);   // 40206a4c
        vec4i t7 = pextuw(vf0i, row2i);   // 40206a50
        vec4i col0i = pcpyld(t6, t4);     // 40206a54
        vec4i col1i = pcpyud(t4, t6);     // 40206a58
        vec4i col2i = pcpyld(t7, t5);     // 40206a5c
        // pcpyud(t5, t7) would be col3i; never consumed by the rest of the function.

        alignas(16) uint8_t colBuf[16];
        store_i(colBuf, col0i);
        vec4f col0 = load(colBuf);  // 40206a64
        store_i(colBuf, col1i);
        vec4f col1 = load(colBuf);  // 40206a68
        store_i(colBuf, col2i);
        vec4f col2 = load(colBuf);  // 40206a6c

        vec4f accT = vmulabc_x(col0, negRow3);        // 40206a70
        accT = vmaddabc_y(accT, col1, negRow3);       // 40206a74
        accT = vmaddabc_z(accT, col2, negRow3);       // 40206a78
        vec4f col3 = vmaddbc_w(accT, VF00, negRow3);  // 40206a7c (negRow3.w==0, so col3==accT)
        col3.w = col3.w - col3.w;                     // 40206a80 (=0)
        col3.w = col3.w + VF00.w;                     // 40206a84 (=1.0)

        store(invPlaceMtx, col0);       // 40206a88
        store(&invPlaceMtx[4], col1);   // 40206a8c
        store(&invPlaceMtx[8], col2);   // 40206a90
        store(&invPlaceMtx[12], col3);  // 40206a94
    }

    // ---- Step 4 (0x40206a98-0x40206b00): transform refVec by the inverse matrix,
    // normalize, negate. ----
    {
        vec4f refV = load(refVec);  // 40206a9c
        vec4f c0 = load(invPlaceMtx), c1 = load(&invPlaceMtx[4]);
        vec4f c2 = load(&invPlaceMtx[8]), c3 = load(&invPlaceMtx[12]);  // 40206aa0-aac

        vec4f accX = vmulabc_x(c0, refV);           // 40206ab0
        accX = vmaddabc_y(accX, c1, refV);          // 40206ab4
        accX = vmaddabc_z(accX, c2, refV);          // 40206ab8
        vec4f xformed = vmaddbc_w(accX, c3, refV);  // 40206abc
        store(zDir, xformed);                       // 40206ac0

        vec4f v = load(zDir);                  // 40206ac4
        vec4f sq2 = vmul(v, v);                // 40206ac8
        float lenSq = sq2.x + sq2.y + sq2.z;   // vmulabc/vmaddabc/vmaddbc.w
        float invLen = vrsqrt(VF00.w, lenSq);  // 40206ad8
        v = vmulq(v, invLen);                  // 40206ae0
        store(zDir, v);                        // 40206ae4

        v = load(zDir);       // 40206af4
        v = vmulq(v, -1.0f);  // 40206afc (qmtc2 of -1.0)
        store(zDir, v);       // 40206b00
    }

    // ---- Step 5 (0x40229bb0-0x40229c3c): the difference from the z axis ----
    uint8_t* scratch176 = reinterpret_cast<uint8_t*>(spB0);
    ::kernel::GetDifferencialQuaternionWithNoRegularize(  // 40229c30
        reinterpret_cast<float*>(scratch176), zDir, ::ZUnitVector,
        ::ZUnitVector);  // a2 == a3

    uint8_t* const quatBase = ::kernel::ps2mem::ps2ptr<uint8_t>(ik->localQuats);
    if (axisRef != nullptr) {  // 40229c40 beq s8,zero
        // 40229c48-40229cec: turn toward axisRef seen through the inverse matrix, at most 0x3E860A91 rad.
        const vec4f r = load(axisRef);
        vec4f acc = vmulabc_x(load(invPlaceMtx), r);
        acc = vmaddabc_y(acc, load(&invPlaceMtx[4]), r);
        acc = vmaddabc_z(acc, load(&invPlaceMtx[8]), r);
        store(yDir, vmaddbc_w(acc, load(&invPlaceMtx[12]), r));
        ::kernel::GetQuaternionByAxisDirZY(dirZYQuat, zDir,
                                           yDir);  // 40229c78
        ::kernel::DivQuaternion(limitQuat, dirZYQuat,
                                reinterpret_cast<const float*>(scratch176));  // 40229c8c
        ::kernel::GetLimitationQuaternion(limitQuat, limitQuat,
                                          0x1.0c1522p-2f);  // 40229ca4, f12 = 0x3E860A91
        const uint32_t idx = static_cast<uint32_t>(ik->nodeIndex);
        store(quatBase + (idx << 4), quat_mul(load(limitQuat), load(scratch176)));  // 40229cbc-40229cec
    } else {
        // 40229cf8-40229d24
        const float radScale = angleScale * 0x1.1df46ap-6f;  // 0x3C8EFA35 = pi/180
        ::kernel::GetLimitationQuaternion(reinterpret_cast<float*>(scratch176),
                                          reinterpret_cast<const float*>(scratch176), radScale + radScale);
        const uint32_t idx = static_cast<uint32_t>(ik->nodeIndex);
        store(quatBase + (idx << 4), load(scratch176));
    }

    // ---- Step 7 (0x40229d28-0x40229d40): GetMotionMatrixOfTargetFromParent, reloading the fields ----
    ::manager::GetMotionMatrixOfTargetFromParent(
        reinterpret_cast<float*>(::kernel::ps2mem::ps2ptr<uint8_t>(ik->matrices)),
        reinterpret_cast<float*>(::kernel::ps2mem::ps2ptr<uint8_t>(ik->quats)), static_cast<int32_t>(ik->skeleton),
        reinterpret_cast<const float*>(::kernel::ps2mem::ps2ptr<uint8_t>(ik->localQuats)),
        reinterpret_cast<const float*>(::kernel::ps2mem::ps2ptr<uint8_t>(ik->rootTrans)),
        reinterpret_cast<const float*>(::kernel::ps2mem::ps2ptr<uint8_t>(ik->scale)),
        static_cast<uint32_t>(ik->nodeIndex));
}
