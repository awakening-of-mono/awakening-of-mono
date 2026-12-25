#pragma once

// Exact port of getBankAngle (PREVIEW MANAGER 0x4020FB30):
// UPGRADED: mods -- getBankAngle is hookable
inline float getBankAngle(uint8_t* obj, float* vec) {
    AOM_MOD_HOOK(getBankAngle, obj, vec);
    using namespace vu0;

    alignas(16) float stack[8];

    // Lines 0x4020fb34-0x4020fb60: Mat4 × vec4 at offset +0x1A0
    uint8_t* mat_ptr = obj + 0x1A0;  // addiu a0, a0, 416

    vec4f vf8 = load(reinterpret_cast<uint8_t*>(vec));
    vec4f vf14 = load(mat_ptr + 0);
    vec4f vf15 = load(mat_ptr + 16);
    vec4f vf16 = load(mat_ptr + 32);
    vec4f vf17 = load(mat_ptr + 48);

    vec4f vf10 = mat4_mul_vec4(vf14, vf15, vf16, vf17, vf8);

    store(reinterpret_cast<uint8_t*>(stack), vf10);  // sqc2 vf10, 0(sp)

    float angle = ::kernel::iosGetATan2fExact(stack[1], stack[0]);

    // Lines 0x4020fb70-0x4020fb84: Subtract constant
    // lui/ori = 0x3FC90FDA = 1.570796... (approximately π/2)
    uint32_t offsetBits = 0x3FC90FDA;
    const float offset = *reinterpret_cast<const float*>(&offsetBits);

    return angle - offset;
}
