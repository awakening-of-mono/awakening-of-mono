inline float GetGeometryPointerSurfaceSlopeDegree(::manager::GeometryPointer* geo);
inline const float* GetGeometryPointerSurfacePlane(::manager::GeometryPointer* geo);
inline void GetPlaneFittingVector(float* out, const float* plane, const float* vec);
// Exact port of charrootdyn_addSlideElement (RETAIL MANAGER 0x40261FF0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4025C890 -- the f14 gravity term is gone; only the +0xC96 kick adds to
// the slide
// UPGRADED: mods -- charrootdyn_addSlideElement is hookable
inline int charrootdyn_addSlideElement(uint8_t* out_result,      // a0: output vec4
                                       uint8_t* outPos,          // a1: second output vec4
                                       const uint8_t* in_vec,    // a2: input vec4
                                       uint8_t* addend,          // a3: addend vec4
                                       uint8_t* base_structRaw,  // t0: character class
                                       float param_f12, float param_f13, float f14 /*f14 is not read*/,
                                       float param_f15) {
    AOM_MOD_HOOK(charrootdyn_addSlideElement, out_result, outPos, in_vec, addend, base_structRaw, param_f12, param_f13,
                 f14, param_f15);
    ::manager::CharacterClass* const base_struct = reinterpret_cast<::manager::CharacterClass*>(base_structRaw);
    using namespace vu0;

    store(out_result, load(in_vec));
    base_struct->slipApplied = 0;

    float slopeDeg = 0.0f;
    int32_t flag_124;
    std::memcpy(&flag_124, &base_struct->layout.hasGeometryPointer, 4);
    if (flag_124 != 0) {
        slopeDeg = GetGeometryPointerSurfaceSlopeDegree(&base_struct->layout.geometryPointer);
        const float* planePtr = GetGeometryPointerSurfacePlane(&base_struct->layout.geometryPointer);
        alignas(16) float slideKick[4] = {0.0f, 0.0f, 0.0f, 0.0f};
        alignas(16) float slopeVec[4] = {0.0f, 0.0f, 0.0f, 0.0f};
        alignas(16) float gravity[4] = {0.0f, 0.0f, 0.0f, 0.0f};
        alignas(16) float scaledIn[4];

        if (static_cast<int8_t>(base_struct->slipRequest) != 0) {
            store(gravity, load(::ZeroVector));
            gravity[1] = -14.69999886f;  // 0xc16b3332
            GetPlaneFittingVector(slopeVec, planePtr, gravity);
            store(slopeVec, vmulbc_xyz_x(load(slopeVec), qmtc2(param_f15)));
            store(slideKick, vadd_xyz(load(slideKick), load(slopeVec)));
            base_struct->slipRequest = 0;
            base_struct->slipApplied = 1;
        }

        store(scaledIn, vmulbc_xyz_x(load(out_result), qmtc2(param_f15)));
        store(outPos, vadd_xyz(load(addend), load(scaledIn)));
        store(out_result, vadd_xyz(load(out_result), load(slideKick)));
    }

    const float f90 = 90.0f;  // 0x42b40000
    const float clamped = (f90 < slopeDeg) ? f90 : slopeDeg;

    const float invNinety = 0.0111111104f;  // 0x3c360b60 = 1/90
    const float ratio = clamped * invNinety;
    const float powBase = (param_f13 - param_f12) * (ratio * ratio) + param_f12;
    const float powExp = param_f15 * 30.0f;  // 0x41f00000

    const float scale = ::kernel::iosFastPowf(powBase, powExp);

    vec4f outVec = load(out_result);
    outVec = vmulbc_xyz_x(outVec, qmtc2(scale));
    store(out_result, outVec);

    vec4f vf7 = load(out_result);
    vf7 = {vf7.x * vf7.x, vf7.y * vf7.y, vf7.z * vf7.z, vf7.w};
    vf7.x = vf7.x + vf7.y;
    vf7.x = vf7.x + vf7.z;
    const float lenSq = vf7.x;

    const float threshold = 9.99999902e-05f;  // 0x38d1b716
    if (threshold < lenSq) {
        return 1;
    }
    store(out_result, load(::ZeroVector));
    return 0;
}

// GetGeometryPointerSurfacePlane (0x402AC758) takes ONE argument and always returns a value.
// Declared at FILE scope so it names manager::, not the global-namespace entity a block-scope
// `extern` binds to.
inline const float* GetGeometryPointerSurfacePlane(::manager::GeometryPointer* geo);

