inline void GetQuaternionFromDir(float* outQuat, const float* fromDir, const float* toDir, int useAcos);

// Exact port of iosGetMatrixFromDirPosi (PREVIEW MANAGER 0x402AD790)
// UPGRADED: mods -- iosGetMatrixFromDirPosi is hookable
inline void iosGetMatrixFromDirPosi(float* outMatrix, const float* fromDir, const float* toDir, const float* position,
                                    int useAcos) {
    AOM_MOD_HOOK(iosGetMatrixFromDirPosi, outMatrix, fromDir, toDir, position, useAcos);
    using namespace vu0;

    alignas(16) float quat[4];  // the EE scratch quadword at sp+0
    GetQuaternionFromDir(quat, fromDir, toDir, useAcos);

    vec4f vf12 = {VF00.x + VF00.w, VF00.y + VF00.w, VF00.z + VF00.w, 0.0f};

    vec4f vf11 = load(quat);

    // 400fd7bc/c0/c4 vmr32.w vf14/vf15/vf16,vf0 — ONLY lane .w is written (= vf0.x = 0).  Each
    // register's .xyz is fully rewritten below (400fd7f4 / 400fd7dc / 400fd7e0) before any read,
    // so only the .w = 0 result of these three masked writes is observable.
    vec4f vf14 = {0.0f, 0.0f, 0.0f, vmr32(VF00).w};
    vec4f vf15 = {0.0f, 0.0f, 0.0f, vmr32(VF00).w};
    vec4f vf16 = {0.0f, 0.0f, 0.0f, vmr32(VF00).w};

    vec4f ACC = vopmula(vf11, vf12);
    vf11.x = ACC.x + VF00.x * VF00.x;
    vf11.y = ACC.y + VF00.y * VF00.y;
    vf11.z = ACC.z + VF00.z * VF00.z;  // vf11 = (q.y, q.z, q.x, q.w)

    vec4f vf10;
    vf10.x = ACC.x + vf11.x * vf12.x;
    vf10.y = ACC.y + vf11.y * vf12.y;
    vf10.z = ACC.z + vf11.z * vf12.z;
    vf10.w = 0.0f;  // .xyz dest mask; .w never written nor read

    vec4f vf13 = {vf11.x * vf10.x, vf11.y * vf10.y, vf11.z * vf10.z, 0.0f};

    ACC = vopmula(vf11, vf10);
    vf15.x = ACC.x + vf10.x * vf11.w;
    vf15.y = ACC.y + vf10.y * vf11.w;
    vf15.z = ACC.z + vf10.z * vf11.w;
    vf16.x = ACC.x - vf10.x * vf11.w;
    vf16.y = ACC.y - vf10.y * vf11.w;
    vf16.z = ACC.z - vf10.z * vf11.w;

    ACC = vopmula(vf13, vf12);
    vec4f vf17;
    vf17.x = ACC.x + vf13.x * vf12.x;
    vf17.y = ACC.y + vf13.y * vf12.y;
    vf17.z = ACC.z + vf13.z * vf12.z;
    vf17.w = 0.0f;  // .xyz dest mask; .w never written nor read

    ACC = vopmula(vf15, vf12);
    vf15.x = ACC.x + VF00.x * VF00.x;
    vf15.y = ACC.y + VF00.y * VF00.y;
    vf15.z = ACC.z + VF00.z * VF00.z;

    vf14.x = vf12.x - vf17.x;
    vf14.y = vf12.y - vf17.y;
    vf14.z = vf12.z - vf17.z;

    // 400fd7f8-400fd810: the lane shuffle, in binary order (each vmove reads current values).
    vf17 = vmove_yz(vf17, vf14);
    vf14 = vmove_y(vf14, vf16);
    vf16 = vmove_y(vf16, vf15);
    vf15 = vmove_y(vf15, vf17);
    vf14 = vmove_z(vf14, vf15);
    vf15 = vmove_z(vf15, vf16);
    vf16 = vmove_z(vf16, vf17);

    // 400fd814/818/81c sqc2 vf14/vf15/vf16,0/16/32(s0)
    store(reinterpret_cast<uint8_t*>(outMatrix) + 0, vf14);
    store(reinterpret_cast<uint8_t*>(outMatrix) + 16, vf15);
    store(reinterpret_cast<uint8_t*>(outMatrix) + 32, vf16);

    store(reinterpret_cast<uint8_t*>(outMatrix) + 48, VF00);
    // ... 400fd828 lq v1,0(s1) ; 400fd834 sq v1,0(v0) — then fully overwritten by a3's quadword
    // (all four lanes, including .w, are copied here).
    std::memcpy(reinterpret_cast<uint8_t*>(outMatrix) + 48, position, 16);
    // 400fd82c/830 lui at,0x3f80 ; mtc1 at,f0 ; 400fd83c swc1 f0,60(s0)
    outMatrix[15] = 1.0f;  // 0x3f800000
}

