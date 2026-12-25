#pragma once

#include <cstdint>
#include <cstring>
#include "../../kernel/sound/snd_sep_player_struct.h"
#include "se_node_struct.h"

// ---------------------------------------------------------------------------
// Emitted-target decls — copied VERBATIM from their proven homes (cited).
// ---------------------------------------------------------------------------
namespace manager {
void GetGeometryPointerPosition(float* out, ::manager::GeometryPointer* geo);
void sound3DCalc(std::uint8_t* seSlot, float* emitterPos, float* camPos, float* camMatrix);
}  // namespace manager

namespace manager {
inline int* getFogUnderWater();  // MANAGER 0x4020DD98
}
namespace gamecore {
inline void* testGetCamPos(void* outQuad,
                           std::uint8_t* matDst);  // GAMECORE 0x4010A500
}

namespace manager {

namespace se_callbacks {

// Exact port of se3DTickOneShot (RETAIL MANAGER 0x402DFBD8), unnamed FUN_402dfbd8
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402D1C48 -- the same 66 instructions at the retail address
// UPGRADED: mods -- se3DTickOneShot is hookable
// Node flag bits 14-15 == 0. Returns 3: the tick clears rec+0x38 and keeps playing.
std::int32_t se3DTickOneShot(std::uint8_t* slot) {
    AOM_MOD_HOOK(se3DTickOneShot, slot);
    ::kernel::SndSepPlayer* const rec = reinterpret_cast<::kernel::SndSepPlayer*>(slot);
    alignas(16) float camPos[4];                                         // sp+0..15
    alignas(16) std::uint8_t camMtx[64];                                 // sp+16..79
    const std::int32_t geo = static_cast<std::int32_t>(rec->tickParam);  // lw s2,72(s0)
    const std::int32_t node = rec->node;                                 // lw s3,68(s0) (jal delay)
    ::gamecore::testGetCamPos(camPos, camMtx);
    // jal testGetCamPos (reloc @0x402d1c7c)
    float* emitPos = rec->emitterPos;                                   // s1=s0+80 (delay, always)
    const std::uint64_t controlBits = rec->control;                     // ld v0,8(s0)
    if ((controlBits & ::kernel::kSndSepControlFollowGeometry) != 0) {  // dsrl32 5 / andi 1 / beq
        ::manager::GetGeometryPointerPosition(emitPos,
                                              ::kernel::ps2mem::ps2ptr<::manager::GeometryPointer>(
                                                  static_cast<std::uint32_t>(geo)));  // jal 0x2abc88(s0+80, s2)
    }
    const std::uint32_t nodeFlags =
        ::kernel::ps2mem::ps2ptr<const ::manager::SeNodeRec>(static_cast<std::uint32_t>(node))->flags;  // lw v0,8(s3)
    if (((nodeFlags >> 28) & 1u) == 0) {          // srl 28 / andi 1 / bne
        const float baseVol = rec->baseVolScale;  // lwc1 f20,24(s0) (jal delay)
        float vol;
        if (*getFogUnderWater() == 0) {  // jal 0x20dd98; lw v1,0(v0); beql
            vol = baseVol;               // mov.s f0,f20 (beql delay)
        } else {
            float muffle;                                   // lui 0x3f19 / ori 0x9999 / mtc1
            const std::uint32_t kMuffleBits = 0x3f199999u;  // one ULP BELOW 0.6f
            std::memcpy(&muffle, &kMuffleBits, 4);
            vol = ::vu0::ps2_fmul(baseVol, muffle);  // mul.s f0,f20,f0
        }
        rec->volScale = vol;  // swc1 f0,28(s0)
    } else {
        if (*getFogUnderWater() != 0) {         // jal 0x20dd98; lw v1,0(v0); bnel
            rec->volScale = rec->baseVolScale;  // lwc1 f0,24 (bnel delay) / swc1
        } else {
            rec->volScale = 0.0f;  // sw zero,28(s0)
        }
    }
    ::manager::sound3DCalc(slot, emitPos, camPos, reinterpret_cast<float*>(camMtx));
    // jal 0x2d0cd0(s0, s1, sp, sp+16)
    return 3;  // addiu v0,zero,3
}

// Exact port of se3DTickTrack (PREVIEW MANAGER 0x402D1D50), unnamed FUN_402d1d50
// Name invented: not in the binary
// UPGRADED: mods -- se3DTickTrack is hookable
// Node flag bits 14-15 == 2 or 3. The 0x402D1C48 body, returning 0.
std::int32_t se3DTickTrack(std::uint8_t* slot) {
    AOM_MOD_HOOK(se3DTickTrack, slot);
    ::kernel::SndSepPlayer* const rec = reinterpret_cast<::kernel::SndSepPlayer*>(slot);
    alignas(16) float camPos[4];                                         // sp+0..15
    alignas(16) std::uint8_t camMtx[64];                                 // sp+16..79
    const std::int32_t geo = static_cast<std::int32_t>(rec->tickParam);  // lw s2,72(s0)
    const std::int32_t node = rec->node;                                 // lw s3,68(s0) (jal delay)
    ::gamecore::testGetCamPos(camPos, camMtx);
    // jal testGetCamPos (reloc @0x402d1d7c)
    float* emitPos = rec->emitterPos;                                   // s1=s0+80 (delay, always)
    const std::uint64_t controlBits = rec->control;                     // ld v0,8(s0)
    if ((controlBits & ::kernel::kSndSepControlFollowGeometry) != 0) {  // dsrl32 5 / andi 1 / beq
        ::manager::GetGeometryPointerPosition(emitPos,
                                              ::kernel::ps2mem::ps2ptr<::manager::GeometryPointer>(
                                                  static_cast<std::uint32_t>(geo)));  // jal 0x2abc88(s0+80, s2)
    }
    const std::uint32_t nodeFlags =
        ::kernel::ps2mem::ps2ptr<const ::manager::SeNodeRec>(static_cast<std::uint32_t>(node))->flags;  // lw v0,8(s3)
    if (((nodeFlags >> 28) & 1u) == 0) {          // srl 28 / andi 1 / bne
        const float baseVol = rec->baseVolScale;  // lwc1 f20,24(s0) (jal delay)
        float vol;
        if (*getFogUnderWater() == 0) {  // jal 0x20dd98; lw v1,0(v0); beql
            vol = baseVol;               // mov.s f0,f20 (beql delay)
        } else {
            float muffle;                                   // lui 0x3f19 / ori 0x9999 / mtc1
            const std::uint32_t kMuffleBits = 0x3f199999u;  // one ULP BELOW 0.6f
            std::memcpy(&muffle, &kMuffleBits, 4);
            vol = ::vu0::ps2_fmul(baseVol, muffle);  // mul.s f0,f20,f0
        }
        rec->volScale = vol;  // swc1 f0,28(s0)
    } else {
        if (*getFogUnderWater() != 0) {         // jal 0x20dd98; lw v1,0(v0); bnel
            rec->volScale = rec->baseVolScale;  // lwc1 f0,24 (bnel delay) / swc1
        } else {
            rec->volScale = 0.0f;  // sw zero,28(s0)
        }
    }
    ::manager::sound3DCalc(slot, emitPos, camPos, reinterpret_cast<float*>(camMtx));
    // jal 0x2d0cd0(s0, s1, sp, sp+16)
    return 0;  // daddu v0,zero,zero
}

// Exact port of se3DTickTrackOnce (PREVIEW MANAGER 0x402D1E50), unnamed FUN_402d1e50
// Name invented: not in the binary
// UPGRADED: mods -- se3DTickTrackOnce is hookable
// Node flag bits 14-15 == 1. The 0x402D1C48 body; then clears flags bit 37, so later ticks
// skip the emitter-position refresh, and returns 0.
std::int32_t se3DTickTrackOnce(std::uint8_t* slot) {
    AOM_MOD_HOOK(se3DTickTrackOnce, slot);
    ::kernel::SndSepPlayer* const rec = reinterpret_cast<::kernel::SndSepPlayer*>(slot);
    alignas(16) float camPos[4];                                         // sp+0..15
    alignas(16) std::uint8_t camMtx[64];                                 // sp+16..79
    const std::int32_t geo = static_cast<std::int32_t>(rec->tickParam);  // lw s2,72(s0)
    const std::int32_t node = rec->node;                                 // lw s3,68(s0) (jal delay)
    ::gamecore::testGetCamPos(camPos, camMtx);
    // jal testGetCamPos (reloc @0x402d1e7c)
    float* emitPos = rec->emitterPos;                                   // s1=s0+80 (delay, always)
    const std::uint64_t controlBits = rec->control;                     // ld v0,8(s0)
    if ((controlBits & ::kernel::kSndSepControlFollowGeometry) != 0) {  // dsrl32 5 / andi 1 / beq
        ::manager::GetGeometryPointerPosition(emitPos,
                                              ::kernel::ps2mem::ps2ptr<::manager::GeometryPointer>(
                                                  static_cast<std::uint32_t>(geo)));  // jal 0x2abc88(s0+80, s2)
    }
    const std::uint32_t nodeFlags =
        ::kernel::ps2mem::ps2ptr<const ::manager::SeNodeRec>(static_cast<std::uint32_t>(node))->flags;  // lw v0,8(s3)
    if (((nodeFlags >> 28) & 1u) == 0) {          // srl 28 / andi 1 / bne
        const float baseVol = rec->baseVolScale;  // lwc1 f20,24(s0) (jal delay)
        float vol;
        if (*getFogUnderWater() == 0) {  // jal 0x20dd98; lw v1,0(v0); beql
            vol = baseVol;               // mov.s f0,f20 (beql delay)
        } else {
            float muffle;                                   // lui 0x3f19 / ori 0x9999 / mtc1
            const std::uint32_t kMuffleBits = 0x3f199999u;  // one ULP BELOW 0.6f
            std::memcpy(&muffle, &kMuffleBits, 4);
            vol = ::vu0::ps2_fmul(baseVol, muffle);  // mul.s f0,f20,f0
        }
        rec->volScale = vol;  // swc1 f0,28(s0)
    } else {
        if (*getFogUnderWater() != 0) {         // jal 0x20dd98; lw v1,0(v0); bnel
            rec->volScale = rec->baseVolScale;  // lwc1 f0,24 (bnel delay) / swc1
        } else {
            rec->volScale = 0.0f;  // sw zero,28(s0)
        }
    }
    ::manager::sound3DCalc(slot, emitPos, camPos, reinterpret_cast<float*>(camMtx));
    // jal 0x2d0cd0(s0, s1, sp, sp+16)
    rec->control &= ~::kernel::kSndSepControlFollowGeometry;  // ld/and(-33 mask)/sd — clear bit37
    return 0;                                                 // daddu v0,zero,zero
}

}  // namespace se_callbacks
}  // namespace manager