inline void GetPlaneFittingVector(float* out, const float* a, const float* b);
// Exact port of charrootdyn_addWindDynamicsToRoot (RETAIL MANAGER 0x402622D8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4025CB20 -- character class offsets
// UPGRADED: mods -- charrootdyn_addWindDynamicsToRoot is hookable
inline int charrootdyn_addWindDynamicsToRoot(::manager::CharacterClass* obj, float windMoveScale, float deltaTime) {
    AOM_MOD_HOOK(charrootdyn_addWindDynamicsToRoot, obj, windMoveScale, deltaTime);
    using namespace vu0;

    float f20 = deltaTime;  // preserve dt parameter

    // Stack vector
    vec4f stack_vec;

    uint8_t flag;
    memcpy(&flag, &obj->windForceMoveRequest, 1);

    if (flag != 0) {
        // Load pointer from obj+0x1c0 (448)
        const uint8_t* ptr1 = ::kernel::ps2mem::ps2ptr<const uint8_t>(
            static_cast<std::uint32_t>(obj->animation.curAnimation.addr));  // 400acb40 lw v1,448(s0)

        // Load pointer from obj+0x19c (412)
        const float* ptr2 = obj->layout.geoDynamics->relativeWind;  // 400acb48 lw v0,412(s0), addiu v0,v0,96

        // Compute scale: f0 = f20 * f12 * ptr1[56]
        float windScale;
        memcpy(&windScale, ptr1 + 0x38, 4);  // lwc1 f1,56(v1)
        float impulseScale = f20 * windMoveScale * windScale;

        // Load vector from ptr2, scale by f0
        vec4f vf5 = load(ptr2);
        vec4f vf6 = {impulseScale, impulseScale, impulseScale, impulseScale};  // broadcast scalar to vector via qmtc2
        vf5 = vmulbc_xyz_x(vf5, vf6);                                          // 400acb64 vmulbc.xyz.x vf5,vf5,vf6
        stack_vec = vf5;                                                       // store to stack

        // Check obj+0x124 (292)
        uint32_t flag2;
        memcpy(&flag2, &obj->layout.hasGeometryPointer, 4);

        if (flag2 != 0) {
            // Call two functions

            ::manager::GeometryPointer* arg = &obj->layout.geometryPointer;  // addiu a0, s0, 192
            // 400acb84 a1 = v0: the plane GetGeometryPointerSurfacePlane returns.
            const float* plane = GetGeometryPointerSurfacePlane(arg);

            uint8_t* stack_ptr = reinterpret_cast<uint8_t*>(&stack_vec);
            GetPlaneFittingVector(reinterpret_cast<float*>(stack_ptr), plane,
                                  reinterpret_cast<const float*>(stack_ptr));
            // Result stored back to stack (via a0/a1/a2 pattern)
            memcpy(&stack_vec, stack_ptr, 16);
        }

        // Clear flag
        uint8_t zero = 0;
        memcpy(&obj->windForceMoveRequest, &zero, 1);
    } else {
        // Store zero vector to stack
        stack_vec = {0.0f, 0.0f, 0.0f, 0.0f};
    }

    // Compute lerp weight: f13 = f20 + f20 (double dt)
    float twoDt = f20 + f20;

    // Clamp to max 1.0: if (1.0 <= f13) keep 1.0, else use f13
    // This is min(f13, 1.0)
    float lerpWeight = (twoDt < 1.0f) ? twoDt : 1.0f;

    // Build vf7 with clamped weight (broadcast to all components)
    vec4f vf7 = {lerpWeight, lerpWeight, lerpWeight, lerpWeight};

    // Load vectors for lerp
    vec4f vf5 = stack_vec;                // new impulse
    vec4f vf6 = load(obj->windVelocity);  // current velocity

    // Compute (1-t) in vf8.w: vsubbc.x vf8, vf0, vf7
    // vf0 = (0,0,0,1), vf7.x = t
    // vf8 = vf0 - t = (0-t, 0-t, 0-t, 1-t) = (-t, -t, -t, 1-t)
    vec4f vf8 = vsubbc_x(VF00, vf7);

    // Lerp: result = new_impulse*t + current_velocity*(1-t)
    // vmulabc.x ACC, vf5, vf7 → ACC = vf5 * t
    vec4f ACC = vmulabc_x(vf5, vf7);
    // vmaddbc.w vf9, vf6, vf8 → vf9 = ACC + vf6 * (1-t)
    vec4f vf9 = vmaddbc_w(ACC, vf6, vf8);

    store(obj->windVelocity, vf9);

    // Load accumulator from obj+0x134 (308)
    const uint8_t* acc_ptr = ::kernel::ps2mem::ps2ptr<const uint8_t>(
        static_cast<std::uint32_t>(obj->layout.posPtr.addr));  // 400acbd8 lw v1,308(s0)
    vf5 = load(acc_ptr);

    // Add current velocity
    vf6 = load(obj->windVelocity);
    vf5 = vadd_xyz(vf5, vf6);  // 400acbe4 vadd.xyz

    // Store back to accumulator
    store(const_cast<uint8_t*>(acc_ptr), vf5);

    // Compute length squared of velocity
    vec4f vf7_2 = load(obj->windVelocity);
    vf7_2 = vmul(vf7_2, vf7_2);  // square components

    // Sum xyz: vaddbc.y then vaddbc.z
    vf7_2.x = vaddbc_y(vf7_2, vf7_2).x;  // vaddbc.x.y writes x only
    vf7_2.x = vaddbc_z(vf7_2, vf7_2).x;  // (x + y) + z

    // Extract result
    float len_sq = vf7_2.x;

    // Compare to threshold 0x38d1b716 (1e-4)
    float threshold = 9.99999902e-05f;  // 0x38d1b716
    if (len_sq > threshold) {
        return 1;
    } else {
        return 0;
    }
}

