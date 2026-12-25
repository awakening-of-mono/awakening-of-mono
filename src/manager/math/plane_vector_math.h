// Exact port of CompletePlaneD (PREVIEW MANAGER 0x402AE130)
// UPGRADED: mods -- CompletePlaneD is hookable
inline void CompletePlaneD(float* plane, const float* point) {
    AOM_MOD_HOOK(CompletePlaneD, plane, point);
    // ((n.x*p.x) + (n.y*p.y)) + (n.z*p.z) with VU0 rounding, the same sum GetPointDistanceFromPlane
    // (0x402AE0A0) forms, so a plane through p reads exactly 0 at p. `0 - dot`, not `-dot`: a +0.0
    // dot gives +0.0.
    const float dot =
        ::vu0::ps2_fadd(::vu0::ps2_fadd(::vu0::ps2_fmul(plane[0], point[0]), ::vu0::ps2_fmul(plane[1], point[1])),
                        ::vu0::ps2_fmul(plane[2], point[2]));
    plane[3] = ::vu0::ps2_fsub(0.0f, dot);
}

// Exact port of GetSTPositionOfVectorPlane (PREVIEW MANAGER 0x402ae158):
// UPGRADED: mods -- GetSTPositionOfVectorPlane is hookable
inline void GetSTPositionOfVectorPlane(float* out0, float* out1, const float* v1, const float* v2, const float* v3) {
    AOM_MOD_HOOK(GetSTPositionOfVectorPlane, out0, out1, v1, v2, v3);
    using namespace vu0;

    // Load vectors
    vec4f vf5 = load(v1);
    vec4f vf6 = load(v2);
    vec4f vf7 = load(v3);

    // First cross: vf8 = cross(vf5, vf6)
    vec4f acc = vopmula(vf5, vf6);
    vec4f vf8 = vopmsub(acc, vf6, vf5);
    // `vsub.w vf8,vf8,vf8` (0x402AE16C) clears only w; the dots below read xyz.

    // Second cross: vf9 = cross(vf8, vf6)
    acc = vopmula(vf8, vf6);
    vec4f vf9 = vopmsub(acc, vf6, vf8);

    // Dot product: vf9 · vf7
    vec4f vf11 = vmul(vf9, vf7);
    float dot1 = vf11.x + vf11.y + vf11.z;

    // Dot product: vf9 · vf5
    vf11 = vmul(vf9, vf5);
    float dot2 = vf11.x + vf11.y + vf11.z;

    // First output: dot1 / dot2
    float result0 = ::vu0::ps2_div(dot1, dot2);

    // Third cross: vf9 = cross(vf8, vf5)
    acc = vopmula(vf8, vf5);
    vf9 = vopmsub(acc, vf5, vf8);

    // Dot product: vf9 · vf7
    vf11 = vmul(vf9, vf7);
    float dot3 = vf11.x + vf11.y + vf11.z;

    // Dot product: vf9 · vf6
    vf11 = vmul(vf9, vf6);
    float dot4 = vf11.x + vf11.y + vf11.z;

    // Second output: dot3 / dot4
    float result1 = ::vu0::ps2_div(dot3, dot4);

    *out0 = result0;
    *out1 = result1;
}

// Exact port of iosgluGetViewCoordPosition (RETAIL MANAGER 0x402144C0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402136D0 -- view x clip x screen is at camera context +0x660
// UPGRADED: mods -- iosgluGetViewCoordPosition is hookable

inline void iosgluGetViewCoordPosition(float* output, const float* input) {
    AOM_MOD_HOOK(iosgluGetViewCoordPosition, output, input);
    using namespace vu0;

    const float* const projMat =
        ::kernel::ps2mem::ps2ptr<const ::manager::CameraContext>(glState()->cameraContext.addr)->matrix660;

    const float* const viewMat = reinterpret_cast<const float*>(&glMatrixStack()[glMatrixStackIndex()]);

    const vec4f vf10 = load(input);

    // 400636f8-40063704: vf11..vf14 = the four rows of viewMat.
    const vec4f vf11 = load(reinterpret_cast<const uint8_t*>(viewMat) + 0);
    const vec4f vf12 = load(reinterpret_cast<const uint8_t*>(viewMat) + 16);
    const vec4f vf13 = load(reinterpret_cast<const uint8_t*>(viewMat) + 32);
    const vec4f vf14 = load(reinterpret_cast<const uint8_t*>(viewMat) + 48);

    // 40063708-40063714: vf15..vf18 = the four rows of projMat.
    const vec4f vf15 = load(projMat + 0);
    const vec4f vf16 = load(projMat + 4);
    const vec4f vf17 = load(projMat + 8);
    const vec4f vf18 = load(projMat + 12);

    // The last term (word 0x4BE074CB) broadcasts vf0, not vf10, so it contributes row3 * 1.0, an
    // affine translate.
    vec4f vf19;
    vf19.x = vf11.x * vf10.x + vf12.x * vf10.y + vf13.x * vf10.z + vf14.x * 1.0f;
    vf19.y = vf11.y * vf10.x + vf12.y * vf10.y + vf13.y * vf10.z + vf14.y * 1.0f;
    vf19.z = vf11.z * vf10.x + vf12.z * vf10.y + vf13.z * vf10.z + vf14.z * 1.0f;
    vf19.w = vf11.w * vf10.x + vf12.w * vf10.y + vf13.w * vf10.z + vf14.w * 1.0f;

    // 40063728-40063734: the same shape, but the .w term broadcasts vf19.w (raw 0x4bf3950b,
    //   ft = 10011 = vf19), so this one is a full mat4 x vec4.
    vec4f vf20;
    vf20.x = vf15.x * vf19.x + vf16.x * vf19.y + vf17.x * vf19.z + vf18.x * vf19.w;
    vf20.y = vf15.y * vf19.x + vf16.y * vf19.y + vf17.y * vf19.z + vf18.y * vf19.w;
    vf20.z = vf15.z * vf19.x + vf16.z * vf19.y + vf17.z * vf19.z + vf18.z * vf19.w;
    vf20.w = vf15.w * vf19.x + vf16.w * vf19.y + vf17.w * vf19.z + vf18.w * vf19.w;

    const float Q = ::vu0::ps2_div(1.0f, vf20.w);
    vec4f result;
    result.x = vf20.x * Q;
    result.y = vf20.y * Q;
    result.z = vf20.z * Q;
    result.w = 1.0f * Q;  // vf0.w is 1.0, so the W lane carries 1/w, NOT 1.0

    store(reinterpret_cast<uint8_t*>(output), result);

    output[0] = output[0] - 2048.0f;
    output[1] = output[1] - 2048.0f;
}
