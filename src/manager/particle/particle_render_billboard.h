#pragma once
// Exact port of particleRenderBillboard (PREVIEW MANAGER 0x402B7B20)
// Name invented: not in the binary

#include "../../kernel/math/vu0_intrinsics.h"
#include <cstdint>
#include <cstring>
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls
#include "particle_effect_struct.h"

// Forward declarations for unported dependencies
extern "C" {
// setupParticleRenderState: setup particle render state

// glLoadMatrixf: set render context

// computeFadeScaleFactor: compute particle alpha

// memset (the boot ELF's)

// iosCopyMatrix: build view matrix

// iosRotMatrixZ: build the quad rotation matrix from the particle angle

// External VU0 projective transform matrix (global at 0x40310b80)
extern uint8_t particleScreenMatrixRow0[16];
extern uint8_t particleScreenMatrixRow1[16];
extern uint8_t particleScreenMatrixRow2[16];
extern uint8_t particleScreenMatrixRow3[16];

// glBegin: begin primitive batch

// glColor4f: set RGBA color

// glTexCoord2fv: submit vertex position

// glVertex4fv: submit UV coordinate

// glEnd: end primitive

// glEnable: finalize render
}

inline constexpr std::uintptr_t kDrawOrderTable = cell::manager::drawOrderTable;

