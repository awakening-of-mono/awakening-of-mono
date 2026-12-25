#pragma once
#include <cstdint>
#include <cstring>
#include <cmath>
#include "../../link/extern_c_forward_decls.h"
#include "../../manager/character/character_class_struct.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "../script/character_work_struct.h"
// canonical_decls.h for ::gamecore::SCRGetFirstObj
// and ::kernel::iosGetATan2fExact
#include "../script/damage_threshold_angle.h"  // ::gamecore::GetSCRCharaAIWorkPtr

namespace manager {
int64_t ClipCollisionDirect(int32_t* out, float* pos, float* ray, int32_t params);  // 0x402A9270
}

namespace gamecore {

// Exact port of SRCFuncHorseAngleFromPlayerToHorse (RETAIL GAMECORE 0x4015B4D0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401548A0 -- character work offsets
// UPGRADED: mods -- SRCFuncHorseAngleFromPlayerToHorse is hookable
inline void SRCFuncHorseAngleFromPlayerToHorse(std::int32_t selfObj) {
    AOM_MOD_HOOK(SRCFuncHorseAngleFromPlayerToHorse, selfObj);
    HorseWork* const horse = static_cast<HorseWork*>(
        GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(selfObj))));

    // gcGlobalVar+0x268, the PLAYER object group.
    void* const horseObj = reinterpret_cast<void*>(static_cast<std::uintptr_t>(
        SCRGetFirstObj(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->playerGroup)))));
    if (horseObj == nullptr) {
        const std::uint32_t kNegOne = 0xbf800000u;  // -1.0f
        std::memcpy(&horse->angleFromPlayerToHorse, &kNegOne, 4);
        return;
    }

    ::manager::LayoutClass* const obj = ::manager::GetLayoutClass(reinterpret_cast<std::uint8_t*>(horseObj));
    const float* const posPtr = ::kernel::ps2mem::ps2ptr<const float>(  // 401548dc lw a1,308(v0)
        obj->posPtr.addr);
    const float* const quatPtr = ::kernel::ps2mem::ps2ptr<const float>(  // 401548e0 lw v1,316(v0)
        obj->quatPtr.addr);

    const float x = quatPtr[0], y = quatPtr[1], z = quatPtr[2], w = quatPtr[3];
    const float xx = x * x, yy = y * y, zz = z * z;
    const float xy = x * y, xz = x * z, yz = y * z;
    const float wx = w * x, wy = w * y, wz = w * z;

    const float row0[4] = {1.0f - 2.0f * (yy + zz), 2.0f * (xy + wz), 2.0f * (xz - wy), 0.0f};
    const float row1[4] = {2.0f * (xy - wz), 1.0f - 2.0f * (xx + zz), 2.0f * (yz + wx), 0.0f};
    const float row2[4] = {2.0f * (xz + wy), 2.0f * (yz - wx), 1.0f - 2.0f * (xx + yy), 0.0f};
    const float horsePos[3] = {posPtr[0], posPtr[1], posPtr[2]};

    const float negPos[3] = {-horsePos[0], -horsePos[1], -horsePos[2]};
    const float row3[4] = {row0[0] * negPos[0] + row1[0] * negPos[1] + row2[0] * negPos[2],
                           row0[1] * negPos[0] + row1[1] * negPos[1] + row2[1] * negPos[2],
                           row0[2] * negPos[0] + row1[2] * negPos[1] + row2[2] * negPos[2], 1.0f};

    // 0x401549d0..0x40154a04: obj2 = GetLayoutClass(selfObj); pos2 = *(obj2+0x134), read AS A
    // FULL vec4 (no `.w` force). result = pos2.x*row0 + pos2.y*row1 + pos2.z*row2 + pos2.w*row3.
    ::manager::LayoutClass* const obj2 = ::manager::GetLayoutClass(
        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(selfObj)));  // 0x401549d0, a0 = s1
    const float* const pos2Ptr = ::kernel::ps2mem::ps2ptr<const float>(      // 401549d8 lw v1,308(v0)
        obj2->posPtr.addr);
    const float pos2[4] = {pos2Ptr[0], pos2Ptr[1], pos2Ptr[2], pos2Ptr[3]};

    float result[3];
    for (int i = 0; i < 3; ++i) {
        result[i] = pos2[0] * row0[i] + pos2[1] * row1[i] + pos2[2] * row2[i] + pos2[3] * row3[i];
    }
    // 0x40154a08: result.w forced to 0 (dropped -- only xyz matter from here on).

    // 0x40154a10..0x40154a28: normalize result.xyz via sum-of-squares + rsqrt.
    const float lenSq = result[0] * result[0] + result[1] * result[1] + result[2] * result[2];
    const float invLen = ::vu0::vrsqrt(1.0f, lenSq);
    const float nx = result[0] * invLen;
    const float nz = result[2] * invLen;

    const float angle = ::kernel::iosGetATan2fExact(nx, nz);
    horse->angleFromPlayerToHorse = angle;
}

