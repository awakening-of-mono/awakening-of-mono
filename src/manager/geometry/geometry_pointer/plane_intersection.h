// Exact port of GetPlaneGlobalYFittingPoint (PREVIEW MANAGER 0x402AE000):
// UPGRADED: mods -- GetPlaneGlobalYFittingPoint is hookable
inline void GetPlaneGlobalYFittingPoint(float* o, const float* plane, const float* point) {
    AOM_MOD_HOOK(GetPlaneGlobalYFittingPoint, o, plane, point);
    o[0] = point[0];
    o[1] = point[1];
    o[2] = point[2];
    o[3] = point[3];
    o[1] = ::vu0::ps2_div(-(plane[0] * point[0] + plane[2] * point[2] + plane[3]), plane[1]);
}

// Exact port of MultiMatrixByPlane (PREVIEW MANAGER 0x402AE0D0):
// UPGRADED: mods -- MultiMatrixByPlane is hookable
inline void MultiMatrixByPlane(float* out, const float* mat, const float* plane) {
    AOM_MOD_HOOK(MultiMatrixByPlane, out, mat, plane);
    using namespace vu0;
    // Transform plane normal+distance by matrix (mat4*vec4)
    vec4f r0 = load(mat), r1 = load(mat + 4), r2 = load(mat + 8), r3 = load(mat + 12);
    vec4f p = load(plane);
    vec4f result = mat4_mul_vec4(r0, r1, r2, r3, p);
    store(out, result);
    // Recompute plane distance: out.w = plane.w - dot3(result, mat[3])
    // mat+48 = translation row (row 3 at offset 48 = 12 floats)
    vec4f trans = load(mat + 12);
    float d = result.x * trans.x + result.y * trans.y + result.z * trans.z;
    out[3] = plane[3] - d;
}

// Exact port of GetPlaneZTopYPlaneCoordQuaternion (PREVIEW MANAGER 0x402AE5A8)
// UPGRADED: mods -- GetPlaneZTopYPlaneCoordQuaternion is hookable
inline void GetPlaneZTopYPlaneCoordQuaternion(float* out, const float* plane) {
    AOM_MOD_HOOK(GetPlaneZTopYPlaneCoordQuaternion, out, plane);
    float topDir[4];
    GetPlaneTopDir(topDir, plane);                         // 0x402AE440
    kernel::GetQuaternionByAxisDirZY(out, topDir, plane);  // KERNEL 0x4000DC80
}

// Exact port of GetPlaneCrossPos (PREVIEW MANAGER 0x402AE6B0)
// UPGRADED: mods -- GetPlaneCrossPos is hookable
inline int GetPlaneCrossPos(float* out, const float* plane, const float* pA, const float* pB) {
    AOM_MOD_HOOK(GetPlaneCrossPos, out, plane, pA, pB);
    using namespace vu0;
    // The three distances are GetPointDistanceFromPlane (0x402AE0A0) inlined, instruction for instruction.
    const float dA = GetPointDistanceFromPlane(plane, pA);
    const float dB = GetPointDistanceFromPlane(plane, pB);
    if (ps2_fmul(dA, dB) < 0.0f) {
        const float den = ps2_fsub(dB, dA);
        if (!(den == 0.0f)) {                           // c.eq.s; bc1t @0x402ae72c
            const vec4f vf7 = qmtc2(ps2_div(dB, den));  // div.s f0,f2,f0
            const vec4f vf8 = vsubbc_x(VF00, vf7);      // vsubbc.w.x: only .w is read
            vec4f r = vmaddbc_xyz_w(vmulabc_x(load(pA), vf7), load(pB), vf8);
            r.w = pA[3];
            store(out, r);
            return 1;
        }
    }
    const float* closer = pA;
    const float absA = dA < 0.0f ? -dA : dA;
    const float absB = dB < 0.0f ? -dB : dB;
    if (!(absA < absB))
        closer = pB;  // 0x402AE79C bc1fl, delay v1 = a2
    vec4f off = vmulbc_xyz_x(load(plane), qmtc2(-GetPointDistanceFromPlane(plane, closer)));  // neg.s @0x402ae7d0
    off.w = 0.0f;                                                                             // sw zero,12(sp)
    store(out, vadd_xyz(load(closer), off));
    return 0;
}

// Exact port of GetPlaneFrom3Position (PREVIEW MANAGER 0x402AE968):
// UPGRADED: mods -- GetPlaneFrom3Position is hookable
inline void GetPlaneFrom3Position(float* o, const float* a, const float* b, const float* c) {
    AOM_MOD_HOOK(GetPlaneFrom3Position, o, a, b, c);
    using namespace vu0;
    vec4f va = load(a), vb = load(b), vc = load(c);
    vec4f edge1 = vsub(vb, va);
    vec4f edge2 = vsub(vc, va);
    vec4f normal = cross3(edge1, edge2);
    // neg.s of the VU0-rounded chain at 0x400fe9b0..0x400fe9cc, the sum GetPointDistanceFromPlane forms.
    float d = -ps2_fadd(ps2_fadd(ps2_fmul(normal.x, va.x), ps2_fmul(normal.y, va.y)), ps2_fmul(normal.z, va.z));
    o[0] = normal.x;
    o[1] = normal.y;
    o[2] = normal.z;
    o[3] = d;
}

// Exact port of GetCrossPositionOf3Plane (PREVIEW MANAGER 0x402ae9e0):
// UPGRADED: mods -- GetCrossPositionOf3Plane is hookable
inline void GetCrossPositionOf3Plane(float* out, const float* p1, const float* p2, const float* p3) {
    AOM_MOD_HOOK(GetCrossPositionOf3Plane, out, p1, p2, p3);
    float a = p2[1] * p3[2] - p3[1] * p2[2];
    float b = p2[0] * p3[2] - p3[0] * p2[2];
    float c = p2[0] * p3[1] - p3[0] * p2[1];
    float d = p2[3] * p3[2] - p3[3] * p2[2];
    float e = p2[3] * p3[1] - p3[3] * p2[1];
    float f = p2[0] * p3[3] - p3[0] * p2[3];
    float invDet = ::vu0::ps2_div(1.0f, (p1[0] * a - p1[1] * b + p1[2] * c));
    out[0] = (p1[1] * d - p1[3] * a - p1[2] * e) * invDet;
    out[1] = (p1[3] * b - p1[0] * d - p1[2] * f) * invDet;
    out[2] = (p1[1] * f + p1[0] * e - p1[3] * c) * invDet;
    out[3] = 1.0f;
}