namespace manager {

inline void particleRenderBillboard(::manager::ParticleEmitter* emitter, uint8_t* effectRaw, float* aspect_ratio,
                                    uint8_t* view_params) {
    ::manager::ParticleEffect* const effect = reinterpret_cast<::manager::ParticleEffect*>(effectRaw);
    using namespace vu0;

    ::manager::ParticleRecord* particle_list = emitter->particles.head.get();  // 40107b68 lw s2,296(s4)

    setupParticleRenderState(effectRaw);
    glLoadMatrixf(::UnitMatrix);  // 402b7b6c/78 reloc names UnitMatrix (0x40032FB0)

    int particle_count = emitter->particles.count;
    if (particle_count <= 0) {
        glEnable(0x13);
        return;
    }

    // corners and uvs live in the low-4GB arena: transformParticleUVs takes both as 4-byte words.
    static thread_local const std::uintptr_t s_cornersUvs = ::kernel::ps2mem::createPartition(0x100, 0x10);
    uint8_t (*const corners)[16] =
        reinterpret_cast<uint8_t (*)[16]>(s_cornersUvs);  // 8 corner positions (sp+0x30 to sp+0xb0)
    uint8_t corners_xf[8][16];                            // 8 transformed corners (sp+0x130 to sp+0x1b0)
    uint8_t (*const uvs)[16] =
        reinterpret_cast<uint8_t (*)[16]>(s_cornersUvs + 0x80);  // 8 UV coords (sp+0x200 and sp+0x180)
    uint8_t mat_view[4][16];                                     // View matrix (sp+0x100)
    uint8_t mat_rot[4][16];                                      // quad rotation by the particle angle (sp+0xc0)

    for (int i = 0; i < particle_count; i++) {
        float size = particle_list->life;
        if (size == 0.0f) {
            particle_list = particle_list->next.get();  // 40107f8c lw s2,168(s2)
            continue;
        }

        // Copy particle position
        uint8_t particle_pos[16];
        std::memcpy(particle_pos, particle_list->pos, 16);

        // Compute scaled size
        float size_scaled = emitter->sizeScale * particle_list->size;

        // Compute RGBA
        float r = emitter->color[0] * particle_list->colorR;
        float g = emitter->color[1] * particle_list->colorG;
        float b = emitter->color[2] * particle_list->colorB;
        float alpha_base = computeFadeScaleFactor(particle_list);
        float a = emitter->alphaScale * particle_list->alpha * alpha_base;

        // Clamp RGBA to [0, 1]
        vec4f rgba = {r, g, b, a};
        rgba = vminibc_w(rgba, VF00);  // min(rgba, 1.0)
        rgba = vmaxbc_x(rgba, VF00);   // max(rgba, 0.0)

        float half_size = size_scaled * 0.5f;
        float depth_offset = half_size * aspect_ratio[0];
        float neg_half = -half_size;
        float neg_depth = -depth_offset;

        // The 8 corners in the exact order the binary builds them (sp+0x30, +0x40, ..., +0xa0):
        // Decoded from 40107c4c-40107cd8 (each swc1/sw instruction placing one word).
        float corner_offsets[8][4] = {
            {neg_depth, depth_offset, 0.0f, 1.0f},     // sp+0x30
            {neg_half, half_size, 0.0f, 1.0f},         // sp+0x40
            {depth_offset, depth_offset, 0.0f, 1.0f},  // sp+0x50
            {half_size, half_size, 0.0f, 1.0f},        // sp+0x60
            {depth_offset, neg_depth, 0.0f, 1.0f},     // sp+0x70
            {half_size, neg_half, 0.0f, 1.0f},         // sp+0x80
            {neg_depth, neg_depth, 0.0f, 1.0f},        // sp+0x90
            {neg_half, neg_half, 0.0f, 1.0f}           // sp+0xa0
        };

        for (int j = 0; j < 8; j++) {
            std::memcpy(corners[j], corner_offsets[j], 16);
        }

        // Zero UV buffer
        std::memset((uint8_t*)uvs, 0, 0x80);

        // Build view matrix
        ::kernel::iosCopyMatrix(*reinterpret_cast<::kernel::Mat4*>((uint8_t*)mat_view),
                                *reinterpret_cast<const ::kernel::Mat4*>(view_params));

        // Transform all 8 corners by view matrix
        vec4f center_pos = load(particle_pos);
        center_pos.w = 1.0f;

        for (int j = 0; j < 8; j++) {
            vec4f corner = load(corners[j]);
            vec4f row0 = load(mat_view[0]);
            vec4f row1 = load(mat_view[1]);
            vec4f row2 = load(mat_view[2]);
            vec4f row3 = center_pos;  // Use particle position as 4th row

            vec4f result = mat4_mul_vec4(row0, row1, row2, row3, corner);
            store(corners_xf[j], result);
        }

        // Compute UVs
        // 4010bb5c `daddu a3,zero,zero` clobbers a3 before it is read, so the caller's
        // `daddu a3,s7,zero` (40107d54, a delay slot) is dead and there is no fourth argument.
        transformParticleUVs(static_cast<int>(reinterpret_cast<uintptr_t>(corners)),
                             static_cast<int>(reinterpret_cast<uintptr_t>(uvs)),
                             static_cast<int>(reinterpret_cast<uintptr_t>(particle_list)));

        // rotateBillboard: rotate the quad about view Z by the particle angle
        if (effect->rotateBillboard != 0) {
            const float rot_angle = particle_list->rotate.angle;                              // 40107d64
            ::kernel::iosRotMatrixZ(*reinterpret_cast<::kernel::Mat4*>(mat_rot), rot_angle);  // 40107d68

            // Multiply: mat_rot * mat_view → mat_view
            vec4f rot_rows[4];
            for (int k = 0; k < 4; k++) {
                rot_rows[k] = load(mat_rot[k]);
            }

            for (int k = 0; k < 4; k++) {
                vec4f view_col = load(mat_view[k]);
                vec4f result = mat4_mul_vec4(rot_rows[0], rot_rows[1], rot_rows[2], rot_rows[3], view_col);
                store(mat_view[k], result);
            }

            // Re-transform corners with the rotated matrix
            for (int j = 0; j < 8; j++) {
                vec4f corner = load(corners[j]);
                vec4f row0 = load(mat_view[0]);
                vec4f row1 = load(mat_view[1]);
                vec4f row2 = load(mat_view[2]);
                vec4f row3 = center_pos;

                vec4f result = mat4_mul_vec4(row0, row1, row2, row3, corner);
                store(corners_xf[j], result);
            }
        }

        // Render first triangle strip (4 triangles via indexed draw order)
        glBegin(5);  // triangle strip

        int indices[4];
        std::memcpy(indices, reinterpret_cast<const void*>(kDrawOrderTable), 16);

        glColor4f(rgba.x, rgba.y, rgba.z, rgba.w);
        for (int j = 0; j < 4; j++) {
            int idx = indices[j];
            glTexCoord2fv(reinterpret_cast<const float*>(corners_xf[idx]));
            glVertex4fv(reinterpret_cast<const float*>(uvs[idx]));
        }
        glEnd();

        // Render second triangle strip (8 vertices, alternating alpha)
        glBegin(5);
        for (int j = 0; j < 8; j++) {
            if ((j & 1) == 0) {
                glColor4f(rgba.x, rgba.y, rgba.z, rgba.w);
            } else {
                glColor4f(rgba.x, rgba.y, rgba.z, 0.0f);
            }
            glTexCoord2fv(reinterpret_cast<const float*>(corners_xf[j]));
            glVertex4fv(reinterpret_cast<const float*>(uvs[j]));
        }

        // Cap with 2 more vertices
        glColor4f(rgba.x, rgba.y, rgba.z, rgba.w);
        glTexCoord2fv(reinterpret_cast<const float*>(corners_xf[0]));
        glVertex4fv(reinterpret_cast<const float*>(uvs[0]));

        glColor4f(rgba.x, rgba.y, rgba.z, 0.0f);
        glTexCoord2fv(reinterpret_cast<const float*>(corners_xf[7]));
        glVertex4fv(reinterpret_cast<const float*>(uvs[7]));

        glEnd();

        particle_list = particle_list->next.get();  // 40107f8c
    }

    glEnable(0x13);
}

}  // namespace manager

#include "../render/particle_sprite_includes.h"
// === end transitional wrapper ===