// Exact port of charrootdyn_getLocalOffsetFromParentGP (PREVIEW MANAGER 0x4025CCF8)
// UPGRADED: mods -- charrootdyn_getLocalOffsetFromParentGP is hookable
inline void charrootdyn_getLocalOffsetFromParentGP(float* outputVec, const float* quatPtr, const float* inputVec,
                                                   const float* helperParam) {
    AOM_MOD_HOOK(charrootdyn_getLocalOffsetFromParentGP, outputVec, quatPtr, inputVec, helperParam);
    using namespace vu0;

    alignas(16) float fwd[16];   // sp+0x00 — rows 0..2 then row 3 (the GP position)
    alignas(16) float gpPos[4];  // sp+0x40 — GetGeometryPointerPosition output (s0)
    alignas(16) float inv[16];   // sp+0x50 — transposed rows + the inverse translation (v0)

    GetGeometryPointerPosition(gpPos, reinterpret_cast<::manager::GeometryPointer*>(const_cast<float*>(helperParam)));

    vec4f vf12 = {VF00.x + VF00.w, VF00.y + VF00.w, VF00.z + VF00.w, 0.0f};
    vec4f vf11 = load(quatPtr);
    // 400acd38/3c/40 vmr32.w vf14/15/16,vf0 -> ONLY lane .w, and vmr32(vf0).w = vf0.x = 0.0
    vec4f vf14 = {0.0f, 0.0f, 0.0f, vmr32(VF00).w};
    vec4f vf15 = {0.0f, 0.0f, 0.0f, vmr32(VF00).w};
    vec4f vf16 = {0.0f, 0.0f, 0.0f, vmr32(VF00).w};
    vec4f ACC = vopmula(vf11, vf12);
    vf11.x = ACC.x + VF00.x * VF00.x;
    vf11.y = ACC.y + VF00.y * VF00.y;
    vf11.z = ACC.z + VF00.z * VF00.z;
    vec4f vf10 = {ACC.x + vf11.x * vf12.x, ACC.y + vf11.y * vf12.y, ACC.z + vf11.z * vf12.z, 0.0f};
    vec4f vf13 = {vf11.x * vf10.x, vf11.y * vf10.y, vf11.z * vf10.z, 0.0f};
    ACC = vopmula(vf11, vf10);
    vf15.x = ACC.x + vf10.x * vf11.w;
    vf15.y = ACC.y + vf10.y * vf11.w;
    vf15.z = ACC.z + vf10.z * vf11.w;
    vf16.x = ACC.x - vf10.x * vf11.w;
    vf16.y = ACC.y - vf10.y * vf11.w;
    vf16.z = ACC.z - vf10.z * vf11.w;
    ACC = vopmula(vf13, vf12);
    vec4f vf17 = {ACC.x + vf13.x * vf12.x, ACC.y + vf13.y * vf12.y, ACC.z + vf13.z * vf12.z, 0.0f};
    ACC = vopmula(vf15, vf12);
    vf15.x = ACC.x + VF00.x * VF00.x;
    vf15.y = ACC.y + VF00.y * VF00.y;
    vf15.z = ACC.z + VF00.z * VF00.z;
    vf14.x = vf12.x - vf17.x;
    vf14.y = vf12.y - vf17.y;
    vf14.z = vf12.z - vf17.z;
    // 400acd74-400acd8c the masked lane shuffle
    vec4f vf17s = vf17;
    vf17s.y = vf14.y;  // 400acd74 vmove.yz vf17,vf14
    vf17s.z = vf14.z;
    vf14.y = vf16.y;
    vf16.y = vf15.y;
    vf15.y = vf17s.y;
    vf14.z = vf15.z;
    vf15.z = vf16.z;
    vf16.z = vf17s.z;

    // 400acd90/94/98 sqc2 vf14/vf15/vf16,0/16/32(v1)
    store(fwd + 0, vf14);
    store(fwd + 4, vf15);
    store(fwd + 8, vf16);

    vec4f vf4 = load(gpPos);
    vf4.w = VF00.w;  // .w = 1.0, xyz = the GP position
    store(fwd + 12, vf4);

    vec4f vf24 = load(fwd + 12);
    const float negOne = VF00.x - VF00.w;
    vec4f vf28 = {vf24.x * negOne, vf24.y * negOne, vf24.z * negOne, 0.0f};

    // 400acdbc-400acdf4: 4x4 transpose of [row0,row1,row2,vf0]; only 3 columns survive.
    vec4f r0 = load(fwd + 0), r1 = load(fwd + 4), r2 = load(fwd + 8), r3 = VF00;
    vec4f vf24t = {r0.x, r1.x, r2.x, r3.x};
    vec4f vf25t = {r0.y, r1.y, r2.y, r3.y};
    vec4f vf26t = {r0.z, r1.z, r2.z, r3.z};
    // pcpyud t3,t5,t7 = [r0.w,r1.w,r2.w,1] is computed by the binary and never used.

    // 400acdf8-400ace0c: vf29 = transpose x vf28 ; force .w = 1.0
    vec4f accT = vmulabc_x(vf24t, vf28);
    accT = vmaddabc_y(accT, vf25t, vf28);
    accT = vmaddabc_z(accT, vf26t, vf28);
    vec4f vf29 = vmaddbc_w(accT, VF00, vf28);  // vf28.w == 0, so this adds nothing
    vf29.w = vf29.w - vf29.w;                  // 400ace08 vsub.w vf29,vf29,vf29
    vf29.w = vf29.w + VF00.w;                  // 400ace0c vadd.w vf29,vf29,vf0 -> 1.0

    // 400ace10-400ace1c sqc2 vf24/vf25/vf26/vf29,0/16/32/48(v0)
    store(inv + 0, vf24t);
    store(inv + 4, vf25t);
    store(inv + 8, vf26t);
    store(inv + 12, vf29);

    // 400ace20-400ace44: out = inverseMatrix x inputVec
    vec4f vf8 = load(inputVec);
    vec4f i0 = load(inv + 0), i1 = load(inv + 4), i2 = load(inv + 8), i3 = load(inv + 12);
    vec4f acc = vmulabc_x(i0, vf8);
    acc = vmaddabc_y(acc, i1, vf8);
    acc = vmaddabc_z(acc, i2, vf8);
    vec4f result = vmaddbc_w(acc, i3, vf8);
    store(outputVec, result);
}

