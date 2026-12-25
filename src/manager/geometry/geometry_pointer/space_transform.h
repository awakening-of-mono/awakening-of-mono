// Exact port of GetSpaceTransformMatrix (PREVIEW MANAGER 0x402AD850):
// UPGRADED: mods -- GetSpaceTransformMatrix is hookable
inline void GetSpaceTransformMatrix(float* outMat, const float* srcQuat, const float* srcPos, const float* dstQuat,
                                    const float* dstPos, float* outResult) {
    AOM_MOD_HOOK(GetSpaceTransformMatrix, outMat, srcQuat, srcPos, dstQuat, dstPos, outResult);
    using namespace vu0;
    // Build source inverse matrix: quat_to_matrix(conjugate(srcQuat)), translate by -srcPos
    float sx = srcQuat[0], sy = srcQuat[1], sz = srcQuat[2], sw = srcQuat[3];
    float sxx = sx * sx, syy = sy * sy, szz = sz * sz;
    float sxy = sx * sy, sxz = sx * sz, syz = sy * sz;
    float swx = sw * sx, swy = sw * sy, swz = sw * sz;

    // Source rotation matrix (transposed = inverse for unit quat)
    float srcR[16] = {1 - 2 * (syy + szz),
                      2 * (sxy + swz),
                      2 * (sxz - swy),
                      0,
                      2 * (sxy - swz),
                      1 - 2 * (sxx + szz),
                      2 * (syz + swx),
                      0,
                      2 * (sxz + swy),
                      2 * (syz - swx),
                      1 - 2 * (sxx + syy),
                      0,
                      0,
                      0,
                      0,
                      1};
    // Translate by -srcPos in rotated space
    float tx = -(srcR[0] * srcPos[0] + srcR[4] * srcPos[1] + srcR[8] * srcPos[2]);
    float ty = -(srcR[1] * srcPos[0] + srcR[5] * srcPos[1] + srcR[9] * srcPos[2]);
    float tz = -(srcR[2] * srcPos[0] + srcR[6] * srcPos[1] + srcR[10] * srcPos[2]);
    srcR[12] = tx;
    srcR[13] = ty;
    srcR[14] = tz;

    // Build destination matrix
    float dx = dstQuat[0], dy = dstQuat[1], dz = dstQuat[2], dw = dstQuat[3];
    float dxx = dx * dx, dyy = dy * dy, dzz = dz * dz;
    float dxy = dx * dy, dxz = dx * dz, dyz = dy * dz;
    float dwx = dw * dx, dwy = dw * dy, dwz = dw * dz;

    float dstR[16] = {1 - 2 * (dyy + dzz), 2 * (dxy + dwz),     2 * (dxz - dwy),     0,
                      2 * (dxy - dwz),     1 - 2 * (dxx + dzz), 2 * (dyz + dwx),     0,
                      2 * (dxz + dwy),     2 * (dyz - dwx),     1 - 2 * (dxx + dyy), 0,
                      dstPos[0],           dstPos[1],           dstPos[2],           1};

    // Multiply: outResult = srcInv * dst
    for (int r = 0; r < 4; r++) {
        for (int c = 0; c < 4; c++) {
            float sum = 0;
            for (int k = 0; k < 4; k++)
                sum += srcR[r + k * 4] * dstR[k + c * 4];
            outResult[r + c * 4] = sum;
        }
    }
}