// Exact port of SRCFuncHorseRayHitColAttr (RETAIL GAMECORE 0x4015B718)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40154B08 -- character class and character work offsets
// UPGRADED: mods -- SRCFuncHorseRayHitColAttr is hookable
inline void SRCFuncHorseRayHitColAttr(std::int32_t objHandle, float fwdScale, float pitchScale) {
    AOM_MOD_HOOK(SRCFuncHorseRayHitColAttr, objHandle, fwdScale, pitchScale);
    HorseWork* const horse = static_cast<HorseWork*>(
        GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(objHandle))));
    ::manager::CharacterClass* const charaWork =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objHandle)));
    ::manager::LayoutClass* const obj =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objHandle)));  // a0 = s0

    // horsePos = *(*(obj+0x134)) (double indirection); quatPtr = the class quaternion.
    const float* const posPtr = ::kernel::ps2mem::ps2ptr<const float>(  // lw v1,308(v0)
        obj->posPtr.addr);
    const float horsePos[4] = {posPtr[0], posPtr[1], posPtr[2], posPtr[3]};
    const float* const quatPtr = &charaWork->rootQuaternion[0];
    // (the quaternion's upper half copied to a scratch stack slot -- never read again,
    // a genuine dead store, exactly like the All1Vector copy in renderParticleEffectsVariant.)

    const float x = quatPtr[0], y = quatPtr[1], z = quatPtr[2], w = quatPtr[3];
    const float xx = x * x, yy = y * y, zz = z * z;
    const float xy = x * y, xz = x * z, yz = y * z;
    const float wx = w * x, wy = w * y, wz = w * z;

    // col2: the horse's local Z axis ("forward") in world space.
    const float col2[3] = {2.0f * (xz - wy), 2.0f * (yz + wx), 1.0f - 2.0f * (xx + yy)};

    float rayStart[4] = {horsePos[0], horsePos[1], horsePos[2], horsePos[3]};
    if (pitchScale != 0.0f) {
        // col1: the horse's local Y axis ("up") in world space.
        const float col1[3] = {2.0f * (xy + wz), 1.0f - 2.0f * (xx + zz), 2.0f * (yz - wx)};
        for (int i = 0; i < 3; ++i) {
            rayStart[i] = horsePos[i] + col1[i] * pitchScale;
        }
    }

    float rayEnd[4];
    for (int i = 0; i < 3; ++i) {
        rayEnd[i] = rayStart[i] + col2[i] * fwdScale;
    }
    rayEnd[3] = rayStart[3];

    // worldParams = section-8 PROGBITS constant (same idiom as the sibling
    // functions in this file).
    // Low-4GB arena: resultBuf goes out as a 4-byte word.
    static thread_local const std::uintptr_t s_resultBuf =
        ::kernel::ps2mem::createPartition(sizeof(std::uint8_t) * 80, 0x10);
    std::uint8_t* const resultBuf = reinterpret_cast<std::uint8_t*>(s_resultBuf);
    const std::int64_t hit = ::manager::ClipCollisionDirect(
        reinterpret_cast<std::int32_t*>(resultBuf), rayStart, rayEnd,
        static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->horseColiGroup)));

    if (hit == 1) {
        const std::uint64_t attr = ::manager::GetGeometryPointerCharColAttr(resultBuf);
        horse->rayHitColAttr = attr;
    } else {
        horse->rayHitColAttr = 0;
    }
}

}  // namespace gamecore
