#pragma once

// Exact port of CheckCylinderVolumeWithInverseMatrix (PREVIEW MANAGER 0x402B0B08)
// UPGRADED: mods -- CheckCylinderVolumeWithInverseMatrix is hookable
inline int32_t CheckCylinderVolumeWithInverseMatrix(const uint8_t* matrix, const uint8_t* point,
                                                    const uint8_t* cylinder) {
    AOM_MOD_HOOK(CheckCylinderVolumeWithInverseMatrix, matrix, point, cylinder);
    // 40100b0c-40100b1c: the point and the four matrix rows.
    const vu0::vec4f vf8 = vu0::load(point);
    const vu0::vec4f vf14 = vu0::load(matrix + 0);
    const vu0::vec4f vf15 = vu0::load(matrix + 16);
    const vu0::vec4f vf16 = vu0::load(matrix + 32);
    const vu0::vec4f vf17 = vu0::load(matrix + 48);

    // 40100b20-40100b2c: vf10 = matrix * point, w lane included.
    vu0::vec4f acc = vu0::vmulabc_x(vf14, vf8);
    acc = vu0::vmaddabc_y(acc, vf15, vf8);
    acc = vu0::vmaddabc_z(acc, vf16, vf8);
    const vu0::vec4f vf10 = vu0::vmaddbc_w(acc, vf17, vf8);

    // 40100b34-40100b58: yMin <= y <= yMax, via a2[1] and a2[2].
    const float* const cyl = reinterpret_cast<const float*>(cylinder);
    bool yInRange = false;
    if (cyl[1] <= vf10.y && vf10.y <= cyl[2]) {
        yInRange = true;
    }

    // 40100b5c-40100b68: x*x + z*z lands in the x lane.
    vu0::vec4f vf7 = vu0::vmul(vf10, vf10);
    vf7 = vu0::vaddbc_z(vf7, vf7);
    const float xzDistSq = vf7.x;

    // 40100b70-40100b84: STRICT `<` against radius squared, gated on the Y test.
    bool inside = false;
    if (xzDistSq < cyl[0] * cyl[0]) {
        inside = yInRange;
    }
    return inside;
}
