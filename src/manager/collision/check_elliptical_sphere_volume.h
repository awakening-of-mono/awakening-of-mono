#pragma once

// Exact port of CheckEllipticalSphereVolume (PREVIEW MANAGER 0x402B0378)
// UPGRADED: mods -- CheckEllipticalSphereVolume is hookable
inline int32_t CheckEllipticalSphereVolume(const uint8_t* matrix, const uint8_t* vec, const uint8_t* radii) {
    AOM_MOD_HOOK(CheckEllipticalSphereVolume, matrix, vec, radii);
    using namespace vu0;

    alignas(16) float sp0[4][4];
    alignas(16) float sp40[4];
    alignas(16) float sp50[4];

    // Lines 402b0398-39c: iosInverseMatrix(sp, a0)
    ::iosInverseMatrix(reinterpret_cast<uint8_t*>(sp0), matrix);

    // Lines 402b03a0-03f0: Build scale vector = {1/rx, 1/ry, 1/rz, 0}
    const float* radii_f = reinterpret_cast<const float*>(radii);
    float scale_x = ::vu0::ps2_div(1.0f, radii_f[0]);  // line 402b03d0: div.s f1,f3,f1
    float scale_y = ::vu0::ps2_div(1.0f, radii_f[1]);  // line 402b03e4: div.s f2,f3,f2
    float scale_z = ::vu0::ps2_div(1.0f, radii_f[2]);  // line 402b03c0: div.s f0,f3,f0

    // Store scale vector at sp+0x50 (lines 402b03ec-3f8)
    vec4f scale_vec = {scale_x, scale_y, scale_z, 0.0f};
    store(sp50, scale_vec);

    // Lines 402b03fc-41c: Matrix-vector multiply (invMatrix × vec)
    vec4f vf8 = load(vec);
    vec4f vf14 = load(sp0[0]);
    vec4f vf15 = load(sp0[1]);
    vec4f vf16 = load(sp0[2]);
    vec4f vf17 = load(sp0[3]);

    vec4f ACC = vmulabc_x(vf14, vf8);
    ACC = vmaddabc_y(ACC, vf15, vf8);
    ACC = vmaddabc_z(ACC, vf16, vf8);
    vec4f vf10 = vmaddbc_w(ACC, vf17, vf8);

    // Line 402b0420: sqc2 vf10,0(a0) → store at sp+0x40
    store(sp40, vf10);

    // Lines 402b0428-434: Component-wise multiply by scale
    vec4f vf5 = load(sp40);
    vec4f vf6 = load(sp50);
    vf5 = vmul(vf5, vf6);  // vmul vf5,vf5,vf6
    store(sp40, vf5);

    // Lines 402b0438-448: Compute length² (dot product with self)
    // Pattern: vmul self + vaddbc.y + vaddbc.z (standard VU0 dot3 sequence)
    vec4f vf7 = load(sp40);
    vec4f vf7_sq = vmul(vf7, vf7);                    // vmul vf7,vf7,vf7 → {x², y², z², w²}
    float lengthSq = vf7_sq.x + vf7_sq.y + vf7_sq.z;  // qmfc2 v0,vf7 + mtc1 v0,f0

    // Lines 402b0450-45c: c.ole.s f0,f3 → compare lengthSq <= 1.0
    // bc1t → return 1 if true, else return 0
    return (lengthSq <= 1.0f) ? 1 : 0;
}