#include "charrootdyn_check_iy_plane_3d_with_pos.h"
#include "../character/character_class_struct.h"

// Exact port of charrootdyn_getGPRelativePositionWithQ (PREVIEW MANAGER 0x4025d7d0) — re-verified
// UPGRADED: mods -- charrootdyn_getGPRelativePositionWithQ is hookable
inline void charrootdyn_getGPRelativePositionWithQ(uint8_t* output, int32_t geoPtr, const uint8_t* quatPtr,
                                                   const uint8_t* vecPtr) {
    AOM_MOD_HOOK(charrootdyn_getGPRelativePositionWithQ, output, geoPtr, quatPtr, vecPtr);
    using namespace vu0;

    // Stack buffer (16 bytes for the rotated vector, sp+0)
    alignas(16) uint8_t stackBuf[16];

    // Load vec and quaternion
    vec4f vf8 = load(vecPtr);    // lqc2 vf8,0(a3)
    vec4f vf11 = load(quatPtr);  // lqc2 vf11,0(a2)

    const float qx = vf11.x, qy = vf11.y, qz = vf11.z, qw = vf11.w;
    const float xx = qx * qx, yy = qy * qy, zz = qz * qz;
    const float xy = qx * qy, xz = qx * qz, yz = qy * qz;
    const float wx = qw * qx, wy = qw * qy, wz = qw * qz;
    vec4f vf14 = {1.0f - 2.0f * (yy + zz), 2.0f * (xy - wz), 2.0f * (xz + wy), 0.0f};
    vec4f vf15 = {2.0f * (xy + wz), 1.0f - 2.0f * (xx + zz), 2.0f * (yz - wx), 0.0f};
    vec4f vf16 = {2.0f * (xz - wy), 2.0f * (yz + wx), 1.0f - 2.0f * (xx + yy), 0.0f};

    // vf10 = vf14*vec.x + vf15*vec.y + vf16*vec.z + vf0*vec.w
    vec4f acc = vmulabc_x(vf14, vf8);
    acc = vmaddabc_y(acc, vf15, vf8);
    acc = vmaddabc_z(acc, vf16, vf8);
    vec4f vf10 = vmaddbc_w(acc, VF00, vf8);

    // Store to stack (sqc2 vf10,0(sp))
    store(stackBuf, vf10);

    // jal 0x402abc88 — a0 = out, a1 = INCOMING geo pointer (forwarded untouched)
    GetGeometryPointerPosition(reinterpret_cast<float*>(output),
                               ::kernel::ps2mem::ps2ptr<::manager::GeometryPointer>(static_cast<uint32_t>(geoPtr)));

    // vadd.xyz vf5,vf5,vf6 — xyz only; out.w stays as GetGeometryPointerPosition wrote it
    vec4f vf5 = load(output);
    vec4f vf6 = load(stackBuf);
    vf5 = vadd_xyz(vf5, vf6);
    store(output, vf5);
}

