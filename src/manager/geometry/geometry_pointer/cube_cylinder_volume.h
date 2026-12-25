// Exact port of CheckCubeVolumeWithInverseMatrix (PREVIEW MANAGER 0x402B0168):
// UPGRADED: mods -- CheckCubeVolumeWithInverseMatrix is hookable
inline int32_t CheckCubeVolumeWithInverseMatrix(const uint8_t* inv_matrix_4x4, const vu0::vec4f& point,
                                                const float* aabb_half_extents) {
    AOM_MOD_HOOK(CheckCubeVolumeWithInverseMatrix, inv_matrix_4x4, point, aabb_half_extents);
    using namespace vu0;

    // Load inverse matrix rows directly (no jal, matrix is already prepared)
    vec4f row0 = load(inv_matrix_4x4 + 0);
    vec4f row1 = load(inv_matrix_4x4 + 16);
    vec4f row2 = load(inv_matrix_4x4 + 32);
    vec4f row3 = load(inv_matrix_4x4 + 48);

    vec4f transformed = mat4_mul_vec4(row0, row1, row2, row3, point);

    // jal 0x000118a8 — absolute value function
    float abs_x = std::fabs(transformed.x);
    float abs_y = std::fabs(transformed.y);
    float abs_z = std::fabs(transformed.z);

    // Scalar comparisons at 0x402B01AC-0x402B01E0
    float bound_x = aabb_half_extents[0];
    float bound_y = aabb_half_extents[1];
    float bound_z = aabb_half_extents[2];

    if (abs_x <= bound_x && abs_y <= bound_y && abs_z <= bound_z) {
        return 1;  // inside
    }
    return 0;  // outside
}

// Exact port of CheckCubeVolume (PREVIEW MANAGER 0x402B01F8):
// UPGRADED: mods -- CheckCubeVolume is hookable
inline int32_t CheckCubeVolume(const kernel::Mat4& matrix, const vu0::vec4f& point, const float* aabb_min_max) {
    AOM_MOD_HOOK(CheckCubeVolume, matrix, point, aabb_min_max);
    using namespace vu0;

    kernel::Mat4 inv{};
    ::iosInverseMatrix(reinterpret_cast<std::uint8_t*>(&inv),  // 40100218
                       reinterpret_cast<const std::uint8_t*>(&matrix));
    const auto* matrix_4x4 = reinterpret_cast<const uint8_t*>(&inv);

    vec4f row0 = load(matrix_4x4 + 0);
    vec4f row1 = load(matrix_4x4 + 16);
    vec4f row2 = load(matrix_4x4 + 32);
    vec4f row3 = load(matrix_4x4 + 48);

    vec4f transformed = mat4_mul_vec4(row0, row1, row2, row3, point);

    // Then jal 0x000118a8 (likely abs() on components)
    // For bounding box check, take absolute value of transformed point
    float abs_x = std::fabs(transformed.x);
    float abs_y = std::fabs(transformed.y);
    float abs_z = std::fabs(transformed.z);

    // AABB bounds: [min_x, min_y, min_z, max_x, max_y, max_z]
    // But the code checks abs values, so it's likely [half_x, half_y, half_z]
    float bound_x = aabb_min_max[0];
    float bound_y = aabb_min_max[1];
    float bound_z = aabb_min_max[2];

    if (abs_x <= bound_x && abs_y <= bound_y && abs_z <= bound_z) {
        return 1;  // inside
    }
    return 0;  // outside
}

// Exact port of CheckCylinderVolume (PREVIEW MANAGER 0x402B0B90):
// UPGRADED: mods -- CheckCylinderVolume is hookable
inline int32_t CheckCylinderVolume(const kernel::Mat4& matrix, const vu0::vec4f& point, const float* params) {
    AOM_MOD_HOOK(CheckCylinderVolume, matrix, point, params);
    kernel::Mat4 inv{};
    ::iosInverseMatrix(reinterpret_cast<std::uint8_t*>(&inv),  // 40100bb0
                       reinterpret_cast<const std::uint8_t*>(&matrix));
    const auto* invMatrix = reinterpret_cast<const vu0::vec4f*>(&inv);
    // mat4 * vec4 transform to local space — row3 scaled by point.w (40100bdc), not by 1.0
    float lx =
        invMatrix[0].x * point.x + invMatrix[1].x * point.y + invMatrix[2].x * point.z + invMatrix[3].x * point.w;
    float ly =
        invMatrix[0].y * point.x + invMatrix[1].y * point.y + invMatrix[2].y * point.z + invMatrix[3].y * point.w;
    float lz =
        invMatrix[0].z * point.x + invMatrix[1].z * point.y + invMatrix[2].z * point.z + invMatrix[3].z * point.w;
    // Y bounds check
    bool yInside = (params[1] <= ly && ly <= params[2]);
    // XZ radius check (dot2: x² + z²)
    float distXZ_sq = lx * lx + lz * lz;
    bool xzInside = (distXZ_sq < params[0] * params[0]);
    return (yInside && xzInside) ? 1 : 0;
}
