// Exact port of IsInsideOfRegion (RETAIL MANAGER 0x402BCF80)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402AFD00 -- the quarter-turn literal is 0x3FC90FDA, not 0x3FC90FD9
// UPGRADED: mods -- IsInsideOfRegion is hookable
inline int32_t IsInsideOfRegion(int32_t regionType, const float* testPos, const float* center, const float* quat,
                                float radius, float extentY = 0.0f, float extentZ = 0.0f) {
    AOM_MOD_HOOK(IsInsideOfRegion, regionType, testPos, center, quat, radius, extentY, extentZ);
    using namespace vu0;
    if (regionType == 0) {
        vec4f d = vsub(load(testPos), load(center));
        d = vmul(d, d);  // vmul.xyz; .w is not read
        d.x = vaddbc_y(d, d).x;
        d.x = vaddbc_z(d, d).x;
        return (d.x <= ps2_fmul(radius, radius)) ? 1 : 0;
    }

    // 0x402AFD64..0x402AFDD8: the inlined quaternion block, rows at sp+0/16/32, row 3 = centre.
    alignas(16) float m[16];
    {
        vec4f r0, r1, r2;
        quat_matrix_rows(load(quat), r0, r1, r2);
        store(m, r0);
        store(m + 4, r1);
        store(m + 8, r2);
        store(m + 12, vmove_w(load(center), VF00));
    }

    if (regionType == 1) {
        alignas(16) float inv[16];
        ::iosInverseMatrix(reinterpret_cast<std::uint8_t*>(inv),
                           reinterpret_cast<const std::uint8_t*>(m));  // 0x402AFE04
        const vec4f scale = {ps2_div(1.0f, radius), ps2_div(1.0f, extentY), ps2_div(1.0f, extentZ), 0.0f};
        const vec4f local =
            vmul(mat4_mul_vec4(load(inv), load(inv + 4), load(inv + 8), load(inv + 12), load(testPos)), scale);
        vec4f sq = vmul(local, local);
        sq.x = vaddbc_y(sq, sq).x;
        sq.x = vaddbc_z(sq, sq).x;
        return (sq.x <= 1.0f) ? 1 : 0;
    }

    if (regionType == 2) {
        const float halfPi = 0x1.921fb4p+0f;  // 0x3FC90FDA
        bool rotate = false;
        ::kernel::Mat4 rot;
        if (radius <= 1.0f) {
            ::kernel::iosRotMatrixZ(rot, halfPi);  // 0x402AFF14
            rotate = true;
        } else if (!(radius <= 2.0f) && radius <= 3.0f) {
            ::kernel::iosRotMatrixY(rot, halfPi);  // 0x402AFF5C
            rotate = true;
        }
        if (rotate) {  // 0x402AFF64..0x402AFFD0
            const vec4f m0 = load(m), m1 = load(m + 4), m2 = load(m + 8), m3 = load(m + 12);
            for (int i = 0; i < 4; ++i)
                store(m + 4 * i, mat4_mul_vec4(m0, m1, m2, m3, load(rot.m[i])));
        }
        alignas(16) float inv[16];
        ::iosInverseMatrix(reinterpret_cast<std::uint8_t*>(inv),
                           reinterpret_cast<const std::uint8_t*>(m));  // 0x402AFFD8
        const vec4f local = mat4_mul_vec4(load(inv), load(inv + 4), load(inv + 8), load(inv + 12), load(testPos));
        const bool inHeight = (-extentZ <= local.y) && (local.y <= extentZ);
        vec4f sq = vmul(local, local);  // vmul.xz
        sq.x = vaddbc_z(sq, sq).x;
        return (sq.x < ps2_fmul(extentY, extentY) && inHeight) ? 1 : 0;
    }

    if (regionType == 3) {
        alignas(16) float inv[16], local[4];
        ::iosInverseMatrix(reinterpret_cast<std::uint8_t*>(inv),
                           reinterpret_cast<const std::uint8_t*>(m));  // 0x402B009C
        store(local, mat4_mul_vec4(load(inv), load(inv + 4), load(inv + 8), load(inv + 12), load(testPos)));
        ::kernel::iosAbsVector(local, local);  // 0x402B00D4
        return (local[0] <= radius && local[1] <= extentY && local[2] <= extentZ) ? 1 : 0;
    }

    if (regionType == 4)
        return 1;
    if (regionType == 5)
        return 0;
    __debugbreak();  // 0x402B0144 break
    return 0;
}

// Exact port of GetRateInOutEllipticalSphereVolume (PREVIEW MANAGER 0x402B0C50):
// UPGRADED: mods -- GetRateInOutEllipticalSphereVolume is hookable
inline float GetRateInOutEllipticalSphereVolume(const float* matrix, const float* point, const float* innerRadii,
                                                const float* outerRadii) {
    AOM_MOD_HOOK(GetRateInOutEllipticalSphereVolume, matrix, point, innerRadii, outerRadii);
    float invMatrix[16];
    ::iosInverseMatrix(reinterpret_cast<std::uint8_t*>(invMatrix), reinterpret_cast<const std::uint8_t*>(matrix));
    return GetRateInOutEllipticalSphereVolumeWithInverseMatrix(invMatrix, point, innerRadii, outerRadii);
}