inline int32_t UnlinkSecureParentInfo(int32_t info);

// Exact port of charrootdyn_restoreposition (RETAIL MANAGER 0x40263490)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4025DD08 -- the unlink goes through UnlinkSecureParentInfo; the motion
// UPGRADED: mods -- charrootdyn_restoreposition is hookable
// gate is bit 25
inline void charrootdyn_restoreposition(uint8_t* output,  // s6
                                        uint8_t* obj,
                                        uint8_t* quat_in,  // s5
                                        uint8_t* vec_s2,   // s2
                                        uint8_t* vec_s4,   // s4 (t0)
                                        int flag_t1        // s3 (t1)
) {
    AOM_MOD_HOOK(charrootdyn_restoreposition, output, obj, quat_in, vec_s2, vec_s4, flag_t1);
    using namespace vu0;

    void* charaClassRaw = reinterpret_cast<void*>(::manager::GetCharacterClass(reinterpret_cast<uint8_t*>(obj)));
    ::manager::CharacterClass* const charaClass = reinterpret_cast<::manager::CharacterClass*>(charaClassRaw);
    uint8_t* curAnimSlot = reinterpret_cast<uint8_t*>(charaClassRaw) + 0x1c0;  // 400add50: addiu s0,s1,448

    int* flag_ptr = &charaClass->positionMemoryInfo.linked;
    if (flag_t1 == 0)
        (void)UnlinkSecureParentInfo(static_cast<int32_t>(
            reinterpret_cast<uintptr_t>(reinterpret_cast<uint8_t*>(&charaClass->positionMemoryInfo.geometryPointer))));
    if (*flag_ptr == 0)
        return;

    uint8_t* ptr =
        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(*reinterpret_cast<uint32_t*>(curAnimSlot)));
    uint32_t word = reinterpret_cast<::manager::MotionKind*>(ptr)->motionFlags;
    if (((word >> 25) & 1) == 0) {
        return;
    }

    if (flag_t1 == 0) {
        return;
    }

    alignas(16) float sp0[4];
    alignas(16) float sp10[4];
    alignas(16) float sp20[4];
    alignas(16) float sp30[4];

    // 400adda8/ac/b0/b4: negate XYZ of the t0 vector (lane w preserved), store to sp+0x30
    vec4f vf5 = load(vec_s4);
    vf5 = vmulbc_xyz_x(vf5, qmtc2(-1.0f));  // 0xbf800000 broadcast; xyz dest mask
    store(sp30, vf5);

    vec4f vf8 = load(sp30);

    vec4f vf11 = load(quat_in);

    const float qx = vf11.x, qy = vf11.y, qz = vf11.z, qw = vf11.w;
    const float xx = qx * qx, yy = qy * qy, zz = qz * qz;
    const float xy = qx * qy, xz = qx * qz, yz = qy * qz;
    const float wx = qw * qx, wy = qw * qy, wz = qw * qz;
    vec4f row0 = {1.0f - 2.0f * (yy + zz), 2.0f * (xy - wz), 2.0f * (xz + wy), 0.0f};
    vec4f row1 = {2.0f * (xy + wz), 1.0f - 2.0f * (xx + zz), 2.0f * (yz - wx), 0.0f};
    vec4f row2 = {2.0f * (xz - wy), 2.0f * (yz + wx), 1.0f - 2.0f * (xx + yy), 0.0f};

    // 400addbc/c0: row3 = basePos with .w := vf0.w = 1.0f
    vec4f vf18 = load(vec_s2);
    vf18.w = VF00.w;
    vec4f row3 = vf18;

    // 400ade24/28/2c/30: vmulabc.xyzw.x + vmaddabc.xyzw.y + vmaddabc.xyzw.z +
    //                    vmaddbc.xyzw.w vf10,vf18,vf8   (all four lanes)
    vec4f result = mat4_mul_vec4(row0, row1, row2, row3, vf8);
    store(sp10, result);

    GetGeometryPointerPosition(
        sp20, reinterpret_cast<::manager::GeometryPointer*>(&charaClass->positionMemoryInfo.geometryPointer));

    // 400ade4c/50/54/58: vsub.xyz vf5,vf5,vf6 -> sp+0x00 (lane w = sp+0x20's w, preserved)
    vec4f vf5_a = load(sp20);
    vec4f vf6_a = load(sp10);
    vec4f diff = {vf5_a.x - vf6_a.x, vf5_a.y - vf6_a.y, vf5_a.z - vf6_a.z, vf5_a.w};
    store(sp0, diff);

    // 400ade5c/60/64/68: vadd.xyz vf5,vf5,vf6 -> 0(s6)   (lane w = basePos.w, preserved)
    vec4f vf5_b = load(vec_s2);
    vec4f vf6_b = load(sp0);
    vec4f sum = vadd_xyz(vf5_b, vf6_b);
    store(output, sum);
}

