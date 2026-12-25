// Exact port of CheckEllipticalCylinderVolumeShapeWithInverseMatrix (PREVIEW MANAGER 0x402B0780):
// UPGRADED: mods -- CheckEllipticalCylinderVolumeShapeWithInverseMatrix is hookable
inline int CheckEllipticalCylinderVolumeShapeWithInverseMatrix(const float* invMtx, const float* point,
                                                               const float* ellipsoid, const float* cylinder) {
    AOM_MOD_HOOK(CheckEllipticalCylinderVolumeShapeWithInverseMatrix, invMtx, point, ellipsoid, cylinder);
    using namespace vu0;

    float scaleX = ::vu0::ps2_div(1.0f, ellipsoid[0]);
    float scaleY = ::vu0::ps2_div(1.0f, ellipsoid[1]);
    float scaleZ = ::vu0::ps2_div(1.0f, ellipsoid[2]);

    vec4f vf8 = load(point);

    // 402b07ec-7f8: Load inverse matrix rows (already inverted by caller)
    vec4f vf14 = load(invMtx + 0);
    vec4f vf15 = load(invMtx + 4);
    vec4f vf16 = load(invMtx + 8);
    vec4f vf17 = load(invMtx + 12);

    // 402b07fc-808: Transform point: vf10 = invMtx × vf8
    vec4f ACC = vmulabc_x(vf14, vf8);
    ACC = vmaddabc_y(ACC, vf15, vf8);
    ACC = vmaddabc_z(ACC, vf16, vf8);
    vec4f vf10 = vmaddbc_w(ACC, vf17, vf8);

    float tempVec[4];
    store(tempVec, vf10);

    vec4f vf5 = load(tempVec);
    vec4f vf6 = {scaleX, scaleY, scaleZ, 0.0f};  // w = 0.0 per 401007b0 `sw zero,44(sp)`
    vf5.x *= vf6.x;
    vf5.y *= vf6.y;
    vf5.z *= vf6.z;

    store(tempVec, vf5);

    vec4f vf7 = load(tempVec);
    vf7.x = vf7.x * vf7.x;
    vf7.z = vf7.z * vf7.z;
    vf7.x = vf7.x + vf7.z;

    // 402b0830-838: Extract magnitude squared to f1
    float magSqXZ = vf7.x;

    // 402b083c-840: c.ole.s f1,f3 (magSqXZ <= 1.0) + bc1f -> exit with v0 = 0.
    // Written as !(a <= b) so an unordered compare takes the same arm the FPU does
    // (c.ole.s is FALSE on NaN, and bc1f branches on FALSE).
    if (!(magSqXZ <= 1.0f)) {
        return 0;
    }

    // 402b0844-850: mul.s f0,f0,f0 (cylinder[1]^2) ; c.ole.s f0,f1 (r2 <= magSqXZ) ;
    //   bc1fL -> taken when the compare is FALSE, i.e. r2 > magSqXZ, exiting with v0 = 0.
    float cylinderRadiusSq = cylinder[1] * cylinder[1];
    if (!(cylinderRadiusSq <= magSqXZ)) {
        return 0;
    }

    float y = tempVec[1];

    if (y < 0.0f) {
        if (!(-1.0f < y))
            return 0;  // 40100874/78
    } else {
        if (!(y < 1.0f))
            return 0;  // 40100888/8c
    }
    {
        // Inside the cylinder body: the cone/aperture test is the ONLY path that can return 1.
        // 402b0894-8a4: Call iosGetCosf(cylinder[0] * 0.5)
        float halfAngle = cylinder[0] * 0.5f;
        float cosHalf = ::kernel::iosGetCosf(halfAngle);

        float tempVec2[4];
        tempVec2[0] = tempVec[0];
        tempVec2[1] = 0.0f;
        tempVec2[2] = tempVec[2];
        tempVec2[3] = tempVec[3];

        // 402b08b4-8d4: VU0 normalize using vrsqrt
        vec4f vf5_xz = load(tempVec2);

        // 402b08b8-8c4: Compute magnitude squared
        vf7.x = vf5_xz.x * vf5_xz.x;
        vf7.y = vf5_xz.y * vf5_xz.y;
        vf7.z = vf5_xz.z * vf5_xz.z;
        vf7.w = vf7.x + vf7.y + vf7.z;

        float invLen = vu0::vrsqrt(1.0f, vf7.w);
        vf5_xz.x *= invLen;
        vf5_xz.y *= invLen;
        vf5_xz.z *= invLen;

        // 402b08d8-8f8: Dot product with ZUnitVector (reloc @0x402b08d8/dc; the
        // decoded 0x40033070 is the stale cache — TRUE 0x40033060 = (0,0,1,0))
        vec4f zAxis = load(::ZUnitVector);

        vec4f vf6_dot;
        vf6_dot.x = vf5_xz.x * zAxis.x;
        vf6_dot.y = vf5_xz.y * zAxis.y;
        vf6_dot.z = vf5_xz.z * zAxis.z;

        // 402b08f0-8f8: Sum dot product
        float dot = vf6_dot.x + vf6_dot.y + vf6_dot.z;

        // 402b0904-914: (cosHalf < dot) is the only 1-return; otherwise sltu of 0 -> 0.
        if (cosHalf < dot) {
            return 1;
        }

        return 0;
    }
}

