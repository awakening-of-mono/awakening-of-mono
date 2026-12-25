// Exact port of CheckEllipticalSphereVolumeWithInverseMatrix (PREVIEW MANAGER 0x402B02A8)
// UPGRADED: mods -- CheckEllipticalSphereVolumeWithInverseMatrix is hookable
inline bool CheckEllipticalSphereVolumeWithInverseMatrix(const float* invMatrix, const float* position,
                                                         const float* radii) {
    AOM_MOD_HOOK(CheckEllipticalSphereVolumeWithInverseMatrix, invMatrix, position, radii);
    float lx = invMatrix[0] * position[0] + invMatrix[4] * position[1] + invMatrix[8] * position[2] +
               invMatrix[12] * position[3];
    float ly = invMatrix[1] * position[0] + invMatrix[5] * position[1] + invMatrix[9] * position[2] +
               invMatrix[13] * position[3];
    float lz = invMatrix[2] * position[0] + invMatrix[6] * position[1] + invMatrix[10] * position[2] +
               invMatrix[14] * position[3];
    float rx = ::vu0::ps2_div(1.0f, radii[0]), ry = ::vu0::ps2_div(1.0f, radii[1]), rz = ::vu0::ps2_div(1.0f, radii[2]);
    float sx = lx * rx, sy = ly * ry, sz = lz * rz;
    return (sx * sx + sy * sy + sz * sz) <= 1.0f;
}