// Exact port of GetSpaceTransformRotMatrix (PREVIEW MANAGER 0x402ADAB8):
// UPGRADED: mods -- GetSpaceTransformRotMatrix is hookable
inline void GetSpaceTransformRotMatrix(float* outMat, const float* srcQuat, const float* dstQuat) {
    AOM_MOD_HOOK(GetSpaceTransformRotMatrix, outMat, srcQuat, dstQuat);
    // Build source inverse rotation, multiply by destination rotation
    float sx = srcQuat[0], sy = srcQuat[1], sz = srcQuat[2], sw = srcQuat[3];
    float sxx = sx * sx, syy = sy * sy, szz = sz * sz;
    float sxy = sx * sy, sxz = sx * sz, syz = sy * sz;
    float swx = sw * sx, swy = sw * sy, swz = sw * sz;

    float srcR[16] = {1 - 2 * (syy + szz),
                      2 * (sxy + swz),
                      2 * (sxz - swy),
                      0,
                      2 * (sxy - swz),
                      1 - 2 * (sxx + szz),
                      2 * (syz + swx),
                      0,
                      2 * (sxz + swy),
                      2 * (syz - swx),
                      1 - 2 * (sxx + syy),
                      0,
                      0,
                      0,
                      0,
                      1};

    float dx = dstQuat[0], dy = dstQuat[1], dz = dstQuat[2], dw = dstQuat[3];
    float dxx = dx * dx, dyy = dy * dy, dzz = dz * dz;
    float dxy = dx * dy, dxz = dx * dz, dyz = dy * dz;
    float dwx = dw * dx, dwy = dw * dy, dwz = dw * dz;

    float dstR[16] = {1 - 2 * (dyy + dzz),
                      2 * (dxy + dwz),
                      2 * (dxz - dwy),
                      0,
                      2 * (dxy - dwz),
                      1 - 2 * (dxx + dzz),
                      2 * (dyz + dwx),
                      0,
                      2 * (dxz + dwy),
                      2 * (dyz - dwx),
                      1 - 2 * (dxx + dyy),
                      0,
                      0,
                      0,
                      0,
                      1};

    for (int r = 0; r < 4; r++) {
        for (int c = 0; c < 4; c++) {
            float sum = 0;
            for (int k = 0; k < 4; k++)
                sum += srcR[r + k * 4] * dstR[k + c * 4];
            outMat[r + c * 4] = sum;
        }
    }
}

// Exact port of GetTurnYAngleFromGlobalDir (PREVIEW MANAGER 0x402AF280)
// UPGRADED: mods -- GetTurnYAngleFromGlobalDir is hookable
inline float GetTurnYAngleFromGlobalDir(const float* quat, const float* refDir) {
    AOM_MOD_HOOK(GetTurnYAngleFromGlobalDir, quat, refDir);
    const float x = quat[0], y = quat[1], z = quat[2], w = quat[3];
    const float xx = x * x, yy = y * y, zz = z * z;
    const float xy = x * y, yz = y * z, zx = z * x;
    const float xw = x * w, yw = y * w, zw = z * w;
    const float r0[3] = {1.0f - (2.0f * zz + 2.0f * yy), 2.0f * xy - 2.0f * zw, 2.0f * zx + 2.0f * yw};
    const float r1[3] = {2.0f * xy + 2.0f * zw, 1.0f - (2.0f * xx + 2.0f * zz), 2.0f * yz - 2.0f * xw};
    const float r2[3] = {2.0f * zx - 2.0f * yw, 2.0f * yz + 2.0f * xw, 1.0f - (2.0f * yy + 2.0f * xx)};

    alignas(16) float local[4];  // sp+16
    local[0] = (r0[0] * refDir[0] + r0[1] * refDir[1]) + r0[2] * refDir[2];
    local[1] = (r1[0] * refDir[0] + r1[1] * refDir[1]) + r1[2] * refDir[2];
    local[2] = (r2[0] * refDir[0] + r2[1] * refDir[1]) + r2[2] * refDir[2];
    local[3] = refDir[3];

    alignas(16) float stab[4];                                          // sp+0
    ::kernel::iosGetStabXZVector(stab, local);                          // 0x402AF3B0
    const float angle = ::kernel::iosGetATan2fExact(stab[0], stab[2]);  // 0x402AF3BC
    return (angle * 180.0f) / 0x1.921fb4p+1f;                           // 0x40490FDA
}

