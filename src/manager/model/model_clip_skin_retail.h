#pragma once

#include "../camera/camera_context_struct.h"
#include "disp_model_class_struct.h"
#include "nmo_model_header_struct.h"
#include <cstdint>
#include <cmath>
#include <cstring>  // std::memset (the 0x4021d1d4 memset call)
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/math/ios_matrix.h"         // kernel::iosApplyRotMatrix (RETAIL 0x4000c9d8)
#include "../../kernel/render/gs_vram_backend.h"  // kernel::GsVramBackend::autoFit / autoFitScale

#ifndef CAMERA_CONTEXT_DEFINED
#define CAMERA_CONTEXT_DEFINED
#endif
namespace manager {
CameraContext* iosgluGetCameraContext();
}

namespace manager {

// Exact port of modelClipDistanceFade (RETAIL MANAGER 0x4021ce50), unnamed FUN_4021ce50
// Name invented: not in the binary
// UNRECOVERABLE: the position of the float argument relative to the three integer arguments.
//   PS2 EABI draws its GPR ($4..$11) and FP ($f12..) argument registers from INDEPENDENT
//   pools, so `f(int,int,int,float)` and any interleaving that keeps a0/a1/a2 and f12 in that
//   relative order assemble to byte-identical PS2 code; the binary cannot decide between them.
//   CHOICE — the float goes LAST.  Tie-breaker: it is what every other mixed-argument port in
//   this tree does (e.g. r3SndSepSetVol_4001d0c0(uint8_t*, float) in
//   manager/audio/sound_3d_calc.h), and both call sites are written here, so nothing
//   else has to agree with it.
//
// Note on `ei`/`di`: this function has none — unlike model_clip_project_and_distance below.
inline float modelClipDistanceFade(int32_t modelRes, int32_t matBlock, int32_t posMtx, float lodIn) {
    using namespace ::vu0;
    using ::kernel::ps2mem::ps2ptr;
    ::manager::DispModelClass* const matBlockObj = ps2ptr<::manager::DispModelClass>(static_cast<uint32_t>(matBlock));

    alignas(16) float posMat[16];
    alignas(16) float modelPos[4];
    alignas(16) float viewDir[4];

    const float f21 = lodIn;  // 0x4021ce70 mov.s f21,f12
    float fadeDist = -1.0f;   // 0x4021ce8c lui at,0xbf80 / 0x4021ce90 mtc1 at,f20

    ::kernel::iosCopyMatrix(*reinterpret_cast<::kernel::Mat4*>(posMat),
                            *reinterpret_cast<const ::kernel::Mat4*>(
                                reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(posMtx)))));

    ::manager::NmoModelHeader* const modelHdr = ps2ptr<::manager::NmoModelHeader>(static_cast<uint32_t>(modelRes));
    const int32_t curve = modelHdr->distanceFade;

    const uint32_t sel = static_cast<uint32_t>((static_cast<int64_t>(modelHdr->flags) >> 3) & 7);

    if (sel < 7) {
        switch (sel) {
        case ::manager::kNmoDistanceFadeNone:
            // table[0] = 0x4021d2f4: mov.s f0,f21 then straight into the epilogue. No curve
            // evaluation and no store to matBlock+0x248.
            return f21;

        case ::manager::kNmoDistanceFadeSlot1:
            // table[1] = 0x4021ced0: beq zero,zero,0x4021d1b8 with `lwc1 f20,564(s4)` in the
            // delay slot.
            fadeDist = matBlockObj->lodDistances[1];
            break;

        case ::manager::kNmoDistanceFadeCameraXZ: {
            // table[2] = 0x4021ced8 — HORIZONTAL distance to the camera position.
            {
                store(modelPos, *reinterpret_cast<const vec4f*>(modelHdr->boundSphere));  // lq / sq v,64(sp)
                modelPos[3] = 1.0f;                                                       // swc1 f0,76(sp)
                store(modelPos, mat4_mul_vec4(load(posMat), load(&posMat[4]), load(&posMat[8]), load(&posMat[12]),
                                              load(modelPos)));  // vmulabc.x .. vmaddbc.w vf10 ; sqc2
            }
            const ::manager::CameraContext* const ctx = ::manager::iosgluGetCameraContext();  // 0x4021cf18
            const vec4f vf5in = load(modelPos);
            const vec4f vf6 = load(reinterpret_cast<const uint8_t*>(ctx->position));
            vec4f vf5 = vsub(vf5in, vf6);  // 0x4021cf2c vsub.xyz
            vf5.w = vf5in.w;
            store(modelPos, vf5);
            reinterpret_cast<int32_t&>(modelPos[1]) = 0;
            fadeDist = ::vu0::length3(load(modelPos));  // 0x4021cf38..0x4021cf58
            break;
        }

        case ::manager::kNmoDistanceFadeCamera: {
            // table[3] = 0x4021cf68 — full 3D distance to the camera position.  Same preamble,
            // but 0x4021cfbc is `vsub.xyzw vf7,vf5,vf6` into a scratch register: nothing is
            // stored back and no lane is zeroed.
            {
                store(modelPos, *reinterpret_cast<const vec4f*>(modelHdr->boundSphere));  // lq / sq v,64(sp)
                modelPos[3] = 1.0f;                                                       // swc1 f0,76(sp)
                store(modelPos, mat4_mul_vec4(load(posMat), load(&posMat[4]), load(&posMat[8]), load(&posMat[12]),
                                              load(modelPos)));  // vmulabc.x .. vmaddbc.w vf10 ; sqc2
            }
            const ::manager::CameraContext* const ctx = ::manager::iosgluGetCameraContext();  // 0x4021cfa8
            const vec4f vf5 = load(modelPos);
            const vec4f vf6 = load(reinterpret_cast<const uint8_t*>(ctx->position));  // 0x4021cfb0
            const vec4f vf7 = vsub(vf5, vf6);
            fadeDist = ::vu0::length3(vf7);  // 0x4021cfc0..0x4021cfdc
            break;
        }

        case ::manager::kNmoDistanceFadeCameraX: {
            {
                store(modelPos, *reinterpret_cast<const vec4f*>(modelHdr->boundSphere));  // lq / sq v,64(sp)
                modelPos[3] = 1.0f;                                                       // swc1 f0,76(sp)
                store(modelPos, mat4_mul_vec4(load(posMat), load(&posMat[4]), load(&posMat[8]), load(&posMat[12]),
                                              load(modelPos)));  // vmulabc.x .. vmaddbc.w vf10 ; sqc2
            }
            {
                const ::manager::CameraContext* const ctx = ::manager::iosgluGetCameraContext();     // 0x4021d028
                const float camCoord = ctx->position[0];                                             // lwc1 f1,320(v0)
                const float modelCoord = modelPos[0];                                                // lwc1 f0,64(sp)
                if (::vu0::ps2_fsub(modelCoord, camCoord) < 0.0f) {                                  // 0x4021d040/44
                    const ::manager::CameraContext* const c2 = ::manager::iosgluGetCameraContext();  // 0x4021d068
                    fadeDist = -(::vu0::ps2_fsub(modelPos[0],
                                                 c2->position[0]));  // 0x4021d190/98
                } else {
                    const ::manager::CameraContext* const c2 = ::manager::iosgluGetCameraContext();  // 0x4021d04c
                    fadeDist = ::vu0::ps2_fsub(modelPos[0],
                                               c2->position[0]);  // 0x4021d1b4
                }
            }
            break;
        }

        case ::manager::kNmoDistanceFadeCameraY: {
            // table[5] = 0x4021d080 — |transformed.y - cameraPos.y| (ctx+0x144, sp+0x44).
            {
                store(modelPos, *reinterpret_cast<const vec4f*>(modelHdr->boundSphere));  // lq / sq v,64(sp)
                modelPos[3] = 1.0f;                                                       // swc1 f0,76(sp)
                store(modelPos, mat4_mul_vec4(load(posMat), load(&posMat[4]), load(&posMat[8]), load(&posMat[12]),
                                              load(modelPos)));  // vmulabc.x .. vmaddbc.w vf10 ; sqc2
            }
            {
                const ::manager::CameraContext* const ctx = ::manager::iosgluGetCameraContext();  // 0x4021d0c0
                const float camCoord = ctx->position[1];
                const float modelCoord = modelPos[1];
                if (::vu0::ps2_fsub(modelCoord, camCoord) < 0.0f) {                                  // 0x4021d0d8/dc
                    const ::manager::CameraContext* const c2 = ::manager::iosgluGetCameraContext();  // 0x4021d100
                    fadeDist = -(::vu0::ps2_fsub(modelPos[1], c2->position[1]));
                } else {
                    const ::manager::CameraContext* const c2 = ::manager::iosgluGetCameraContext();  // 0x4021d0e4
                    fadeDist = ::vu0::ps2_fsub(modelPos[1], c2->position[1]);
                }
            }
            break;
        }

        case ::manager::kNmoDistanceFadeCameraZ: {
            // table[6] = 0x4021d118 — |transformed.z - cameraPos.z| (ctx+0x148, sp+0x48).
            // 0x4021d174 is `bc1f 0x4021d1a0`, the opposite sense of cases 4/5's `bc1t`, and
            // the two arms are swapped to match, so the result is the same absolute value.
            {
                store(modelPos, *reinterpret_cast<const vec4f*>(modelHdr->boundSphere));  // lq / sq v,64(sp)
                modelPos[3] = 1.0f;                                                       // swc1 f0,76(sp)
                store(modelPos, mat4_mul_vec4(load(posMat), load(&posMat[4]), load(&posMat[8]), load(&posMat[12]),
                                              load(modelPos)));  // vmulabc.x .. vmaddbc.w vf10 ; sqc2
            }
            {
                const ::manager::CameraContext* const ctx = ::manager::iosgluGetCameraContext();  // 0x4021d158
                const float camCoord = ctx->position[2];
                const float modelCoord = modelPos[2];
                if (::vu0::ps2_fsub(modelCoord, camCoord) < 0.0f) {                                  // 0x4021d170/74
                    const ::manager::CameraContext* const c2 = ::manager::iosgluGetCameraContext();  // 0x4021d17c
                    fadeDist = -(::vu0::ps2_fsub(modelPos[2],
                                                 c2->position[2]));  // 0x4021d190/98
                } else {
                    const ::manager::CameraContext* const c2 = ::manager::iosgluGetCameraContext();  // 0x4021d1a0
                    fadeDist = ::vu0::ps2_fsub(modelPos[2],
                                               c2->position[2]);  // 0x4021d1b4
                }
            }
            break;
        }

        default:
            break;  // unreachable: sel < 7 and cases 0..6 are exhaustive
        }
    }

    // 0x4021d1b8 — every metric case reloads `ld a0,24(s1)` on its way here (cases 1 and the
    // sel==7 path keep the load from 0x4021ce9c; it is the same cell either way).
    // dsll v0,a0,26 / dsra32 v0,v0,0 / andi v0,v0,1  ->  bit 6.
    if (((static_cast<int64_t>(modelHdr->flags) >> 6) & 1) != 0) {
        std::memset(viewDir, 0, 16);
        // 0x4021d1f4 swc1 f0,88(sp) is the JAL's DELAY SLOT, so the -1.0f (loaded at
        // 0x4021d1dc/e0) lands at sp+0x58 — the .z lane — BEFORE iosApplyRotMatrix runs.
        // The input vector is therefore (0, 0, -1, 0).
        viewDir[2] = -1.0f;
        ::kernel::iosApplyRotMatrix(  // jal 0x4000c9d8 (a0 = a2 = sp+0x50, a1 = posMtx)
            *reinterpret_cast<::kernel::Mat4*>(viewDir), *ps2ptr<const ::kernel::Mat4>(static_cast<uint32_t>(posMtx)),
            *reinterpret_cast<const ::kernel::Mat4*>(viewDir));
        const ::manager::CameraContext* const ctx = ::manager::iosgluGetCameraContext();  // 0x4021d1f8
        const vec4f vf5 = load(viewDir);                                                  // 0x4021d204
        const vec4f vf6 = load(reinterpret_cast<const uint8_t*>(ctx->direction));         // 0x4021d200/08
        const vec4f one = vaddbc_w(VF00, VF00);                                           // vaddbc.x.w: .x = 1
        const vec4f p = vmul(vf5, vf6);                                                   // vmul.xyz
        const float dot3 =
            vmaddbc_z(vmaddabc_y(vaddabc_x(VF00, p), one, p), one, p).x;  // vaddabc.x.x ; vmaddabc.x.y ; vmaddbc.x.z
        if (dot3 < 0.0f) {
            return -3.0f;
        }
    }

    const float x0 = ps2ptr<const ::manager::NmoDistanceFadeCurve>(static_cast<uint32_t>(curve))
                         ->keys[0]
                         .distance;  // 0x4021d240 lwc1 f1,0(s2)
    float fadeValue;
    if (fadeDist < x0) {  // 0x4021d244/48
        fadeValue = ps2ptr<const ::manager::NmoDistanceFadeCurve>(static_cast<uint32_t>(curve))
                        ->keys[0]
                        .value;  // 0x4021d254 lwc1 f0,4(s2)
    } else {
        const float x1 = ps2ptr<const ::manager::NmoDistanceFadeCurve>(static_cast<uint32_t>(curve))
                             ->keys[1]
                             .distance;  // 0x4021d24c lwc1 f4,8(s2)
        if (fadeDist < x1) {             // 0x4021d258/5c
            const float y0 = ps2ptr<const ::manager::NmoDistanceFadeCurve>(static_cast<uint32_t>(curve))
                                 ->keys[0]
                                 .value;  // 0x4021d264 lwc1 f3,4(s2)
            const float y1 = ps2ptr<const ::manager::NmoDistanceFadeCurve>(static_cast<uint32_t>(curve))
                                 ->keys[1]
                                 .value;  // 0x4021d270 lwc1 f0,12(s2)
            fadeValue = ::vu0::ps2_fadd(
                y0, ::vu0::ps2_div(::vu0::ps2_fmul(::vu0::ps2_fsub(y1, y0), ::vu0::ps2_fsub(fadeDist, x0)),
                                   ::vu0::ps2_fsub(x1, x0)));
        } else {
            const float x2 = ps2ptr<const ::manager::NmoDistanceFadeCurve>(static_cast<uint32_t>(curve))
                                 ->keys[2]
                                 .distance;  // 0x4021d260 lwc1 f1,16(s2)
            if (fadeDist < x2) {             // 0x4021d278/7c
                const float y1 = ps2ptr<const ::manager::NmoDistanceFadeCurve>(static_cast<uint32_t>(curve))
                                     ->keys[1]
                                     .value;  // 0x4021d284 lwc1 f3,12(s2)
                const float y2 = ps2ptr<const ::manager::NmoDistanceFadeCurve>(static_cast<uint32_t>(curve))
                                     ->keys[2]
                                     .value;  // 0x4021d28c lwc1 f0,20(s2)
                fadeValue = ::vu0::ps2_fadd(
                    y1, ::vu0::ps2_div(::vu0::ps2_fmul(::vu0::ps2_fsub(y2, y1), ::vu0::ps2_fsub(fadeDist, x1)),
                                       ::vu0::ps2_fsub(x2, x1)));
            } else {
                const float x3 = ps2ptr<const ::manager::NmoDistanceFadeCurve>(static_cast<uint32_t>(curve))
                                     ->keys[3]
                                     .distance;  // 0x4021d280 lwc1 f4,24(s2)
                const float y3 = ps2ptr<const ::manager::NmoDistanceFadeCurve>(static_cast<uint32_t>(curve))
                                     ->keys[3]
                                     .value;  // 0x4021d2a0 lwc1 f0,28(s2) — the delay
                                              //   slot of a plain bc1f, so it always runs
                if (fadeDist < x3) {          // 0x4021d298/9c
                    const float y2 = ps2ptr<const ::manager::NmoDistanceFadeCurve>(static_cast<uint32_t>(curve))
                                         ->keys[2]
                                         .value;  // 0x4021d2a4 lwc1 f3,20(s2)
                    fadeValue = ::vu0::ps2_fadd(
                        y2, ::vu0::ps2_div(::vu0::ps2_fmul(::vu0::ps2_fsub(y3, y2), ::vu0::ps2_fsub(fadeDist, x2)),
                                           ::vu0::ps2_fsub(x3, x2)));
                } else {
                    fadeValue = y3;
                }
            }
        }
    }

    const float remain = ::vu0::ps2_fsub(1.0f, fadeValue);
    matBlockObj->fadeTransparency = remain;
    if (0x1.fae146p-1f <= remain) {  // 0x3F7D70A3 (4021d2d0), one ULP below 0.99f
        return -3.0f;
    }
    return f21;  // 0x4021d2f4 mov.s f0,f21
}

