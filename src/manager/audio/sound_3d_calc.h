#pragma once

#include <cstdint>
#include "../../kernel/sound/snd_sep_player_struct.h"
#include "se_node_struct.h"
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32
#include <cstring>
#include <cmath>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/memory/ps2_memory.h"
#include "se_param_struct.h"

void iosInverseMatrix(std::uint8_t* dst, const std::uint8_t* src);  // link_bridges.h
inline void aom_coopSoundListener(std::uint8_t* seSlot, const float* emitterPos, float* camPos,
                                  float* camMatrix);  // link/bridges/coop_audio.h

// ===========================================================================
// [6] manager::sound3DCalc (0x402D0CD0) and its leaf ring.
// ===========================================================================

namespace {}  // anonymous namespace

namespace manager {
inline uint8_t* getEditWorkInitData(uint8_t* base);

// Exact port of sound3DCalc (PREVIEW MANAGER 0x402D0CD0)
// UPGRADED: coop -- while split, the voice is heard from the camera nearer to it (P1's or P2's)
// UPGRADED: mods -- sound3DCalc is hookable
void sound3DCalc(std::uint8_t* seSlot, float* emitterPos, float* camPos, float* camMatrix) {
    AOM_MOD_HOOK(sound3DCalc, seSlot, emitterPos, camPos, camMatrix);
    // 0x40120cd4/0x40120d08: a1 = EditWorkDefaultFile_seParam (import value)
    const std::uint32_t seParamFile =
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("EditWorkDefaultFile_seParam"));
    const std::uint32_t node =
        static_cast<std::uint32_t>(reinterpret_cast<const ::kernel::SndSepPlayer*>(seSlot)->node);
    // 0x40120d10: a0 = *(a1+8)   (sub-64KB shadow when unwired)
    const std::uint32_t initArg = ::kernel::ps2mem::ps2ptr<::manager::EditWorkDefaultFile>(seParamFile)->editWork;
    // 0x40120d18 (jal delay, ALWAYS): s0 = *(node+8)
    std::uint32_t s0 = ::kernel::ps2mem::ps2ptr<::manager::SeNodeRec>(node)->flags;
    // jal 0x002e2388 getEditWorkInitData(a0)
    const std::uint32_t editBase = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(
        ::manager::getEditWorkInitData(reinterpret_cast<std::uint8_t*>(static_cast<std::uintptr_t>(initArg)))));
    // 0x40120d1c/20: idx = (s0 >> 18) & 0x3ff; 0x40120d24..34: s3 = v0 + idx*12
    s0 = (s0 >> 18) & 0x3ffu;
    const std::uint32_t params = editBase + s0 * 12u;  // addu s3,v0,v1 (delay)
    if (camPos == nullptr)
        return;
    ::aom_coopSoundListener(seSlot, emitterPos, camPos, camMatrix);

    // 0x40120d38..5c: delta quad (vsub.xyz — w lane keeps emitter.w); distSq
    const float delta[4] = {emitterPos[0] - camPos[0], emitterPos[1] - camPos[1], emitterPos[2] - camPos[2],
                            emitterPos[3]};
    const float distSq = delta[0] * delta[0] + delta[1] * delta[1] + delta[2] * delta[2];  // f20
    // 0x40120d60..68: jal 0xca08 iosInverseMatrix(camMtx, camMtx) — in place
    ::iosInverseMatrix(reinterpret_cast<std::uint8_t*>(camMatrix), reinterpret_cast<const std::uint8_t*>(camMatrix));
    // 0x40120d6c..7c: jal 0xc940 iosApplyRotMatrix(sp+16, camMtx, sp)
    float localDir[4];
    ::kernel::iosApplyRotMatrix(*reinterpret_cast<::kernel::Mat4*>(localDir),
                                *reinterpret_cast<const ::kernel::Mat4*>(camMatrix),
                                *reinterpret_cast<const ::kernel::Mat4*>(delta));
    // 0x40120d80..88: jal 0x117a0 iosGetStabXZVector(s0, s0) — in place
    ::kernel::iosGetStabXZVector(localDir, localDir);

    // 0x40120d8c..9c: p0/p1/p2 + squares
    const ::manager::Se3DParam* const param = ::kernel::ps2mem::ps2ptr<::manager::Se3DParam>(params);
    const float p0 = param->innerRange;  // lwc1 f5,0(s3)
    const float p1 = param->midRange;    // lwc1 f1,4(s3)
    const float p2 = param->outerRange;  // lwc1 f0,8(s3)
    const float p0sq = p0 * p0;          // f2
    const float p1sq = p1 * p1;          // f3
    const float p2sq = p2 * p2;          // f4 (delay, ALWAYS)
    // 0x40120da0..ac: fmin = min(p0sq, p1sq)
    float fmin = p0sq;
    if (!(p0sq < p1sq))
        fmin = p1sq;   // mov.s f2,f3
    float vol = 1.0f;  // mtc1 0x3f800000,f12
    // 0x40120db0/bc: distSq < fmin -> keep vol = 1.0
    if (!(distSq < fmin)) {
        if (distSq < p1sq || p2sq == 0.0f) {
            // 0x40120de8..0x40120e00: vol = 1/(distSq/p1sq + 1)
            vol = ::vu0::ps2_div(1.0f, (::vu0::ps2_div(distSq, p1sq) + 1.0f));
        } else {
            // 0x40120e18 (delay of bc1f 0x40120e14, ALWAYS): f12 = 0
            vol = 0.0f;
            if (distSq < p2sq && !(p2sq <= p1sq)) {
                // 0x40120e28..5c: vol = 1/((distSq-p1sq)/(p2sq-p1sq)+1) - 0.5
                vol = ::vu0::ps2_div(1.0f, (::vu0::ps2_div((distSq - p1sq), (p2sq - p1sq)) + 1.0f)) - 0.5f;
            }
        }
    }
    // 0x40120e6c (delay of bc1f 0x40120e68, ALWAYS): pan = localDir[0]
    const float pan = localDir[0];  // lwc1 f20,16(sp)
    if (p0 < 0.0f)
        vol = 1.0f - vol;  // sub.s f12,f0,f12
    // 0x40120e7c/80: jal 0x1d0c0 sndSepSetVol(slot, vol)
    ::kernel::sndSepSetVol(seSlot, vol);
    // 0x40120e84..8c: jal 0x1d100 sndSepSetPan(slot, pan) [delay mov.s f12,f20]
    ::kernel::sndSepSetPan(seSlot, pan);
}

}  // namespace manager

namespace manager {
inline int32_t CheckCubeVolume(const kernel::Mat4& matrix, const vu0::vec4f& point, const float* aabb_min_max);
inline int CheckEllipticalCylinderVolumeShape(const float* mtx, const float* point, const float* ellipsoid,
                                              const float* cylinder);
inline int CheckEllipticalSphereVolumeShape(const float* mtx, const float* point, const float* ellipsoid,
                                            const float* sphere);  // 0x402B05E8
inline int32_t CheckPositionInsideOfJudgeVolumeInfo(uint8_t* volumeInfo,
                                                    const float* position);  // 0x4026B8A8
inline void SetJudgeVolumeInfo(int32_t* volumeInfo, int32_t type, const uint32_t* posQ, const uint32_t* dirQ,
                               const uint32_t* dimQ, const uint32_t* q20, const uint32_t* q30, float shapeParam0,
                               float shapeParam1,
                               float shapeParam2);  // 0x4026CB40
}  // namespace manager
namespace kernel {
inline float iosGetCosf(float rad);
}  // namespace kernel