float GetPointDistanceFromPlane(const float*, const float*);

extern "C" int32_t aomcc_avgNormal_execPlaneJudge(uint32_t ps2CodeWord,
                                                  ::manager::GeometryPointer* a0);  // link_bridges.h

// Exact port of charrootdyn_checkSlopeLimit (RETAIL MANAGER 0x402638B8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4025E398 -- takes the geometry pointer and the limit-mode record; the
// threshold is iosGetTableCos(0x2AAA), mode 2 fails outright and the record's judge word is asked before mode 1
// UPGRADED: mods -- charrootdyn_checkSlopeLimit is hookable
inline int32_t charrootdyn_checkSlopeLimit(::manager::GeometryPointer* geo, const float* quat, const float* pos,
                                           const int32_t* limit) {
    AOM_MOD_HOOK(charrootdyn_checkSlopeLimit, geo, quat, pos, limit);
    using namespace vu0;
    const int32_t mode = limit[0];
    vec4f r0, r1, r2;
    quat_matrix_rows(vmulbc_xyz_x(load(quat), vsubbc_w(VF00, VF00)), r0, r1, r2);
    const float* const plane = GetGeometryPointerSurfacePlane(geo);
    const vec4f vf8 = load(plane);
    vec4f acc = vmulabc_x(r0, vf8);
    acc = vmaddabc_y(acc, r1, vf8);
    acc = vmaddabc_z(acc, r2, vf8);
    const vec4f local = vmaddbc_w(acc, VF00, vf8);
    if (!(local.y < ::kernel::iosGetTableCos(0x2AAA))) {
        return 1;
    }
    if (mode == 2) {
        return 0;
    }
    const uint32_t judge = static_cast<uint32_t>(limit[2]);
    if (judge != 0 && aomcc_avgNormal_execPlaneJudge(judge, geo) == 0) {
        return 0;
    }
    if (mode != 1) {
        return 1;
    }
    return (0.0f < GetPointDistanceFromPlane(plane, pos)) ? 0 : 1;
}

inline void GetMatrixFromQuatPos(float* outMatrix, const float* quatPos);
// Exact port of charrootdyn_getLocalOffsetFromParentGPwithGPCoordinate (PREVIEW MANAGER 0x4025f090):
// UPGRADED: mods -- charrootdyn_getLocalOffsetFromParentGPwithGPCoordinate is hookable
inline void charrootdyn_getLocalOffsetFromParentGPwithGPCoordinate(uint8_t* out, ::manager::GeometryPointer* param_a1,
                                                                   uint8_t* in) {
    AOM_MOD_HOOK(charrootdyn_getLocalOffsetFromParentGPwithGPCoordinate, out, param_a1, in);
    using namespace vu0;

    alignas(16) float sp0[2][4];  // quat, pos: GetGeometryPointerQuatPos writes both
    alignas(16) float sp20[4][4];
    alignas(16) float sp60[4][4];

    GetGeometryPointerQuatPos(sp0[0], param_a1);
    GetMatrixFromQuatPos(sp20[0], sp0[0]);

    // 400af0c8/cc/d0/d4: vf28 = (-t.x, -t.y, -t.z, 0), t = the matrix row 3 at s0+48.
    vec4f vf24_row3 = load(sp20[3]);
    const float negOne = VF00.x - VF00.w;  // vsubbc.x.w vf25,vf0,vf0 -> -1.0
    vec4f vf28 = {vf24_row3.x * negOne, vf24_row3.y * negOne, vf24_row3.z * negOne, 0.0f};

    // 400af0d8/dc/e0: lq t0/t1/t2 from s0+0/16/32 — the three rotation rows.
    vec4f row0 = load(sp20[0]);
    vec4f row1 = load(sp20[1]);
    vec4f row2 = load(sp20[2]);

    // 400af0e4-400af110: the 4x4 transpose; t3 (= column 3) is computed and discarded.
    vec4f r3 = VF00;  // (0,0,0,1)
    vec4f col0 = {row0.x, row1.x, row2.x, r3.x};
    vec4f col1 = {row0.y, row1.y, row2.y, r3.y};
    vec4f col2 = {row0.z, row1.z, row2.z, r3.z};

    // 400af114/118/11c/120: vf29 = transpose * vf28 ; 400af124/128 force lane w to 1.0
    vec4f accT = vmulabc_x(col0, vf28);
    accT = vmaddabc_y(accT, col1, vf28);
    accT = vmaddabc_z(accT, col2, vf28);
    vec4f vf29 = vmaddbc_w(accT, VF00, vf28);  // vf28.w == 0 -> adds nothing
    vf29.w = vf29.w - vf29.w;                  // vsub.w vf29,vf29,vf29
    vf29.w = vf29.w + VF00.w;                  // vadd.w vf29,vf29,vf0 -> 1.0

    // 400af12c/130/134/138: sqc2 vf24/vf25/vf26/vf29 -> v0+0/16/32/48 (v0 = sp+0x60)
    store(sp60[0], col0);
    store(sp60[1], col1);
    store(sp60[2], col2);
    store(sp60[3], vf29);

    vec4f vf8_in = load(in);

    // 400af140-15c: out = inverseMatrix * in, reloading the rows from sp+0x60.
    vec4f i0 = load(sp60[0]);
    vec4f i1 = load(sp60[1]);
    vec4f i2 = load(sp60[2]);
    vec4f i3 = load(sp60[3]);
    vec4f acc_mv = vmulabc_x(i0, vf8_in);            // vmulabc.xyzw.x  ACC,vf14,vf8
    acc_mv = vmaddabc_y(acc_mv, i1, vf8_in);         // vmaddabc.xyzw.y ACC,vf15,vf8
    acc_mv = vmaddabc_z(acc_mv, i2, vf8_in);         // vmaddabc.xyzw.z ACC,vf16,vf8
    vec4f vf10_out = vmaddbc_w(acc_mv, i3, vf8_in);  // vmaddbc.xyzw.w  vf10,vf17,vf8

    store(out, vf10_out);
}

