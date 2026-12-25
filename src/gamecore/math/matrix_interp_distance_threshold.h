#pragma once
#include "geom_vu0_decls.h"
#include "../effects/walk_packed_block_headers.h"
#include "../../manager/character/character_class_struct.h"
#include "../../kernel/isys/isys_module_obj_struct.h"
#include "../../manager/model/nmo_model_header_struct.h"
#include "../effects/blood_particle_struct.h"

namespace gamecore {

// Exact port of matrixInterpDistanceThreshold (PREVIEW GAMECORE 0x40146420)
// Name invented: not in the binary
// UPGRADED: mods -- matrixInterpDistanceThreshold is hookable
//
// UNRECOVERABLE: PS2 EABI draws GPR and FP argument registers from independent pools, so the
//   source ORDER of the two trailing GPR args (t0/t1) and the two floats (f12/f13) is
//   undecidable — every ordering compiles to byte-identical PS2 code.  This body never READS
//   incoming t0/t1 over its whole 265-instruction extent, so they cannot be recovered from it
//   at all; they come from the ONE call site, effect_blood_set 0x40147a98 `lw t0,260(a2)` /
//   0x40147a9c `lh t1,436(a1)`.  CHOICE: GPRs first, then the floats — the order
//   the call site already uses, which is the only constraint available.
inline void matrixInterpDistanceThreshold(uint8_t* outBuf, ::manager::CharacterClass* obj, uint8_t* state,
                                          const uint8_t* refPos, int32_t arg5, int16_t arg6, float threshold,
                                          float speedMul) {
    AOM_MOD_HOOK(matrixInterpDistanceThreshold, outBuf, obj, state, refPos, arg5, arg6, threshold, speedMul);
    using namespace vu0;

    // XFF sym_idx=2, sect=5, symBase 0x40208df0; addends 0x1034/0x1038/0x103c/0x1040/0x1050.
    float* const gScalarA = &bloodEmitParamF17();
    float* const gScalarB = &bloodEmitParamF16();
    int32_t* const gRingMax = &bloodParticleCount();
    const float* const gVec = &bloodEmitParamF12();
    int32_t* const gRing = &matrixInterpRingIndex();

    uint8_t* subGeomCursor = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(  // 0x40146478
        reinterpret_cast<const ::manager::NmoModelHeader*>(state)->subGeometries));
    const ::manager::DispModelClass* const matrixHead =
        ::kernel::ps2mem::ps2ptr<const ::manager::DispModelClass>(  // 0x40146474
            obj->layout.dispBlock.addr);
    const uint32_t resultBase =  // 0x4014647c/84
        reinterpret_cast<const ::kernel::IsysModuleObj*>(static_cast<uintptr_t>(matrixHead->model.addr))->elfInfo;
    uint8_t* const blockBase = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(  // 0x4014648c
        reinterpret_cast<const ::manager::NmoModelHeader*>(state)->surfaces));

    int32_t entryLen = *reinterpret_cast<const int32_t*>(subGeomCursor);  // 0x40146480
    if (entryLen == 0)
        return;  // 0x40146490

    // The 16-byte block the caller passes to 0x40145fb8 in v0 (0x4014651c).  The callee clears
    // +0/+4, always writes +8, and READS +12 (its 0x401462bc `lw v1,12(t0)`), so +12 is an
    // INPUT and must carry `state`.
    alignas(16) uint32_t control[4] = {0u, 0u, 0u, static_cast<uint32_t>(reinterpret_cast<uintptr_t>(state))};
    int32_t resultCount = 0;  // sp+112

    for (;;) {
        const int32_t blockIdx = *reinterpret_cast<const int32_t*>(subGeomCursor + 8);
        uint8_t* const entryData = blockBase + (blockIdx * 9) * 32;  // 0x4014649c-ac
        const uint64_t flags = reinterpret_cast<const ::manager::NmoSurface*>(entryData)->flags;

        if (((flags >> 18) & 1u) == 0u) {  // 0x401464b8-c4
            const float emitBase = ((flags >> 19) & 1u) ? (*gScalarA * 0.5f) : *gScalarA;
            const float emitScale = emitBase * speedMul;  // 0x40146500

            uint8_t* packetCursor = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(  // 0x40146504
                *reinterpret_cast<const uint32_t*>(subGeomCursor + 0x10)));
            uint8_t* const dataEnd = packetCursor + entryLen;  // 0x40146508

            for (;;) {  // 0x40146518
                packetCursor =
                    walkPackedBlockHeaders(reinterpret_cast<uint8_t*>(&resultCount), packetCursor,  // 0x40146520
                                           entryData, reinterpret_cast<uint8_t*>(control));

                for (int32_t idx = 0; idx < resultCount; ++idx) {  // 0x40146570
                    const uint8_t* const entry =
                        reinterpret_cast<const uint8_t*>(static_cast<uintptr_t>(control[1])) + idx * 16;
                    const int32_t count = *reinterpret_cast<const int32_t*>(entry + 0x0c);
                    const uint8_t* const tsrc =
                        reinterpret_cast<const uint8_t*>(static_cast<uintptr_t>(control[2])) + idx * 12;

                    alignas(16) float entryPos[4] = {// sp+48
                                                     *reinterpret_cast<const float*>(entry + 0),
                                                     *reinterpret_cast<const float*>(entry + 4),
                                                     *reinterpret_cast<const float*>(entry + 8), 0.0f};
                    alignas(16) float targetVec[4] = {// sp+80
                                                      *reinterpret_cast<const float*>(tsrc + 0),
                                                      *reinterpret_cast<const float*>(tsrc + 4),
                                                      *reinterpret_cast<const float*>(tsrc + 8), 1.0f};

                    vec4f vf24 = load(entryPos);  // 0x401465ec
                    const vec4i vf25 = vftoi0(vf24);
                    vf24 = vsub(vf24, vitof0(vf25));
                    alignas(16) int32_t intPart[4];
                    store_i(intPart, vf25);  // sp+16
                    alignas(16) float fracPart[4];
                    store(fracPart, vf24);            // sp+32
                    vf24 = {0.0f, 0.0f, 0.0f, 0.0f};  // 0x40146604

                    if (count > 0) {                     // 0x4014660c
                        const uint8_t* const matTable =  // 0x40146624
                            ::kernel::ps2mem::ps2ptr<const uint8_t>(
                                static_cast<std::uint32_t>(obj->layout.nodeMatrices8.addr));
                        const vec4f target = load(targetVec);
                        for (int32_t comp = 0; comp < count; ++comp) {  // 0x40146638
                            const uint8_t* const mat = matTable + intPart[comp] * 64;
                            vec4f v =
                                mat4_mul_vec4(load(mat), load(mat + 0x10), load(mat + 0x20), load(mat + 0x30), target);
                            const float frac = fracPart[comp];
                            v = vmulbc_x(v, {frac, frac, frac, frac});  // 0x4014667c
                            vf24 = vadd(vf24, v);                       // 0x40146680
                        }
                    }

                    const vec4f delta = vsub(vf24, load(refPos));           // 0x40146698
                    const float distance = vu0::vsqrt(dot3(delta, delta));  // 0x4014669c-b0
                    if (!(distance < threshold))
                        continue;  // 0x401466bc/c0

                    const uint8_t* const packedSrc =  // 0x401466cc/d4/dc
                        reinterpret_cast<const uint8_t*>(static_cast<uintptr_t>(control[0])) + idx * 4;
                    const uint32_t packed = *reinterpret_cast<const uint32_t*>(packedSrc);
                    BloodParticle* const slot =
                        reinterpret_cast<BloodParticle*>(outBuf + (*gRing * 3) * 16);  // 0x401466d8-f0

                    // pextlb/pextlh against `zero` widen the four BYTES of `packed` to four
                    // words, so vitof0 stores four small floats — not one packed index.
                    const vec4i widened = {
                        // 0x401466f4/f8
                        static_cast<int32_t>(packed & 0xffu), static_cast<int32_t>((packed >> 8) & 0xffu),
                        static_cast<int32_t>((packed >> 16) & 0xffu), static_cast<int32_t>((packed >> 24) & 0xffu)};
                    store(slot->color, vitof0(widened));  // 0x40146704

                    const float scale = emitScale * (::vu0::ps2_div(1.0f, *gScalarB));  // 0x40146718/1c
                    const vec4f a = vmulbc_xyz_x(load(gVec), {scale, scale, scale, scale});
                    const vec4f b = vmulbc_xyz_x(load(slot->color), {scale, scale, scale, scale});
                    vec4f diff = {a.x - b.x, a.y - b.y, a.z - b.z, 0.0f};  // 0x40146740
                    // vsub.xyz leaves the .w lane holding the top word of the qmtc2 at
                    // 0x40146738, which the pextlh at 0x401466f8 had filled with byte 3 of
                    // `packed`.  The sqc2 stores all sixteen bytes, so it reaches memory.
                    std::memcpy(&diff.w, &widened.w, 4);
                    store(slot->colorDelta, diff);  // 0x40146744

                    slot->texturePtr =
                        static_cast<uint32_t>(reinterpret_cast<uintptr_t>(packedSrc)) - resultBase;  // 0x4014674c/50
                    slot->lifetime = static_cast<int32_t>(*gScalarB);                                // 0x4014676c/70

                    const int32_t next = *gRing + 1;  // 0x40146784
                    *gRing = next;                    // 0x40146790
                    if (!(next < *gRingMax))
                        *gRing = 0;  // 0x40146788-94
                }

                if ((*(packetCursor + 3) & ::kernel::gsp1::VIF_UNPACK) == ::kernel::gsp1::VIF_UNPACK)
                    continue;       // 0x401467ac-b8
                packetCursor += 4;  // 0x401467c4
                bool resume = false;
                while (packetCursor < dataEnd) {  // 0x401467c8/cc
                    if ((*(packetCursor + 3) & ::kernel::gsp1::VIF_UNPACK) == ::kernel::gsp1::VIF_UNPACK) {
                        resume = true;
                        break;
                    }  // 0x401467d4-e4
                    packetCursor += 4;
                }
                if (resume)
                    continue;  // 0x401467ec
                break;
            }
        }

        subGeomCursor += 32;                                          // 0x401464c8 / 0x401467d0
        entryLen = *reinterpret_cast<const int32_t*>(subGeomCursor);  // 0x401467f8
        if (entryLen == 0)
            break;  // 0x401467fc
    }
}
}  // namespace gamecore
