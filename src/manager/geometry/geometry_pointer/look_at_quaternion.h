// Exact port of GetTargetLookAtQuaternionOnBase (PREVIEW MANAGER 0x402AEAF8)
// UPGRADED: mods -- GetTargetLookAtQuaternionOnBase is hookable
inline void GetTargetLookAtQuaternionOnBase(void* outQuat, const void* a1, const void* a2, const void* a3,
                                            const void* t0, const void* t1, const void* t2, const void* t3,
                                            const void* stack0, const void* stack8) {
    AOM_MOD_HOOK(GetTargetLookAtQuaternionOnBase, outQuat, a1, a2, a3, t0, t1, t2, t3, stack0, stack8);
    using namespace vu0;

    // Each matrix below is the inlined quat_matrix_rows block with row 3 = vf0, and each product
    // the vmulabc.x / vmaddabc.y / vmaddabc.z / vmaddbc.w row multiply.

    // 400feb38..400feb44 -- sp+0.  vsub.xyzw, so .w is a1.w - a3.w and it is read again below.
    vec4f dvec = vsub(load(a1), load(a3));
    // 400feb48..400feb64 -- sp+16.  vmulbc.xyz.x by the -1.0f that 400feb48 builds in f0.
    vec4f negT1 = vmulbc_xyz_x(load(t1), qmtc2(-1.0f));

    // 400feb68..400feb98: vmul.xyz / vaddbc.x.y / vaddbc.x.z, then sqrt.s and div.s.
    const float lenSq = dot3(dvec, dvec);
    float invLen = ::vu0::ps2_div(1.0f, ::vu0::ps2_sqrt(lenSq));
    // 400feb9c..400febc8 -- the same three lanes through vmulabc.w / vsqrt Q, then div.s.
    vec4f t1v = load(t1);
    float invT1 = ::vu0::ps2_div(1.0f, vsqrt(dot3(t1v, t1v)));

    // 400febcc..400febf0: the dot sums through ACC with vf0.x = 0 and vf7.x = 1.
    vec4f t0v = load(t0);
    float b = ::vu0::ps2_fmul(dot3(negT1, t0v), invT1);
    // 400febf4..400fec28 -- the positive root of |t0 + s*t1| = |dvec|, in units of |t1|.
    float t0Sq = dot3(t0v, t0v);
    float scale = ::vu0::ps2_fmul(
        ::vu0::ps2_fadd(b, ::vu0::ps2_sqrt(::vu0::ps2_fadd(::vu0::ps2_fsub(::vu0::ps2_fmul(b, b), t0Sq), lenSq))),
        invT1);

    // 400fec2c..400fec4c -- sp+144, sp+128
    vec4f scaledT1 = vmulbc_xyz_x(load(t1), qmtc2(scale));
    vec4f reach = vadd_xyz(load(t0), scaledT1);
    // 400fec50..400fec60 -- sp+32
    alignas(16) float reachDir[4];
    store(reachDir, vmulbc_xyz_x(reach, qmtc2(invLen)));

    // 400fec64..400fece8 -- sp+160 = conj(a2), then its three matrix rows at sp+64..sp+112.
    vec4f m1[3];
    quat_matrix_rows(vmulbc_xyz_x(load(a2), qmtc2(-1.0f)), m1[0], m1[1], m1[2]);

    // 400fecf0..400fed2c -- sp+48
    alignas(16) float localDir[4];
    store(localDir, vmulbc_xyz_x(dvec, qmtc2(invLen)));
    store(localDir, mat4_mul_vec4(m1[0], m1[1], m1[2], VF00, load(localDir)));

    // 400fed30..400fed44
    ::kernel::GetDifferencialQuaternionWithNoRegularize(reinterpret_cast<float*>(outQuat), localDir, reachDir,
                                                        ::YUnitVector);

    // 400fed48..400fed64
    if (t2 == nullptr && t3 == nullptr)
        return;
    if (stack0 == nullptr && stack8 == nullptr)
        return;

    // 400fed68..400fedb0 -- sp+192
    alignas(16) float rollRef[4];
    if (t3 != nullptr)
        store(rollRef, mat4_mul_vec4(m1[0], m1[1], m1[2], VF00, load(t3)));
    else
        store(rollRef, load(t2));

    // 400fedb4..400fee50 -- sp+224..sp+272 from the quaternion the call above wrote; note this
    // one is NOT conjugated first, unlike the other three.
    vec4f m2[3];
    quat_matrix_rows(load(outQuat), m2[0], m2[1], m2[2]);
    store(rollRef, mat4_mul_vec4(m2[0], m2[1], m2[2], VF00, load(rollRef)));

    // 400fee54..400fef2c -- sp+208.  sp+464 and sp+288..sp+336 recompute conj(a2) and its rows.
    alignas(16) float upDir[4];
    if (stack8 != nullptr) {
        vec4f m3[3];
        quat_matrix_rows(vmulbc_xyz_x(load(a2), qmtc2(-1.0f)), m3[0], m3[1], m3[2]);
        store(upDir, mat4_mul_vec4(m3[0], m3[1], m3[2], VF00, load(stack8)));
    } else {
        store(upDir, load(stack0));
    }

    // 400fef30..400fef38
    alignas(16) float quat416[4];
    ::kernel::GetQuaternionByAxisDirZY(quat416, localDir, upDir);

    // 400fef3c..400feff4 -- sp+432 = conj(quat416), rows at sp+352..sp+400, product into sp+448.
    vec4f m4[3];
    quat_matrix_rows(vmulbc_xyz_x(load(quat416), qmtc2(-1.0f)), m4[0], m4[1], m4[2]);
    alignas(16) float rollRefLocal[4];
    store(rollRefLocal, mat4_mul_vec4(m4[0], m4[1], m4[2], VF00, load(rollRef)));

    // 400feff8..400ff01c: z cleared, then vmul.xyz / vmulabc.w by vf0.w / vrsqrt / vmulq.xyz.
    rollRefLocal[2] = 0.0f;  // afa001c8 sw zero,456(sp) -- the .z lane
    {
        const vec4f v = load(rollRefLocal);
        store(rollRefLocal, vmove_xyz(v, vmulq(v, vrsqrt(VF00.w, dot3(v, v)))));
    }

    // 400ff020..400ff070.  f12 takes sp+448's .x and f13 its .y; 0x47000000 is 32768.0f and the
    // divisor 0x40490FDA is pi one ulp low; `subu / sll 16 / sra 16` negates and truncates.
    float ang = ::kernel::iosGetATan2fExact(rollRefLocal[0], rollRefLocal[1]);
    std::int16_t rot =
        static_cast<std::int16_t>(-::vu0::ps2_cvt_w_s(::vu0::ps2_div(::vu0::ps2_fmul(ang, 32768.0f), 0x1.921fb4p+1f)));
    alignas(16) float quat176[4];
    ::kernel::SetQuaternionByAxisRotateV(quat176, rot, localDir);

    // 400ff074..400ff0a4 -- vf12 = *outQuat leads the vopmula.
    store(outQuat, quat_mul(load(outQuat), load(quat176)));
}