// Exact port of charrootdyn_setFallDownLandingOffset (RETAIL MANAGER 0x402648E0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4025F180 -- character class offsets
// UPGRADED: mods -- charrootdyn_setFallDownLandingOffset is hookable
inline void charrootdyn_setFallDownLandingOffset(::manager::CharacterClass* charClass,
                                                 ::manager::GeometryPointer* geoPtr) {
    AOM_MOD_HOOK(charrootdyn_setFallDownLandingOffset, charClass, geoPtr);
    // 402648f0/402648f8: the out buffer is a FULL QUAD -- the callee's last instruction is
    // `sqc2 vf10,0(s2)`, 16 bytes.
    alignas(16) float offset[4];

    uint8_t* in = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(charClass->layout.posPtr.addr));

    charrootdyn_getLocalOffsetFromParentGPwithGPCoordinate(reinterpret_cast<uint8_t*>(offset), geoPtr, in);

    // 40264900-40264918: .y, then .x, then .z.  Only 12 of the 16 bytes are written back;
    // the quad's w lane at charClass+0xA8C is parentPointXZFitGpChangeJudgeFunc.
    float* dst = charClass->fallDownLandingOffset;
    dst[1] = offset[1];
    dst[0] = offset[0];
    dst[2] = offset[2];
}

void charrootdyn_getInterpPoint(float* output, const float* a, const float* b, float t);
void GetGeometryPointerWithCollisionDBDataGlobalPoint(::manager::GeometryPointer* out, const int32_t* collResult,
                                                      const float* targetPoint);

inline void SetGeometryPointerGlobalState(::manager::GeometryPointer* dst, const uint32_t* src1, const uint32_t* src2);
inline int32_t UnlinkSecureParentInfo(int32_t info);
inline int32_t LinkSecureParentInfoByDBPos(int32_t info, const int32_t* dbPos, const float* targetPoint);

