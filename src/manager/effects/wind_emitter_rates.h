#pragma once

#include <cstdint>
#include <cstring>

// ---------------------------------------------------------------------------
// callee decls — copied VERBATIM from their canonical homes (cited).
// ---------------------------------------------------------------------------
namespace manager {
// ScriptAnimationObjCheckPositionInsideOfJudgeVolumeObject (0x40288FA0).
inline int32_t ScriptAnimationObjCheckPositionInsideOfJudgeVolumeObject(int32_t* resultBuf, int32_t obj,
                                                                        const float* position);
}  // namespace manager

namespace manager {
inline float GetRateInOutCubeVolumeWithInverseMatrix(const float* invMatrix, const float* point,
                                                     const float* innerRadii, const float* outerRadii);
}  // namespace manager

// Exact port of windEmitterSphereRate (PREVIEW MANAGER 0x402C0730)
// Name invented: not in the binary
// UPGRADED: mods -- windEmitterSphereRate is hookable
extern "C" float windEmitterSphereRate(std::uint8_t* outA, std::uint8_t* outB, std::int32_t windGeo,
                                       std::int32_t zone) {
    AOM_MOD_HOOK(windEmitterSphereRate, outA, outB, windGeo, zone);
    const ::manager::WindEmitterSphere* const sphere =
        ::kernel::ps2mem::ps2ptr<::manager::WindEmitterSphere>(static_cast<std::uint32_t>(zone));
    const std::int32_t mode =
        ::kernel::ps2mem::ps2ptr<::manager::SWindEffectData>(sphere->header.windResource.addr)->velocityMode;
    float velSign = 1.0f;  // 0x40110734/38 mtc1 0x3f800000,f1
    if (mode != 0) {       // 0x40110740 beq v0,zero,0x4011077c
        // 0x40110748..54: vf5 = *(a2) - *(a3+0xb0) (vsub.xyz; w = pos.w); sqc2 ->(a1)
        const float* pos =
            reinterpret_cast<const float*>(::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(windGeo)));
        const float* ctr = sphere->header.center;
        const ::vu0::vec4f dv = ::vu0::vsub(::vu0::load(pos), ::vu0::load(ctr));
        const float d[4] = {dv.x, dv.y, dv.z, pos[3]};
        std::memcpy(outB, d, 16);
        // 0x40110758..68: vmul.xyz; vaddbc.x.y; vaddbc.x.z — dot3 in vf7.x
        const float distSq = ::vu0::dot3(dv, dv);
        std::memcpy(outA, &distSq, 4);  // 0x40110778 swc1 f0,0(a0)
        velSign = -1.0f;                // 0x40110770/74 mtc1 0xbf800000,f1
    }
    // 0x4011077c..88: c.olt.s f1,f2(=0); bc1f 0x40110824 (raw 0x45000027,
    // non-likely — the `mov.s f0,f1` delay ALWAYS runs) -> mode-0 returns 1.0f
    if (!(velSign < 0.0f))
        return velSign;

    const float fOut = sphere->outerRadiusSq;  // 0x4011078c lwc1 f0,260(a3)
    const float fIn = sphere->innerRadiusSq;   // 0x40110790 lwc1 f3,256(a3)
    float d4;                                  // 0x4011079c lwc1 f4,0(a0) —
    std::memcpy(&d4, outA, 4);                 //   distSq read BACK from outA
    if (fIn <= fOut) {                         // 0x40110794 c.ole.s f3,f0; bc1f
        if (fOut <= d4)
            return 0.0f;
        if (d4 <= fIn)
            return 1.0f;
        // 0x401107b8..d0: f1=f0-f3; f0=f0-f4; div.s f1,f0,f1; return f1
        return ::vu0::ps2_div((fOut - d4), (fOut - fIn));
    }
    // inverted ordering (fIn > fOut), 0x401107e8..:
    // c.ole.s f3,f4; bc1t 0x40110820 (raw 0x4501000c, non-likely: delay
    // `mov.s f1,f2(=0)` ALWAYS) -> return 0
    if (fIn <= d4)
        return 0.0f;
    if (d4 <= fOut)
        return 0.0f;
    // 0x40110800..20: f0=f3-f0; f2=1.0; f1=f3-f4; f1=f1/f0; f1=f2-f1
    return 1.0f - ::vu0::ps2_div((fIn - d4), (fIn - fOut));
}