// Forward declaration for task creation

// Exact port of GetMoveVectorOnWV (PREVIEW MANAGER 0x402ACE38)
// UPGRADED: mods -- GetMoveVectorOnWV is hookable
inline void GetMoveVectorOnWV(float scale,                // f12 (saved in f20)
                              uint8_t* out,               // a0: output vec4
                              const uint8_t* inVector,    // a1: vec4 rotated by the yaw matrix
                              const uint8_t* srcVector,   // a2: vec4 whose .y (times -scale) becomes out[1]
                              const uint8_t* worldMatrix  // a3: 4x4 matrix (64 bytes)
) {
    AOM_MOD_HOOK(GetMoveVectorOnWV, scale, out, inVector, srcVector, worldMatrix);
    using namespace vu0;

    // ---- 400fce3c-400fce6c: sp+0x00 = (-scale) * srcVector.xyz, .w = srcVector.w -------------
    alignas(16) float negScaled[4];  // sp+0x00
    {
        vec4f vf6 = qmtc2(-scale);
        vec4f vf5 = load(srcVector);   // 400fce60 lqc2 vf5,0(a2)
        vf5 = vmulbc_xyz_x(vf5, vf6);  // 400fce68 vmulbc.xyz.x — .w PRESERVED
        store(negScaled, vf5);         // 400fce6c sqc2 vf5,0(sp)
    }

    // ---- 400fce74-400fcee4: sp+0x50 = inverse of worldMatrix ---------------------------------
    alignas(16) float invMat[16];  // sp+0x50
    {
        const float minusOne = VF00.x - VF00.w;
        vec4f vf24 = load(worldMatrix + 0x30);  // 400fce74 lqc2 vf24,48(a3)
        vec4f vf28 = {vf24.x * minusOne, vf24.y * minusOne, vf24.z * minusOne, 0.0f};

        // 400fce84-400fceb0: the R5900 MMI 4x4 transpose idiom over
        //   [row0, row1, row2, vf0] with vf0 = (0,0,0,1) supplied by 400fce90 `qmfc2 t3,vf0`.
        vec4i t0 = load_i(worldMatrix + 0x00);
        vec4i t1 = load_i(worldMatrix + 0x10);
        vec4i t2 = load_i(worldMatrix + 0x20);
        vec4i t3;
        {
            const vec4f vf0c = VF00;
            std::memcpy(&t3, &vf0c, 16);
        }  // qmfc2 t3,vf0
        const vec4i t4 = pextlw(t1, t0);  // 400fce94
        const vec4i t5 = pextuw(t1, t0);  // 400fce98
        const vec4i t6 = pextlw(t3, t2);  // 400fce9c
        const vec4i t7 = pextuw(t3, t2);  // 400fcea0
        const vec4i c0 = pcpyld(t6, t4);  // 400fcea4 -> column 0
        const vec4i c1 = pcpyud(t4, t6);  // 400fcea8 -> column 1
        const vec4i c2 = pcpyld(t7, t5);  // 400fceac -> column 2
        // 400fceb0 `pcpyud t3,t5,t7` computes column 3 but it is NEVER transferred to a VF
        // register, so it is dead; the sqc2 at 400fcee4 stores vf29 there instead.
        vec4f vf25, vf26;
        std::memcpy(&vf24, &c0, 16);  // 400fceb4 qmtc2 t0,vf24
        std::memcpy(&vf25, &c1, 16);  // 400fceb8 qmtc2 t1,vf25
        std::memcpy(&vf26, &c2, 16);  // 400fcebc qmtc2 t2,vf26

        // 400fcec0-400fcecc: vf29 = c0*vf28.x + c1*vf28.y + c2*vf28.z + vf0*vf28.w  (all xyzw
        // dest masks).  vf28.w is 0, so the last term contributes nothing.
        vec4f acc = vmulabc_x(vf24, vf28);
        acc = vmaddabc_y(acc, vf25, vf28);
        acc = vmaddabc_z(acc, vf26, vf28);
        vec4f vf29 = vmaddbc_w(acc, VF00, vf28);
        vf29.w = vf29.w - vf29.w;  // 400fced0 vsub.w vf29,vf29,vf29
        vf29.w = vf29.w + VF00.w;  // 400fced4 vadd.w vf29,vf29,vf0 -> 1.0f

        store(invMat + 0, vf24);   // 400fced8 sqc2 vf24,0(a1)
        store(invMat + 4, vf25);   // 400fcedc
        store(invMat + 8, vf26);   // 400fcee0
        store(invMat + 12, vf29);  // 400fcee4
    }

    // ---- 400fcee8-400fcf18: sp+0x90 = ZUnitVector transformed by the inverse matrix -----------
    alignas(16) float dirVec[4];  // sp+0x90
    {
        const vec4f vf8 = load(::ZUnitVector);  // 400fcef4 lqc2 vf8,0(v0)
        const vec4f vf14 = load(invMat + 0);    // 400fcef8-400fcf04
        const vec4f vf15 = load(invMat + 4);
        const vec4f vf16 = load(invMat + 8);
        const vec4f vf17 = load(invMat + 12);
        vec4f acc = vmulabc_x(vf14, vf8);              // 400fcf08
        acc = vmaddabc_y(acc, vf15, vf8);              // 400fcf0c
        acc = vmaddabc_z(acc, vf16, vf8);              // 400fcf10
        const vec4f vf10 = vmaddbc_w(acc, vf17, vf8);  // 400fcf14
        store(dirVec, vf10);                           // 400fcf18 sqc2 vf10,0(a0)
    }

    const float y0 = dirVec[1];

    // 400fcf28-400fcf68: |y0| > 0.7069999575614929 selects the alternate reference axis.
    constexpr float kThreshold = 0.7069999575614929f;  // 0x3f34fdf3 (and 0xbf34fdf3 negated)
    bool useAlt;
    if (y0 < 0.0f) {                  // 400fcf28 c.olt.s f2,f0(=0) ; 400fcf2c BC1F
        useAlt = (y0 < -kThreshold);  // 400fcf40 c.olt.s f2,f0 ; 400fcf44 BC1T
    } else {
        useAlt = (kThreshold < y0);  // 400fcf64 c.olt.s f0,f2 ; 400fcf68 BC1F
    }

    if (useAlt) {
        // ---- 400fcf70-400fcfc8 (shared by both arms; v1 was loaded in the 400fcf2c delay slot)
        // The reloc names YUnitVectorInv = (0,-1,0,0).
        const vec4f vf8 = load(::YUnitVectorInv);  // 400fcf70 lqc2 vf8,0(v1)
        const vec4f vf14 = load(invMat + 0);       // 400fcf74-400fcf80
        const vec4f vf15 = load(invMat + 4);
        const vec4f vf16 = load(invMat + 8);
        const vec4f vf17 = load(invMat + 12);
        vec4f acc = vmulabc_x(vf14, vf8);              // 400fcf84
        acc = vmaddabc_y(acc, vf15, vf8);              // 400fcf88
        acc = vmaddabc_z(acc, vf16, vf8);              // 400fcf8c
        const vec4f vf10 = vmaddbc_w(acc, vf17, vf8);  // 400fcf90
        store(dirVec, vf10);                           // 400fcf94 sqc2 vf10,0(a0)

        // 400fcf98-400fcfb4: f1 = (y0 < 0) ? -1.0f : +1.0f   (400fcfa8 BC1T keeps the -1.0f)
        const float flip = (y0 < 0.0f) ? -1.0f : 1.0f;
        vec4f vf5 = load(dirVec);              // 400fcfbc lqc2 vf5,0(a0)
        vf5 = vmulbc_xyz_x(vf5, qmtc2(flip));  // 400fcfc4 vmulbc.xyz.x — .w PRESERVED
        store(dirVec, vf5);                    // 400fcfc8 sqc2 vf5,0(a0)
    }

    dirVec[1] = 0.0f;
    {
        vec4f vf5 = load(dirVec);               // 400fcfdc lqc2 vf5,0(a0)
        vf5 = vmulbc_xyz_x(vf5, qmtc2(-1.0f));  // 400fcfe4 vmulbc.xyz.x (at = 0xbf80'0000)
        store(dirVec, vf5);                     // 400fcfe8 sqc2 vf5,0(a0)
    }

    // ---- 400fcfec-400fd00c: VU0 normalize of .xyz (NO length guard exists in the binary) ------
    {
        vec4f vf5 = load(dirVec);                                         // 400fcfec
        vec4f vf7 = {vf5.x * vf5.x, vf5.y * vf5.y, vf5.z * vf5.z, 0.0f};  // 400fcff0 vmul.xyz vf7,vf5,vf5
        vf7.w = VF00.w * vf7.x;
        vf7.w = vf7.w + VF00.w * vf7.y;
        vf7.w = vf7.w + VF00.w * vf7.z;
        const float Q = vrsqrt(VF00.w, vf7.w);  // 400fd000 vrsqrt Q,vf0w,vf7w
        vf5.x *= Q;
        vf5.y *= Q;
        vf5.z *= Q;
        store(dirVec, vf5);  // 400fd00c sqc2 vf5,0(a0)
    }

    // ---- 400fd010-400fd03c: sp+0x10 = UnitMatrix, then 4 patched scalars = a yaw matrix -------
    alignas(16) float yawMat[16];  // sp+0x10
    std::memcpy(yawMat, ::UnitMatrix, 64);
    {
        const float dirX = dirVec[0];
        const float dirZ = dirVec[2];
        const float negDirX = -dirX;
        yawMat[8] = dirX;
        yawMat[0] = dirZ;
        yawMat[10] = dirZ;
        yawMat[2] = negDirX;
    }

    // ---- 400fd040-400fd064: out = inVector (row vector) x yawMat -----------------------------
    {
        const vec4f vf8 = load(inVector);     // 400fd040 lqc2 vf8,0(s1)
        const vec4f vf14 = load(yawMat + 0);  // 400fd044-400fd050
        const vec4f vf15 = load(yawMat + 4);
        const vec4f vf16 = load(yawMat + 8);
        const vec4f vf17 = load(yawMat + 12);
        vec4f acc = vmulabc_x(vf14, vf8);              // 400fd054
        acc = vmaddabc_y(acc, vf15, vf8);              // 400fd058
        acc = vmaddabc_z(acc, vf16, vf8);              // 400fd05c
        const vec4f vf10 = vmaddbc_w(acc, vf17, vf8);  // 400fd060
        store(out, vf10);                              // 400fd064 sqc2 vf10,0(s0)
    }

    // ---- 400fd068-400fd078: out.xyz *= scale (f20 = the original f12) ------------------------
    {
        vec4f vf5 = load(out);                  // 400fd06c lqc2 vf5,0(s0)
        vf5 = vmulbc_xyz_x(vf5, qmtc2(scale));  // 400fd074 vmulbc.xyz.x — .w PRESERVED
        store(out, vf5);                        // 400fd078 sqc2 vf5,0(s0)
    }

    // ---- 400fd07c/400fd084: out[1] = sp+0x04 = (-scale) * srcVector[1] -----------------------
    std::memcpy(out + 4, &negScaled[1], 4);
}