// Exact port of GetRateInOutEllipticalSphereVolumeWithInverseMatrix (PREVIEW MANAGER 0x402B0CB0):
// UPGRADED: mods -- GetRateInOutEllipticalSphereVolumeWithInverseMatrix is hookable
inline float GetRateInOutEllipticalSphereVolumeWithInverseMatrix(const float* invMatrix, const float* point,
                                                                 const float* innerRadii, const float* outerRadii) {
    AOM_MOD_HOOK(GetRateInOutEllipticalSphereVolumeWithInverseMatrix, invMatrix, point, innerRadii, outerRadii);
    // Build inverse radii
    float invRx = ::vu0::ps2_div(1.0f, outerRadii[0]);
    float invRy = ::vu0::ps2_div(1.0f, outerRadii[1]);
    float invRz = ::vu0::ps2_div(1.0f, outerRadii[2]);

    // Transform point by inverse matrix (column-major mat4*vec4)
    float lx = invMatrix[0] * point[0] + invMatrix[4] * point[1] + invMatrix[8] * point[2] + invMatrix[12] * point[3];
    float ly = invMatrix[1] * point[0] + invMatrix[5] * point[1] + invMatrix[9] * point[2] + invMatrix[13] * point[3];
    float lz = invMatrix[2] * point[0] + invMatrix[6] * point[1] + invMatrix[10] * point[2] + invMatrix[14] * point[3];

    // Scale by inverse radii
    lx *= invRx;
    ly *= invRy;
    lz *= invRz;

    // Sphere test: distance in normalized space
    float dist = ::vu0::ps2_sqrtf(lx * lx + ly * ly + lz * lz);

    if (dist > 1.0f)
        return -1.0f;  // outside

    // Inner/outer blend ratio
    float outerLen =
        ::vu0::ps2_sqrtf(outerRadii[0] * outerRadii[0] + outerRadii[1] * outerRadii[1] + outerRadii[2] * outerRadii[2]);
    float innerLen =
        ::vu0::ps2_sqrtf(innerRadii[0] * innerRadii[0] + innerRadii[1] * innerRadii[1] + innerRadii[2] * innerRadii[2]);
    float innerRatio = ::vu0::ps2_div(innerLen, outerLen);

    if (innerRatio < dist) {
        return ::vu0::ps2_div(((1.0f - innerRatio) - (dist - innerRatio)), (1.0f - innerRatio));
    }
    return 1.0f;
}

// Exact port of GetRateInOutCubeVolume (PREVIEW MANAGER 0x402B0DF8):
// UPGRADED: mods -- GetRateInOutCubeVolume is hookable
inline float GetRateInOutCubeVolume(const float* matrix, const float* point, const float* innerRadii,
                                    const float* outerRadii) {
    AOM_MOD_HOOK(GetRateInOutCubeVolume, matrix, point, innerRadii, outerRadii);
    float invMatrix[16];
    ::iosInverseMatrix(reinterpret_cast<std::uint8_t*>(invMatrix), reinterpret_cast<const std::uint8_t*>(matrix));
    return GetRateInOutCubeVolumeWithInverseMatrix(invMatrix, point, innerRadii, outerRadii);
}

// Exact port of GetRateInOutCubeVolumeWithInverseMatrix (PREVIEW MANAGER 0x402B0E58):
// UPGRADED: mods -- GetRateInOutCubeVolumeWithInverseMatrix is hookable
inline float GetRateInOutCubeVolumeWithInverseMatrix(const float* invMatrix, const float* point,
                                                     const float* innerRadii, const float* outerRadii) {
    AOM_MOD_HOOK(GetRateInOutCubeVolumeWithInverseMatrix, invMatrix, point, innerRadii, outerRadii);
    // Transform point by inverse matrix (column-major mat4*vec4)
    float lx = invMatrix[0] * point[0] + invMatrix[4] * point[1] + invMatrix[8] * point[2] + invMatrix[12] * point[3];
    float ly = invMatrix[1] * point[0] + invMatrix[5] * point[1] + invMatrix[9] * point[2] + invMatrix[13] * point[3];
    float lz = invMatrix[2] * point[0] + invMatrix[6] * point[1] + invMatrix[10] * point[2] + invMatrix[14] * point[3];

    // Absolute value (KERNEL iosAbsVector)
    if (lx < 0.0f)
        lx = -lx;
    if (ly < 0.0f)
        ly = -ly;
    if (lz < 0.0f)
        lz = -lz;

    // Cube test: all axes must be within outer radii
    if (lx > outerRadii[0])
        return -1.0f;
    if (ly > outerRadii[1])
        return -1.0f;
    if (lz > outerRadii[2])
        return -1.0f;

    // Check if any axis is in blend zone (between inner and outer)
    bool xBlend = lx > innerRadii[0];
    bool yBlend = ly > innerRadii[1];
    bool zBlend = lz > innerRadii[2];

    if (!xBlend && !yBlend && !zBlend)
        return 1.0f;  // fully inside inner

    // Compute per-axis blend ratios: (outer - |local|) / (outer - inner)
    float rate = 1.0f;
    float rangeX = outerRadii[0] - innerRadii[0];
    float rangeY = outerRadii[1] - innerRadii[1];
    float rangeZ = outerRadii[2] - innerRadii[2];
    float distX = lx - innerRadii[0];
    float distY = ly - innerRadii[1];
    float distZ = lz - innerRadii[2];

    if (xBlend) {
        float r = ::vu0::ps2_div((rangeX - distX), rangeX);
        if (r <= rate)
            rate = r;
    }
    if (yBlend) {
        float r = ::vu0::ps2_div((rangeY - distY), rangeY);
        if (r <= rate)
            rate = r;
    }
    if (zBlend) {
        float r = ::vu0::ps2_div((rangeZ - distZ), rangeZ);
        if (r <= rate)
            rate = r;
    }
    return rate;
}