// Exact port of GetQuaternionFromDir (RETAIL MANAGER 0x402BCA68)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402AF7E8 -- the anti-parallel angle is 0x40490FDA, not 0x40490FD9
// UPGRADED: mods -- GetQuaternionFromDir is hookable
inline void GetQuaternionFromDir(float* outQuat, const float* fromDir, const float* toDir, int useAcos) {
    AOM_MOD_HOOK(GetQuaternionFromDir, outQuat, fromDir, toDir, useAcos);
    using namespace vu0;
    alignas(16) float axis[4];  // sp+0x00
    // 0x400FF814..824: dot = (x + y) + z of to*from, accumulated through ACC.
    const float dot = dot3(load(toDir), load(fromDir));
    if (1.0f <= dot) {  // 0x400FF838
        store(outQuat, VF00);
        return;
    }
    float angle;                                                  // f20
    if (dot <= -1.0f) {                                           // 0x400FF858
        angle = 0x1.921fb4p+1f;                                   // 0x40490FDA
        ::kernel::iosGetArbitraryUpVectorElement(axis, fromDir);  // 0x400FF870
    } else {
        angle = (useAcos != 0) ? ::kernel::iosGetACosf(dot)        // 0x400FF888
                               : ::kernel::iosGetACosfExact(dot);  // 0x400FF898
        const vec4f f = load(fromDir), t = load(toDir);
        vec4f c = vopmsub(vopmula(f, t), t, f);  // 0x400FF8AC/B0: from x to
        c.w = 0.0f;                              // vsub.w vf7,vf7,vf7
        store(axis, c);
    }
    const int32_t units =
        ::vu0::ps2_cvt_w_s(::vu0::ps2_div(::vu0::ps2_fmul(angle, 32768.0f), 0x1.921fb4p+1f));  // 0x40490FDA
    ::kernel::SetQuaternionByAxisRotateV(outQuat, static_cast<int16_t>(-units), axis);         // subu/sll/sra
}

// Exact port of GetOffsetPositionAxis (PREVIEW MANAGER 0x402AFB20)
// UPGRADED: mods -- GetOffsetPositionAxis is hookable
inline void GetOffsetPositionAxis(float* out, const float* pos, const float* offset, const float* axisX,
                                  const float* axisY, const float* axisZ) {
    AOM_MOD_HOOK(GetOffsetPositionAxis, out, pos, offset, axisX, axisY, axisZ);
    using namespace vu0;
    const float ox = offset[0], oy = offset[1], oz = offset[2];
    store(out, vadd_xyz(load(pos), vmulbc_xyz_x(load(axisX), vec4f{ox, ox, ox, ox})));
    store(out, vadd_xyz(load(out), vmulbc_xyz_x(load(axisY), vec4f{oy, oy, oy, oy})));
    store(out, vadd_xyz(load(out), vmulbc_xyz_x(load(axisZ), vec4f{oz, oz, oz, oz})));
}