// Exact port of model_clip_project_and_distance (RETAIL MANAGER 0x4021EBC0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4021D5E0 -- the world->clip matrix is at camera context +0x5A0
// UPGRADED: AOM_AUTOFIT -- the sphere margin r*m00 takes the 4:3 m00 (m00 x the Hor+ scale)
// UPGRADED: mods -- model_clip_project_and_distance is hookable
inline float model_clip_project_and_distance(::vu0::vec4f* outWorld, int32_t matBlock, const ::vu0::vec4f* point,
                                             int32_t posMtxAddr, const CameraContext* ctx) {
    AOM_MOD_HOOK(model_clip_project_and_distance, outWorld, matBlock, point, posMtxAddr, ctx);
    using namespace ::vu0;
    using ::kernel::ps2mem::ps2ptr;
    // 0x4021ebd8 di / 0x4021ed4c ei bracket the body; the host has no interrupts to mask.

    // 0x4021ebc0..0x4021ebd4 — the four context sub-matrices and the output slot.
    const uint8_t* const camPosRows = reinterpret_cast<const uint8_t*>(ctx->position);
    const uint8_t* const clipMat = reinterpret_cast<const uint8_t*>(ctx->clipMatrix);
    const uint8_t* const mat5A0 = reinterpret_cast<const uint8_t*>(ctx->matrix5A0);
    const uint8_t* const viewMat = reinterpret_cast<const uint8_t*>(ctx->viewMatrix);
    ::manager::DispModelClass* const matBlockObj =
        ::kernel::ps2mem::ps2ptr<::manager::DispModelClass>(static_cast<uint32_t>(matBlock));

    const ::kernel::Mat4* const posMtx = ps2ptr<const ::kernel::Mat4>(static_cast<uint32_t>(posMtxAddr));
    const vec4f vf1 = *point;
    const vec4f vf20 = load(posMtx->m[0]);
    const vec4f vf21 = load(posMtx->m[1]);
    const vec4f vf22 = load(posMtx->m[2]);
    const vec4f vf23 = load(posMtx->m[3]);

    // 0x4021ebf0..0x4021ebfc — vf25 = posMtx * vf1, but the final madd broadcasts vf0.w (= 1),
    // not vf1.w, so row 3 is added once regardless of the point's own w.
    const vec4f vf25 = mat4_mul_vec4(vf20, vf21, vf22, vf23, vec4f{vf1.x, vf1.y, vf1.z, VF00.w});

    vec4f vf26 = VF00;               // vmove.yzw vf26,vf0
    vf26.x = vaddbc_w(VF00, vf1).x;  // vaddbc.x.w vf26,vf0,vf1

    *outWorld = vf25;

    // 0x4021ec0c..0x4021ec28 — vf26 = M(ctx+0x1e0) * vf26; the final madd broadcasts vf26.w.
    {
        const vec4f r0 = load(clipMat + 0x00), r1 = load(clipMat + 0x10);
        const vec4f r2 = load(clipMat + 0x20), r3 = load(clipMat + 0x30);
        vf26 = mat4_mul_vec4(r0, r1, r2, r3, vf26);
    }

    vec4f vf27;
    {
        const vec4f r0 = load(mat5A0 + 0x00), r1 = load(mat5A0 + 0x10);
        const vec4f r2 = load(mat5A0 + 0x20), r3 = load(mat5A0 + 0x30);
        vf27 = mat4_mul_vec4(r0, r1, r2, r3, vec4f{vf25.x, vf25.y, vf25.z, VF00.w});
        if (::kernel::GsVramBackend::autoFit())
            vf26.x = vf26.x * ::kernel::GsVramBackend::autoFitScale();
        vf27.w = vaddbc_x(vf27, vf26).w;  // 0x4021ec4c vaddbc.w.x vf27,vf27,vf26
    }
    const uint32_t clip27 = vclipw(vf27);  // 0x4021ec50 / 0x4021ec68 cfc2 v1,vc18

    const vec4f vf2 = load(camPosRows);
    const vec4f rv0 = load(viewMat + 0x00), rv1 = load(viewMat + 0x10);
    const vec4f rv2 = load(viewMat + 0x20), rv3 = load(viewMat + 0x30);

    // 0x4021ec6c..0x4021ece8 computes these four products twice; the second pass rewrites the same values.
    const vec4f vf24b = mat4_mul_vec4(rv0, rv1, rv2, rv3, vf20);
    const vec4f vf25b = mat4_mul_vec4(rv0, rv1, rv2, rv3, vf21);
    const vec4f vf26b = mat4_mul_vec4(rv0, rv1, rv2, rv3, vf22);
    const vec4f vf27b = mat4_mul_vec4(rv0, rv1, rv2, rv3, vf23);

    // 0x4021ecec..0x4021ed0c — vf28 = (vf24b,vf25b,vf26b,vf27b) * vf1 (final madd broadcasts
    // vf0.w = 1), then the two masked vmr32s, then the .x/.z adjustments, then the store to
    // matBlock+0x230 (PS2 RAM — this is the renderer's sort priority).
    vec4f vf28 = mat4_mul_vec4(vf24b, vf25b, vf26b, vf27b, vec4f{vf1.x, vf1.y, vf1.z, VF00.w});
    vf28.y = vf28.z;                                              // vmr32.y  vf28,vf28 (src.z -> .y)
    vf28.x = vf28.y;                                              // vmr32.x  vf28,vf28 (src.y -> .x, post-update)
    vf28.x = vaddbc_w(vf28, vf1).x;                               // vaddbc.x.w vf28,vf28,vf1
    vf28.z = vsubbc_w(vf28, vf1).z;                               // vsubbc.z.w vf28,vf28,vf1
    *reinterpret_cast<vec4f*>(matBlockObj->lodDistances) = vf28;  // sqc2 vf28,0(a1)

    float dist;
    if ((clip27 & 0x3f) != 0) {
        // vsub.xyzw vf26,vf25,vf2, then vmul.xyz + the vmulabc.w chain + vsqrt Q (0x4021ed20..38).
        dist = ::vu0::length3(vsub(vf25b, vf2));
    } else {
        dist = -1.0f;  // 0x4021ed5c lui at,0xbf80
    }
    return dist;
}

}  // namespace manager