// Exact port of charrootdyn_memoryposition (RETAIL MANAGER 0x40264E08)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4025F6C0 -- the memory record is relinked through the secure parent info
// calls, gated on layout bit 25 and its own link flag; off a ground parent the point is set without a link
// UPGRADED: mods -- charrootdyn_memoryposition is hookable
inline int charrootdyn_memoryposition(float time_scale, uint8_t* obj, const float* vec1, const float* vec2,
                                      const float* vec3) {
    AOM_MOD_HOOK(charrootdyn_memoryposition, time_scale, obj, vec1, vec2, vec3);
    using namespace vu0;

    ::manager::CharacterClass* character = ::manager::GetCharacterClass(reinterpret_cast<uint8_t*>(obj));
    const int32_t record = static_cast<int32_t>(reinterpret_cast<uintptr_t>(&character->positionMemoryInfo));

    charrootdyn_getInterpPoint(&character->memoryPosition[0], vec3, &character->memoryPosition[0], time_scale);

    const ::manager::MotionKind* layoutPtr = character->animation.curAnimation.get();
    if (((layoutPtr->motionFlags >> 25) & 1u) == 0) {
        UnlinkSecureParentInfo(record);
        return 0;
    }
    if (character->positionMemoryInfo.linked != 0)
        return 0;
    if (!(1.0f <= time_scale))
        return 0;

    alignas(16) float targetPoint[4];
    alignas(16) float sp16[4];
    // vmulbc.xyz.x: w keeps vec3's w, which the final vmaddbc.xyzw.w reads.
    store(sp16, vmulbc_xyz_x(load(vec3), qmtc2(-1.0f)));

    // Reload negated vector
    vec4f vf8 = load(sp16);
    vec4f vf18 = load(vec2);  // da720000 lqc2 vf18,0(s3)
    vf18.w = VF00.w;          // 4a32033c vmove.w vf18,vf0
    vec4f vf12 = vaddbc_xyz_w(VF00, VF00);
    vec4f vf11 = load(vec1);  // da8b0000 lqc2 vf11,0(s4)
    // vmr32.w vf14/vf15/vf16,vf0 -- ONLY lane .w written (= vf0.x = 0)
    vec4f vf14 = {0.0f, 0.0f, 0.0f, vmr32(VF00).w};
    vec4f vf15 = {0.0f, 0.0f, 0.0f, vmr32(VF00).w};
    vec4f vf16 = {0.0f, 0.0f, 0.0f, vmr32(VF00).w};

    // Every op below is DEST-MASKED .xyz, so the destination keeps its own previous .w.
    // The three rows feed vmulabc.xyzw.x / vmaddabc.xyzw.y /
    // vmaddabc.xyzw.z -- UNMASKED -- so vf14/15/16 .w are all LIVE.
    vec4f acc = vopmula(vf11, vf12);  // 4bcc5afe vopmula.xyz ACC,vf11,vf12
    vf11 = {acc.x, acc.y, acc.z, vf11.w};
    vec4f vf10 = vmadd_xyz(acc, vf11, vf12);
    vec4f vf13 = {vf11.x * vf10.x, vf11.y * vf10.y, vf11.z * vf10.z, 0.0f};

    acc = vopmula(vf11, vf10);  // 4bca5afe vopmula.xyz ACC,vf11,vf10
    vf15 = {acc.x + vf10.x * vf11.w, acc.y + vf10.y * vf11.w, acc.z + vf10.z * vf11.w, vf15.w};
    vf16 = {acc.x - vf10.x * vf11.w, acc.y - vf10.y * vf11.w, acc.z - vf10.z * vf11.w, vf16.w};

    acc = vopmula(vf13, vf12);  // 4bcc6afe vopmula.xyz ACC,vf13,vf12
    vec4f vf17 = vmadd_xyz(acc, vf13, vf12);

    acc = vopmula(vf15, vf12);  // 4bcc7afe vopmula.xyz ACC,vf15,vf12
    vf15 = {acc.x, acc.y, acc.z, vf15.w};

    vf14 = {vf12.x - vf17.x, vf12.y - vf17.y, vf12.z - vf17.z, vf14.w};

    vf17 = vmove_yz(vf17, vf14);
    vf14 = vmove_y(vf14, vf16);
    vf16 = vmove_y(vf16, vf15);
    vf15 = vmove_y(vf15, vf17);
    vf14 = vmove_z(vf14, vf15);
    vf15 = vmove_z(vf15, vf16);
    vf16 = vmove_z(vf16, vf17);

    // Matrix multiply: result = vf14*vf8.x + vf15*vf8.y + vf16*vf8.z + vf18*vf8.w
    acc = vmulabc_x(vf14, vf8);        // 4be871bc vmulabc.xyzw.x ACC,vf14,vf8
    acc = vmaddabc_y(acc, vf15, vf8);  // 4be878bd vmaddabc.xyzw.y ACC,vf15,vf8
    acc = vmaddabc_z(acc, vf16, vf8);  // 4be880be vmaddabc.xyzw.z ACC,vf16,vf8
    vf10 = vmaddbc_w(acc, vf18, vf8);  // 4be8928b vmaddbc.xyzw.w vf10,vf18,vf8

    store(targetPoint, vf10);

    const int32_t state = character->layout.geometryPointer.state;
    if (character->layout.hasGeometryPointer != 0 && static_cast<uint32_t>(state - 2) < 2u) {
        UnlinkSecureParentInfo(record);
        LinkSecureParentInfoByDBPos(record, reinterpret_cast<const int32_t*>(&character->layout.geometryPointer),
                                    targetPoint);
        return 1;
    }
    SetGeometryPointerGlobalState(
        reinterpret_cast<::manager::GeometryPointer*>(&character->positionMemoryInfo.geometryPointer),
        reinterpret_cast<const uint32_t*>(vec1), reinterpret_cast<const uint32_t*>(targetPoint));
    character->positionMemoryInfo.linked = 1;
    return 1;
}
