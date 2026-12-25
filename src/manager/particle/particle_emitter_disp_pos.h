#pragma once

#include <cstdint>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/math/ios_math_constants.h"  // All1Vector -- GLOBAL scope, not ::kernel::
#include "particle_effect_struct.h"

namespace manager {

// Exact port of calcParticleEmitterDispPos (PREVIEW MANAGER 0x402B4DF8)
// Name invented: not in the binary
// UPGRADED: mods -- calcParticleEmitterDispPos is hookable
//   Processes vector data based on a mode flag. Performs VU0 vector operations
//   including addition, scaling, and normalization. 127 instructions.
inline void calcParticleEmitterDispPos(uint8_t* emitter, uint8_t* lod, uint8_t* effect, uint8_t* matrix,
                                       uint8_t* facingMatrix) {
    AOM_MOD_HOOK(calcParticleEmitterDispPos, emitter, lod, effect, matrix, facingMatrix);
    // Prologue: 40104df8-40104e0c
    uint8_t* t1 = emitter;
    ::manager::ParticleEmitter* const t1Obj = reinterpret_cast<::manager::ParticleEmitter*>(t1);
    ::manager::ParticleEffectLod* t3 = reinterpret_cast<::manager::ParticleEffectLod*>(lod);
    ::manager::ParticleEffect* a2 = reinterpret_cast<::manager::ParticleEffect*>(effect);
    uint8_t* a3 = matrix;
    uint8_t* t4 = facingMatrix;

    uint32_t dispPosDoneFlag = static_cast<uint32_t>(t1Obj->dispPosDone);

    if (dispPosDoneFlag != 0) {
        return;
    }

    // 40104e10-40104e1c: load global structure from section 10
    // Reloc: section 10 base 0x40314740 + addend 0x4EB0 = 0x403195F0
    uint8_t* global_data =
        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(cell::manager::particleDispPosScale));

    uint32_t mode = static_cast<uint32_t>(t3->colorSourceMode);

    // 40104e20-40104e34: load two 128-bit values from global into stack
    vu0::vec4f stack_vec0, stack_vec1;
    stack_vec0 = vu0::load(global_data + 0);
    stack_vec1 = vu0::load(global_data + 8);

    bool flag = false;

    // 40104e30-40104ec0: mode switch
    if (mode == 1) {
        stack_vec0 = vu0::load(a3 + 48);
        flag = true;
    } else if (mode == 0 || mode >= 6) {
        const float* all1_array = ::All1Vector;
        vu0::vec4f all1 = {all1_array[0], all1_array[1], all1_array[2], all1_array[3]};
        *reinterpret_cast<vu0::vec4f*>(t1Obj->color) = all1;
    } else {
        // Modes 2-5: complex vector arithmetic
        // 40104e4c-40104ea8: VU0 vector operations
        vu0::vec4f vf5, vf6;

        // Load and add vectors from a3 at offsets 0, 16, 32
        vf5 = vu0::load(a3 + 0);
        vf6 = vu0::load(a3 + 16);
        vf5 = vu0::vadd_xyz(vf5, vf6);

        vf6 = vu0::load(a3 + 32);
        vf5 = vu0::vadd_xyz(vf5, vf6);

        // Scale by 1/3 (0x3EAAAAAA ≈ 0.333333f)
        // 0x3EAAAAAA = 0.333333343f. A compound literal `(const uint32_t){...}` is C, not
        // C++ (C4576/C2101); name the constant so its address can be taken.
        static const uint32_t kThirdBits = 0x3EAAAAAAu;
        float scale_third = *reinterpret_cast<const float*>(&kThirdBits);
        vf6 = vu0::qmtc2(scale_third);
        vf5 = vu0::vmulbc_xyz_x(vf5, vf6);

        // Add offset from a3+48
        vf6 = vu0::load(a3 + 48);
        vf5 = vu0::vadd_xyz(vf5, vf6);

        stack_vec0 = vf5;
        flag = true;
    }

    // 40104ecc-40104f6c: process stack vector if flag is set
    if (flag) {
        // 40104ed8-40104eec: scale by factor from t3+108
        // vmulbc.xyz.x vf5,vf5,vf6 - xyz mask, broadcast x
        float scale_factor = t3->colorSourceScale;
        vu0::vec4f vf5 = stack_vec0;
        vf5 = {vf5.x * scale_factor, vf5.y * scale_factor, vf5.z * scale_factor, vf5.w};
        stack_vec0 = vf5;

        // 40104ef0-40104f34: clamp each XYZ component to [0, 1]
        float* vec_ptr = reinterpret_cast<float*>(&stack_vec0);
        for (int i = 0; i < 3; i++) {
            if (vec_ptr[i] < 0.0f) {
                vec_ptr[i] = 0.0f;
            } else if (vec_ptr[i] > 1.0f) {
                vec_ptr[i] = 1.0f;
            }
        }

        float blend = t3->colorSourceBlend;
        vu0::vec4f vf8 = {0, 0, 0, 1.0f - blend};  // vf0.w=1, subtract blend

        const float* all1_array = ::All1Vector;
        vu0::vec4f all1_vec = {all1_array[0], all1_array[1], all1_array[2], all1_array[3]};

        // Compute: vf5 = stack_vec0 * blend + all1_vec * (1 - blend)
        vu0::vec4f acc = {stack_vec0.x * blend, stack_vec0.y * blend, stack_vec0.z * blend, stack_vec0.w};
        vf5 = {acc.x + all1_vec.x * vf8.w, acc.y + all1_vec.y * vf8.w, acc.z + all1_vec.z * vf8.w, acc.w};

        // Store to t1+112
        vu0::store(t1Obj->color, vf5);
    }

    // 40104f68-40104f90: always copy a3+48 to t1+128
    vu0::vec4f vec_48 = vu0::load(a3 + 48);
    vu0::store(t1Obj->dispPos, vec_48);

    uint32_t lightModeVal = static_cast<uint32_t>(t3->lightMode);
    if (lightModeVal == 1 || static_cast<uint32_t>(a2->angleMode) == 2) {
        // Copy and negate direction vector
        float dirX = *reinterpret_cast<float*>(t4 + 0);
        float dirY = *reinterpret_cast<float*>(t4 + 16);
        float dirZ = *reinterpret_cast<float*>(t4 + 32);

        t1Obj->facingDir[0] = dirX;
        t1Obj->facingDir[1] = dirY;
        t1Obj->facingDir[2] = dirZ;
        reinterpret_cast<uint32_t&>(t1Obj->facingDir[3]) = 0;

        // Negate the vector
        vu0::vec4f vf5 = vu0::load(t1Obj->facingDir);
        vu0::vec4f vf6 = vu0::qmtc2(-1.0f);
        vf5 = vu0::vmulbc_xyz_x(vf5, vf6);
        vu0::store(t1Obj->facingDir, vf5);

        // Normalize
        vf5 = vu0::load(t1Obj->facingDir);
        vu0::vec4f vf7 = vu0::vmul(vf5, vf5);  // dot product prep
        vf7.w = vf7.x + vf7.y + vf7.z;         // manual dot product
        float rsqrt_val = vu0::vrsqrt(1.0f, vf7.w);
        vf5.x *= rsqrt_val;
        vf5.y *= rsqrt_val;
        vf5.z *= rsqrt_val;
        vu0::store(t1Obj->facingDir, vf5);
    }

    t1Obj->dispPosDone = 1;

    // Return (40104ff4: jr ra, 40104ff8: addiu sp,sp,16)
}

}  // namespace manager