// Exact port of CheckEllipticalCylinderVolumeShape (PREVIEW MANAGER 0x402B0928):
// UPGRADED: mods -- CheckEllipticalCylinderVolumeShape is hookable
inline int CheckEllipticalCylinderVolumeShape(const float* mtx, const float* point, const float* ellipsoid,
                                              const float* cylinder) {
    AOM_MOD_HOOK(CheckEllipticalCylinderVolumeShape, mtx, point, ellipsoid, cylinder);
    using namespace vu0;

    float invMtx[16];
    ::iosInverseMatrix(reinterpret_cast<std::uint8_t*>(invMtx),
                       reinterpret_cast<const std::uint8_t*>(mtx));  // iosInverseMatrix 0x4000CA08

    float scaleX = ::vu0::ps2_div(1.0f, ellipsoid[0]);
    float scaleY = ::vu0::ps2_div(1.0f, ellipsoid[1]);
    float scaleZ = ::vu0::ps2_div(1.0f, ellipsoid[2]);

    vec4f vf8 = load(point);

    // 402b09bc-9c8: Load inverse matrix rows
    vec4f vf14 = load(invMtx + 0);
    vec4f vf15 = load(invMtx + 4);
    vec4f vf16 = load(invMtx + 8);
    vec4f vf17 = load(invMtx + 12);

    // 402b09cc-9d8: Transform point: vf10 = invMtx × vf8
    vec4f ACC = vmulabc_x(vf14, vf8);
    ACC = vmaddabc_y(ACC, vf15, vf8);
    ACC = vmaddabc_z(ACC, vf16, vf8);
    vec4f vf10 = vmaddbc_w(ACC, vf17, vf8);

    float tempVec[4];
    store(tempVec, vf10);

    vec4f vf5 = load(tempVec);
    vec4f vf6 = {scaleX, scaleY, scaleZ, 0.0f};  // w = 0.0 per 40100980 `sw zero,108(sp)`
    vf5.x *= vf6.x;
    vf5.y *= vf6.y;
    vf5.z *= vf6.z;

    store(tempVec, vf5);

    vec4f vf7 = load(tempVec);
    vf7.x = vf7.x * vf7.x;
    vf7.z = vf7.z * vf7.z;
    vf7.x = vf7.x + vf7.z;

    // 402b0a00-0a08: Extract magnitude squared to f1
    float magSqXZ = vf7.x;

    // 402b0a0c-0a10: c.ole.s f1,f3 (magSqXZ <= 1.0) + bc1f -> exit with v0 = 0 (40100a08).
    // !(a <= b) form keeps the unordered/NaN arm the same as the FPU's.
    if (!(magSqXZ <= 1.0f)) {
        return 0;
    }

    // 402b0a14-0a20: mul.s f0,f0,f0 ; c.ole.s f0,f1 (r2 <= magSqXZ) ; bc1fL -> taken when
    //   the compare is FALSE, i.e. r2 > magSqXZ, exiting with v0 = 0.
    float cylinderRadiusSq = cylinder[1] * cylinder[1];
    if (!(cylinderRadiusSq <= magSqXZ)) {
        return 0;
    }

    // 402b0a28-0a64: identical shape to 0x402b0780 — y INSIDE (-1.0, 1.0) reaches the cone
    //   test at 40100a68; the y<0 arm exits via 40100a50 `beq zero,zero` and the y>=0 arm
    //   via 40100a5c bc1fL, both with v0 = 0.
    float y = tempVec[1];

    if (y < 0.0f) {
        if (!(-1.0f < y))
            return 0;  // 40100a44/48
    } else {
        if (!(y < 1.0f))
            return 0;  // 40100a58/5c
    }
    {
        // Inside the cylinder body: the cone/aperture test is the ONLY path that can return 1.
        // 402b0a64-0a74: Call iosGetCosf(cylinder[0] * 0.5)
        float halfAngle = cylinder[0] * 0.5f;
        float cosHalf = ::kernel::iosGetCosf(halfAngle);

        // 402b0a78-0a80: Clear Y component of scaled point
        float tempVec2[4];
        tempVec2[0] = tempVec[0];
        tempVec2[1] = 0.0f;
        tempVec2[2] = tempVec[2];
        tempVec2[3] = tempVec[3];

        // 402b0a84-0aa4: VU0 normalize using vrsqrt
        vec4f vf5_xz = load(tempVec2);

        // 402b0a88-0a94: Compute magnitude squared
        vf7.x = vf5_xz.x * vf5_xz.x;
        vf7.y = vf5_xz.y * vf5_xz.y;
        vf7.z = vf5_xz.z * vf5_xz.z;
        vf7.w = vf7.x + vf7.y + vf7.z;

        float invLen = vu0::vrsqrt(1.0f, vf7.w);
        vf5_xz.x *= invLen;
        vf5_xz.y *= invLen;
        vf5_xz.z *= invLen;

        // 402b0aa8-0ac8: Dot product with ZUnitVector (reloc @0x402b0aa8/ac;
        // TRUE 0x40033060 = (0,0,1,0))
        vec4f zAxis = load(::ZUnitVector);

        vec4f vf6_dot;
        vf6_dot.x = vf5_xz.x * zAxis.x;
        vf6_dot.y = vf5_xz.y * zAxis.y;
        vf6_dot.z = vf5_xz.z * zAxis.z;

        float dot = vf6_dot.x + vf6_dot.y + vf6_dot.z;

        // 402b0ad4-0ae4: (cosHalf < dot) is the only 1-return; otherwise sltu of 0 -> 0.
        if (cosHalf < dot) {
            return 1;
        }

        return 0;
    }
}