// Exact port of GetXZVectorOnWV (PREVIEW MANAGER 0x402AD0A0):
// UPGRADED: mods -- GetXZVectorOnWV is hookable
inline void GetXZVectorOnWV(float* outVec, const float* matrix, const float* inVec) {
    AOM_MOD_HOOK(GetXZVectorOnWV, outVec, matrix, inVec);
    using namespace vu0;
    // Stack layout of the 176-byte frame (0x400fd0a0 `addiu sp,sp,-176`):
    float rotMat[16];  // sp+0x00  identity seed, then four patched slots
    float invMat[16];  // sp+0x40  the rigid inverse of `matrix` (a2 = sp+64 @0x400fd0b8)
    float workVec[4];  // sp+0x80  the work direction  (a0 = sp+128 @0x400fd134)

    const vec4f kNegOneX = {-1.0f, 0.0f, 0.0f, 0.0f};
    vec4f negT = vmulbc_xyz_x(load(matrix + 12), kNegOneX);
    negT.w = 0.0f;

    const vec4f col0 = {matrix[0], matrix[4], matrix[8], 0.0f};   // qmtc2 t0,vf24
    const vec4f col1 = {matrix[1], matrix[5], matrix[9], 0.0f};   // qmtc2 t1,vf25
    const vec4f col2 = {matrix[2], matrix[6], matrix[10], 0.0f};  // qmtc2 t2,vf26

    // 0x400fd108-0x400fd114, all dest=.xyzw:
    //   ACC  = col0 * negT.x ; ACC += col1 * negT.y ; ACC += col2 * negT.z
    //   vf29 = ACC + vf0 * negT.w      ->  -R^T * t
    vec4f invT = vmulabc_x(col0, negT);
    invT = vmaddabc_y(invT, col1, negT);
    invT = vmaddabc_z(invT, col2, negT);
    invT = vmaddbc_w(invT, VF00, negT);
    // 0x400fd118 `vsub` dest=.w -> .w = 0 ; 0x400fd11c `vadd.w vf29,vf29,vf0` -> .w = 0 + 1
    invT.w = 1.0f;

    store(invMat + 0, col0);
    store(invMat + 4, col1);
    store(invMat + 8, col2);
    store(invMat + 12, invT);

    const ::vu0::vec4f kZUnitVector = ::vu0::load(::ZUnitVector);
    const vec4f m0 = load(invMat + 0);
    const vec4f m1 = load(invMat + 4);
    const vec4f m2 = load(invMat + 8);
    const vec4f m3 = load(invMat + 12);
    {
        vec4f w = vmulabc_x(m0, kZUnitVector);  // 0x400fd150
        w = vmaddabc_y(w, m1, kZUnitVector);    // 0x400fd154
        w = vmaddabc_z(w, m2, kZUnitVector);    // 0x400fd158
        w = vmaddbc_w(w, m3, kZUnitVector);     // 0x400fd15c
        store(workVec, w);                      // 0x400fd160 sqc2 vf10,0(a0)
    }

    const float kThreshold = 0.70699996f;
    const float yComp = workVec[1];  // 0x400fd168 lwc1 f2,132(sp)
    bool useAltAxis;
    if (yComp < 0.0f) {  // 0x400fd170 c.olt.s f2,f0(=0) / 0x400fd174 bc1f
        // 0x400fd188 `c.olt.s f2,f0` with f0 = -kThreshold / 0x400fd18c bc1t
        useAltAxis = (yComp < -kThreshold);
    } else {
        // 0x400fd1ac `c.olt.s f0,f2` with f0 = +kThreshold / 0x400fd1b0 bc1f
        useAltAxis = (kThreshold < yComp);
    }

    if (useAltAxis) {
        const ::vu0::vec4f kYUnitVectorInv = ::vu0::load(::YUnitVectorInv);
        vec4f w = vmulabc_x(m0, kYUnitVectorInv);  // 0x400fd1cc
        w = vmaddabc_y(w, m1, kYUnitVectorInv);    // 0x400fd1d0
        w = vmaddabc_z(w, m2, kYUnitVectorInv);    // 0x400fd1d4
        w = vmaddbc_w(w, m3, kYUnitVectorInv);     // 0x400fd1d8
        store(workVec, w);                         // 0x400fd1dc

        // 0x400fd1e0-0x400fd210: f1 = -1.0f, replaced by +1.0f unless the ORIGINAL workVec.y
        // was negative (0x400fd1ec still compares the f2 captured at 0x400fd168), then
        // `vmulbc` dest=.xyz bc=.x scales the direction by it.
        const vec4f sign = {(yComp < 0.0f) ? -1.0f : 1.0f, 0.0f, 0.0f, 0.0f};
        store(workVec, vmulbc_xyz_x(load(workVec), sign));  // 0x400fd20c / 0x400fd210
    }

    // ---- 0x400fd214-0x400fd254: flatten into XZ, negate, normalise ----
    workVec[1] = 0.0f;  // 0x400fd21c sw zero,132(sp)
    // 0x400fd214/18 load 0xBF800000 = -1.0f; 0x400fd22c `vmulbc` dest=.xyz bc=.x negates
    // x, y and z (y was just zeroed, so only x and z change value).
    store(workVec, vmulbc_xyz_x(load(workVec), kNegOneX));  // 0x400fd22c / 0x400fd230
    {
        const vec4f v = load(workVec);               // 0x400fd234
        const vec4f sq = vmul(v, v);                 // 0x400fd238 vmul dest=.xyz
        vec4f acc = vmulabc_x(VF00, sq);             // 0x400fd23c dest=.w bc=.x
        acc = vmaddabc_y(acc, VF00, sq);             // 0x400fd240 dest=.w bc=.y
        const vec4f dot = vmaddbc_z(acc, VF00, sq);  // 0x400fd244 dest=.w bc=.z
        // 0x400fd248 `vrsqrt Q,vf0w,vf7w` = vf0.w / sqrt(dot.w); 0x400fd250 `vmulq` dest=.xyz
        const float q = vrsqrt(VF00.w, dot.w);
        vec4f n = vmulq(v, q);
        n.w = v.w;          // dest mask .xyz leaves .w alone
        store(workVec, n);  // 0x400fd254
    }

    rotMat[0] = 1.0f;
    rotMat[1] = 0.0f;
    rotMat[2] = 0.0f;
    rotMat[3] = 0.0f;
    rotMat[4] = 0.0f;
    rotMat[5] = 1.0f;
    rotMat[6] = 0.0f;
    rotMat[7] = 0.0f;
    rotMat[8] = 0.0f;
    rotMat[9] = 0.0f;
    rotMat[10] = 1.0f;
    rotMat[11] = 0.0f;
    rotMat[12] = 0.0f;
    rotMat[13] = 0.0f;
    rotMat[14] = 0.0f;
    rotMat[15] = 1.0f;

    // 0x400fd268 f0 = workVec.x (sp+128) ; 0x400fd26c f1 = workVec.z (sp+136)
    // 0x400fd270 f2 = -f0.  Then exactly four stores, and nothing else is touched:
    const float wx = workVec[0];
    const float wz = workVec[2];
    rotMat[8] = wx;
    rotMat[0] = wz;
    rotMat[10] = wz;
    rotMat[2] = -wx;

    // ---- 0x400fd284-0x400fd2a8: outVec = rotMat * inVec ----
    const vec4f in = load(inVec);
    const vec4f r0 = load(rotMat + 0);
    const vec4f r1 = load(rotMat + 4);
    const vec4f r2 = load(rotMat + 8);
    const vec4f r3 = load(rotMat + 12);
    vec4f out = vmulabc_x(r0, in);       // 0x400fd298
    out = vmaddabc_y(out, r1, in);       // 0x400fd29c
    out = vmaddabc_z(out, r2, in);       // 0x400fd2a0
    out = vmaddbc_w(out, r3, in);        // 0x400fd2a4
    store(outVec, out);                  // 0x400fd2a8 sqc2 vf10,0(s1)
}
