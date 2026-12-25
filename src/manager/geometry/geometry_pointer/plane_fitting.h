// Exact port of GetPlaneDistance (PREVIEW MANAGER 0x402AFA78):
// UPGRADED: mods -- GetPlaneDistance is hookable
inline float GetPlaneDistance(const float* plane, const float* point) {
    AOM_MOD_HOOK(GetPlaneDistance, plane, point);
    return plane[0] * point[0] + plane[1] * point[1] + plane[2] * point[2] + point[3];
}

// Exact port of GetYHeightOfPlaneXZProjection (PREVIEW MANAGER 0x402ae210):
// UPGRADED: mods -- GetYHeightOfPlaneXZProjection is hookable
inline float GetYHeightOfPlaneXZProjection(const float* plane, const float* point) {
    AOM_MOD_HOOK(GetYHeightOfPlaneXZProjection, plane, point);
    using ::vu0::ps2_fadd;
    using ::vu0::ps2_fmul;
    // mul.s / add.s / add.s / neg.s at 0x400fe220..0x400fe238, COP1-rounded.
    return ::vu0::ps2_div(-ps2_fadd(ps2_fadd(ps2_fmul(plane[0], point[0]), ps2_fmul(plane[2], point[2])), plane[3]),
                          plane[1]);
}

// Exact port of GetYDifferenceOfPlaneXZProjection (PREVIEW MANAGER 0x402AE250):
// UPGRADED: mods -- GetYDifferenceOfPlaneXZProjection is hookable
inline float GetYDifferenceOfPlaneXZProjection(const float* plane, const float* point) {
    AOM_MOD_HOOK(GetYDifferenceOfPlaneXZProjection, plane, point);
    return ::vu0::ps2_div(-(plane[0] * point[0] + plane[2] * point[2] + plane[3]), plane[1]) - point[1];
}

// Exact port of GetPlaneFittingPoint (PREVIEW MANAGER 0x402AE2E0):
// UPGRADED: mods -- GetPlaneFittingPoint is hookable
inline void GetPlaneFittingPoint(vu0::vec4f* out, const vu0::vec4f& plane, const vu0::vec4f& point) {
    AOM_MOD_HOOK(GetPlaneFittingPoint, out, plane, point);
    using ::vu0::ps2_fadd;
    using ::vu0::ps2_fmul;
    // The GetPointDistanceFromPlane (0x402AE0A0) chain at 0x400fe2f4..0x400fe304, then neg.s,
    // vmulbc.xyz.x and vadd.xyz, all VU0-rounded, so the point lands where the binary puts it.
    const float negDist = -ps2_fadd(
        ps2_fadd(ps2_fadd(ps2_fmul(plane.x, point.x), ps2_fmul(plane.y, point.y)), ps2_fmul(plane.z, point.z)),
        plane.w);
    const float x = ps2_fadd(point.x, ps2_fmul(plane.x, negDist));
    const float y = ps2_fadd(point.y, ps2_fmul(plane.y, negDist));
    const float z = ps2_fadd(point.z, ps2_fmul(plane.z, negDist));
    const float w = point.w;
    out->x = x;
    out->y = y;
    out->z = z;
    out->w = w;
}

// Exact port of GetPlaneReflectionVector (PREVIEW MANAGER 0x402AE5F0)
// UPGRADED: mods -- GetPlaneReflectionVector is hookable
inline void GetPlaneReflectionVector(vu0::vec4f* out, const vu0::vec4f& plane, const vu0::vec4f& dir) {
    AOM_MOD_HOOK(GetPlaneReflectionVector, out, plane, dir);
    float dot = plane.x * dir.x + plane.y * dir.y + plane.z * dir.z;
    float negDot = -dot;
    const float dx = plane.x * negDot, dy = plane.y * negDot, dz = plane.z * negDot;
    const float dw = dir.w;
    float rx = dir.x + dx, ry = dir.y + dy, rz = dir.z + dz;
    out->x = rx + dx;
    out->y = ry + dy;
    out->z = rz + dz;
    out->w = dw;
}

// Exact port of GetCrossPositionPlaneLine (PREVIEW MANAGER 0x402AE808):
// UPGRADED: mods -- GetCrossPositionPlaneLine is hookable
inline int GetCrossPositionPlaneLine(vu0::vec4f* out, const vu0::vec4f& plane, const vu0::vec4f& lineStart,
                                     const vu0::vec4f& lineEnd) {
    AOM_MOD_HOOK(GetCrossPositionPlaneLine, out, plane, lineStart, lineEnd);
    using ::vu0::ps2_fadd;
    using ::vu0::ps2_fmul;
    using ::vu0::ps2_fsub;
    // Every add/sub/mul here is VU0- or COP1-rounded, so a lineStart on the plane gives numer 0
    // and t 0, which passes `t < 0` as on PS2.
    // 400fe80c-838: dir = lineEnd - lineStart (xyz); denom = dot3(dir, plane)
    float dirX = ps2_fsub(lineEnd.x, lineStart.x);
    float dirY = ps2_fsub(lineEnd.y, lineStart.y);
    float dirZ = ps2_fsub(lineEnd.z, lineStart.z);
    float denom = ps2_fadd(ps2_fadd(ps2_fmul(dirX, plane.x), ps2_fmul(dirY, plane.y)), ps2_fmul(dirZ, plane.z));
    // 400fe844-878: reject when -1e-4 < denom < 1e-4
    if (denom < 0.0f) {
        if (-1e-4f < denom)
            return 0;
    } else {
        if (denom < 1e-4f)
            return 0;
    }
    // 400fe880-8bc: t = -(dot3(lineStart, plane) + plane.w) / denom
    float numer = -ps2_fadd(ps2_fadd(ps2_fadd(ps2_fmul(lineStart.x, plane.x), ps2_fmul(lineStart.y, plane.y)),
                                     ps2_fmul(lineStart.z, plane.z)),
                            plane.w);  // add.s f0,f0,f1 ; neg.s
    float t = ::vu0::ps2_div(numer, denom);
    if (t < 0.0f)
        return 0;  // 400fe8c0/8c4
    if (1.0f < t)
        return 0;  // 400fe8d4/8d8
    // 400fe8f0-8fc: out.xyz = lineEnd.xyz*t + lineStart.xyz*(1-t); out.w = lineEnd.w
    float u = ps2_fsub(1.0f, t);
    const float x = ps2_fadd(ps2_fmul(lineEnd.x, t), ps2_fmul(lineStart.x, u));
    const float y = ps2_fadd(ps2_fmul(lineEnd.y, t), ps2_fmul(lineStart.y, u));
    const float z = ps2_fadd(ps2_fmul(lineEnd.z, t), ps2_fmul(lineStart.z, u));
    const float w = lineEnd.w;
    out->x = x;
    out->y = y;
    out->z = z;
    out->w = w;
    return 1;  // 400fe900
}