// Exact port of windEmitterBoxRate (PREVIEW MANAGER 0x402C0830)
// Name invented: not in the binary
// UPGRADED: mods -- windEmitterBoxRate is hookable
extern "C" float windEmitterBoxRate(std::uint8_t* outA, std::uint8_t* outB, std::int32_t windGeo, std::int32_t zone) {
    AOM_MOD_HOOK(windEmitterBoxRate, outA, outB, windGeo, zone);
    const ::manager::WindEmitterBox* const box =
        ::kernel::ps2mem::ps2ptr<::manager::WindEmitterBox>(static_cast<std::uint32_t>(zone));
    const std::int32_t mode =
        ::kernel::ps2mem::ps2ptr<::manager::SWindEffectData>(box->header.windResource.addr)->velocityMode;
    float velSign = 1.0f;  // 0x40110840/44 mtc1 0x3f800000,f2
    if (mode != 0) {       // 0x40110850 beq v0,zero,0x4011088c
        // 0x40110858..64: vf5 = *(a2) - *(t0+0xb0) (vsub.xyz; w = pos.w); sqc2 ->(a1)
        const float* pos =
            reinterpret_cast<const float*>(::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(windGeo)));
        const float* ctr = box->header.center;
        const float d[4] = {pos[0] - ctr[0], pos[1] - ctr[1], pos[2] - ctr[2], pos[3]};
        std::memcpy(outB, d, 16);
        // 0x40110868..7c: vmul.xyz; vaddbc.x.y; vaddbc.x.z — dot3
        const float distSq = d[0] * d[0] + d[1] * d[1] + d[2] * d[2];
        std::memcpy(outA, &distSq, 4);  // 0x40110880 swc1 f0,0(a0)
        velSign = -1.0f;                // 0x40110884/88 mtc1 0xbf800000,f2
    }
    // 0x4011088c..94: c.olt.s f2,f20(=0); bc1f 0x401108d8 -> mode-0 returns 1.0f
    if (!(velSign < 0.0f))
        return velSign;

    float d1;                                   // 0x4011089c lwc1 f1,0(a0) —
    std::memcpy(&d1, outA, 4);                  //   distSq read BACK from outA
    const float lim = box->outerRadiiLengthSq;  // 0x401108a0 lwc1 f0,352(t0)
    if (lim <= d1)
        return 0.0f;
    velSign = ::manager::GetRateInOutCubeVolumeWithInverseMatrix(
        box->invMatrix,
        reinterpret_cast<const float*>(::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(windGeo))),
        box->innerRadii, box->outerRadii);
    if (velSign < 0.0f)
        velSign = 0.0f;
    return velSign;  // 0x401108d8 mov.s f0,f2
}

// Exact port of windEmitterJudgeVolumeRate (PREVIEW MANAGER 0x402C08E8)
// Name invented: not in the binary
// UPGRADED: mods -- windEmitterJudgeVolumeRate is hookable
extern "C" float windEmitterJudgeVolumeRate(std::uint8_t* outA, std::uint8_t* outB, std::int32_t windGeo,
                                            std::int32_t zone) {
    AOM_MOD_HOOK(windEmitterJudgeVolumeRate, outA, outB, windGeo, zone);
    const ::manager::WindEmitterJudgeVolume* const volZone =
        ::kernel::ps2mem::ps2ptr<::manager::WindEmitterJudgeVolume>(static_cast<std::uint32_t>(zone));
    const std::int32_t vol = volZone->volumeObj;  // 0x40110910 lw a0,256(s1)
    if (vol == 0)
        return 0.0f;  // 0x40110914 beq -> 0x401109a0
    if (::kernel::ps2mem::ps2ptr<::manager::SWindEffectData>(volZone->header.windResource.addr)->velocityMode == 0)
        return 1.0f;
    // 0x40110934..3c: jal 0x00288fa0 with a0=0, a1=vol, a2 = the caller's
    // windGeo register (a2 is never overwritten before the jal — live operand);
    // 0x40110944 bne v1,s3(=1) -> 0x401109a0 return 0
    if (::manager::ScriptAnimationObjCheckPositionInsideOfJudgeVolumeObject(
            nullptr, vol, ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(windGeo))) != 1)
        return 0.0f;
    // 0x4011094c/50: re-read mode; 0x40110954 beq v0,4 / 0x4011095c beq v0,1
    // skip the scratch write-back for modes 4 and 1
    const std::int32_t mode =
        ::kernel::ps2mem::ps2ptr<::manager::SWindEffectData>(volZone->header.windResource.addr)->velocityMode;
    if (mode != 4 && mode != 1) {
        // 0x40110964..70: vf5 = *(s2) - *(s1+0xb0) (vsub.xyz; w = pos.w); sqc2 ->(s0)
        const float* pos =
            reinterpret_cast<const float*>(::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(windGeo)));
        const float* ctr = volZone->header.center;
        const float d[4] = {pos[0] - ctr[0], pos[1] - ctr[1], pos[2] - ctr[2], pos[3]};
        std::memcpy(outB, d, 16);
        // 0x40110974..88: vmul.xyz; vaddbc.x.y; vaddbc.x.z — dot3
        const float distSq = d[0] * d[0] + d[1] * d[1] + d[2] * d[2];
        std::memcpy(outA, &distSq, 4);  // 0x4011098c swc1 f0,0(s4)
    }
    return 1.0f;  // 0x40110990 mtc1 0x3f800000,f0
}