inline int32_t GAMEUTIL_get_offset_position_by_option_space(float* outPos, const float* pos, const float* offset,
                                                            int32_t space, const float* axisX, const float* axisY,
                                                            const float* axisZ);

// Exact port of computeDirectionAngles (RETAIL MANAGER 0x4024C2E0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40247B78 -- radians to degrees is one multiply by 0x42652EE0
// UPGRADED: mods -- computeDirectionAngles is hookable
inline void computeDirectionAngles(float* outAngleXZ, float* outAngleYZ, const float* dirVector) {
    AOM_MOD_HOOK(computeDirectionAngles, outAngleXZ, outAngleYZ, dirVector);
    using namespace vu0;

    constexpr float EPS = 0.0009999999f;  // 0x3a83126e

    alignas(16) float A[4];  // sp+0x10 — half 1's private copy
    alignas(16) float B[4];  // sp+0x00 — half 2's private copy
    store(A, load(dirVector));
    store(B, load(dirVector));

    // ---- half 1: lane Y of copy A -> *outAngleXZ ------------------------------------------
    {
        const float t = A[1];
        // 0x40097b9c/ba8 + 0x40097bb8/bc0 + 0x40097bd8/be0: split on `d < 0`, where
        //   d = (t < 0) ? (-1 - t) : (t - 1)   == |t| - 1  (bit-identical either way).
        const float d = (t < 0.0f) ? (-1.0f - t) : (t - 1.0f);
        //  d <  0 -> 0x40097be8 block, gate is `d < -0.001`   (0x40097c30 c.olt.s f0,f1)
        //  d >= 0 -> 0x40097c48 block, gate is `+0.001 < d`   (0x40097c70/ca0 c.olt.s f1,f0)
        const bool doAngle = (d < 0.0f) ? (d < -EPS) : (EPS < d);
        if (doAngle) {
            // 0x40097c38 / 0x40097c78 (BC1TL delay slots) / 0x40097cac: sw zero,20(sp)
            A[1] = 0.0f;
            // 0x40097cb0-0x40097cd4: VU0 normalize of A.xyz, unguarded.
            vec4f vf5 = load(A);                                              // lqc2 vf5,0(v0)
            vec4f vf7 = {vf5.x * vf5.x, vf5.y * vf5.y, vf5.z * vf5.z, 0.0f};  // vmul.xyz
            vf7.w = vf7.x + vf7.y + vf7.z;                                    // .w-dest mul/madd chain
            const float Q = vrsqrt(VF00.w, vf7.w);                            // 0x40097cc8 vrsqrt Q,vf0w,vf7w
            vf5.x *= Q;
            vf5.y *= Q;
            vf5.z *= Q;     // vmulq.xyz (vwaitq)
            store(A, vf5);  // sqc2 vf5,0(v0)
            // 0x40097cd8/cdc/ce0: atan2(A.x, A.z) ; 0x40097cf8 * 57.29578
            const float r = ::kernel::iosGetATan2fExact(A[0], A[2]);
            *outAngleXZ = r * 0x1.ca5dc0p+5f;  // 0x42652EE0  // 0x40097d08 swc1 f0,0(s0)
        }
        // else: *outAngleXZ left untouched (0x40097c3c/c7c/ca4 jump to 0x40097d10).
    }

    // ---- half 2: lane X of copy B -> *outAngleYZ ------------------------------------------
    {
        // f1 = B.x, loaded in the delay slots 0x40097c40/c80/ca8/d0c ; 0x40097d1c mov.s f2,f1
        const float t = B[0];
        // 0x40097d14/d18 + 0x40097d28/d30 + 0x40097d48/d50 — same split as half 1.
        const float d = (t < 0.0f) ? (-1.0f - t) : (t - 1.0f);
        //  d <  0 -> 0x40097d58 block, gate `d < -0.001` (0x40097da0 c.olt.s f0,f1)
        //  d >= 0 -> 0x40097db8 block, gate `+0.001 < d` (0x40097de0/e10 c.olt.s f1,f0)
        const bool doAngle = (d < 0.0f) ? (d < -EPS) : (EPS < d);
        if (doAngle) {
            // 0x40097da8 / 0x40097de8 (BC1TL delay slots) / 0x40097e1c: sw zero,0(sp)
            B[0] = 0.0f;
            // 0x40097e20-0x40097e40: the identical VU0 normalize, on copy B.
            vec4f vf5 = load(B);
            vec4f vf7 = {vf5.x * vf5.x, vf5.y * vf5.y, vf5.z * vf5.z, 0.0f};
            vf7.w = vf7.x + vf7.y + vf7.z;
            const float Q = vrsqrt(VF00.w, vf7.w);  // 0x40097e34 vrsqrt Q,vf0w,vf7w
            vf5.x *= Q;
            vf5.y *= Q;
            vf5.z *= Q;
            store(B, vf5);
            // 0x40097e44/e48/e4c: atan2(B.y, B.z) ; 0x40097e64 * 57.29578
            const float r = ::kernel::iosGetATan2fExact(B[1], B[2]);
            *outAngleYZ = r * 0x1.ca5dc0p+5f;  // 0x42652EE0  // 0x40097e74 swc1 f0,0(s1)
        }
        // else: *outAngleYZ left untouched (0x40097dac/dec/e14 jump to 0x40097e7c).
    }
}