// Exact port of CheckEllipticalSphereVolumeShapeWithInverseMatrix (PREVIEW MANAGER 0x402B0478):
// UPGRADED: mods -- CheckEllipticalSphereVolumeShapeWithInverseMatrix is hookable
inline int CheckEllipticalSphereVolumeShapeWithInverseMatrix(const float* invMtx, const float* point,
                                                             const float* ellipsoid, const float* sphere) {
    AOM_MOD_HOOK(CheckEllipticalSphereVolumeShapeWithInverseMatrix, invMtx, point, ellipsoid, sphere);
    using namespace vu0;

    // Compute scale factors: (1/x, 1/y, 1/z)
    float scaleX = ::vu0::ps2_div(1.0f, ellipsoid[0]);
    float scaleY = ::vu0::ps2_div(1.0f, ellipsoid[1]);
    float scaleZ = ::vu0::ps2_div(1.0f, ellipsoid[2]);
    vec4f scale = {scaleX, scaleY, scaleZ, 1.0f};

    // Load point
    vec4f vf8 = load(point);

    // Load inverse matrix (already inverted by caller)
    vec4f vf14 = load(invMtx + 0);
    vec4f vf15 = load(invMtx + 4);
    vec4f vf16 = load(invMtx + 8);
    vec4f vf17 = load(invMtx + 12);

    // Transform point: vf10 = invMtx × point
    vec4f acc = vmulabc_x(vf14, vf8);
    acc = vmaddabc_y(acc, vf15, vf8);
    acc = vmaddabc_z(acc, vf16, vf8);
    vec4f vf10 = vmaddbc_w(acc, vf17, vf8);

    // Apply scale
    vec4f vf5 = vmul(vf10, scale);

    // Compute squared magnitude: mag² = x² + y² + z²
    vec4f vf7 = vmul(vf5, vf5);
    float magSq = vf7.x + vf7.y + vf7.z;

    if (!(magSq <= 1.0f)) {
        return 0;
    }

    float sphereRadiusSq = sphere[1] * sphere[1];
    if (!(sphereRadiusSq <= magSq)) {
        return 0;
    }

    // Normalize the scaled point.
    float halfAngle = sphere[0] * 0.5f;
    float cosHalf = ::kernel::iosGetCosf(halfAngle);

    float invLen = vu0::vrsqrt(1.0f, magSq);
    vec4f vf5_norm = {vf5.x * invLen, vf5.y * invLen, vf5.z * invLen, 0.0f};

    // Dot product with ZUnitVector (reloc @0x402b0594/98; the decoded 0x40033070
    // is the stale cache — TRUE 0x40033060 = (0,0,1,0)).
    vec4f zAxis = load(::ZUnitVector);
    vec4f dotProd = vmul(vf5_norm, zAxis);
    float dot = dotProd.x + dotProd.y + dotProd.z;

    // Check if angle is within cone
    if (cosHalf < dot) {
        return 1;
    }

    return 0;
}
