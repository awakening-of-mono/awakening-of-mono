#pragma once

#include <cstdint>
#include <cstring>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../manager/character/character_class_struct.h"
#include "../../manager/geometry/layout_class_struct.h"

namespace gamecore {

// =====================================================================================
extern "C" std::int32_t (*aomcc_clip_ccdRecFn(std::uint32_t ps2CodeWord))(void*, void*);  // link_bridges.h

// Exact port of SCRConditionAtkChackThreeRaySector (RETAIL GAMECORE 0x40220D98)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401FE440 -- character class offsets
// UPGRADED: mods -- SCRConditionAtkChackThreeRaySector is hookable
inline std::int32_t SCRConditionAtkChackThreeRaySector(void* obj, float distX, float distY, float threshold) {
    AOM_MOD_HOOK(SCRConditionAtkChackThreeRaySector, obj, distX, distY, threshold);
    using namespace vu0;

    if (threshold <= 0.0f) {         // 401fe450/474 c.ole.s / bc1f
        threshold = 0x1.999998p-4f;  // 401fe47c-484 (0x3dcccccc)
    }
    float scaledY = distY * threshold;  // 401fe488 mul.s f13,f13,f14 -> s6
    float scaledX = distX * threshold;  // 401fe48c mul.s f12,f12,f14 -> s2

    ::manager::LayoutClass* layoutObj = ::manager::GetLayoutClass(static_cast<uint8_t*>(obj));  // 401fe498
    void* posContainer =
        ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(layoutObj->posPtr.addr));  // 401fe4a0
    vec4f basePos = load(posContainer);                                                      // 401fe4a8 lq v0,0(v1)

    ::manager::CharacterClass* charObj = ::manager::GetCharacterClass(reinterpret_cast<uint8_t*>(obj));  // 401fe4ac/4bc
    vec4f quat = load(charObj->rootQuaternion);

    // dir1 = quaternion column 2 (Z-axis rotated by quat).
    vec4f dir1;
    {
        vec4f sq = vmul(quat, quat);
        vec4f r1 = vmr32(quat);
        vec4f p1 = vmul(r1, quat);
        vec4f r2 = vmr32(r1);
        vec4f p2 = vmul(r2, quat);

        dir1 = VF00;
        dir1.z = VF00.z - sq.x;    // vsubbc.z.x vf6,vf0,vf5
        dir1.z = dir1.z - sq.y;    // vsubbc.z.y vf6,vf6,vf5
        dir1.y = p1.y + p1.w;      // vaddbc.y.w vf6,vf7,vf7
        dir1.x = p2.x - p2.y;      // vsubbc.x.y vf6,vf8,vf8
        dir1.w = VF00.w - VF00.w;  // vsub.w vf6,vf0,vf0
        dir1.x *= 2.0f;
        dir1.y *= 2.0f;
        dir1.z *= 2.0f;            // vmulbc.xyz.w vf6,vf6,vf5 (vf5.w==2)
        dir1.z = dir1.z + VF00.w;  // vaddbc.z.w vf6,vf6,vf0
    }

    // dir2 = quaternion column 0 (X-axis rotated by quat), same quat reloaded via the GPR
    // path (sp+16 in the binary -- an exact-value re-fetch, not a different vector).
    vec4f dir2;
    {
        vec4f sq = vmul(quat, quat);
        vec4f r1 = vmr32(quat);
        vec4f p1 = vmul(r1, quat);
        vec4f r2 = vmr32(r1);
        vec4f p2 = vmul(r2, quat);

        dir2 = VF00;
        dir2.x = p1.x - p1.z;      // vsubbc.x.z vf6,vf7,vf7
        dir2.y = VF00.y + dir2.x;  // vaddbc.y.x vf6,vf0,vf6
        dir2.x = VF00.x - sq.y;    // vsubbc.x.y vf6,vf0,vf5
        dir2.x = dir2.x - sq.z;    // vsubbc.x.z vf6,vf6,vf5
        dir2.z = p2.z + p2.w;      // vaddbc.z.w vf6,vf8,vf8
        dir2.w = VF00.w - VF00.w;  // vsub.w vf6,vf0,vf0 (x2 in the binary)
        dir2.x *= 2.0f;
        dir2.y *= 2.0f;
        dir2.z *= 2.0f;            // vmulbc.xyz.w
        dir2.x = dir2.x + VF00.w;  // vaddbc.x.w vf6,vf6,vf0
    }

    // Three-probe sweep. Ray START is always the fixed basePos; only the END position
    // varies (see banner -- this DIFFERS from the sibling, which varies both ends).
    for (int32_t rayIdx = 0; rayIdx < 3; ++rayIdx) {  // 401fe554/658-65c
        vec4f currentPos;
        currentPos.w = basePos.w;  // every vadd/vsub below is .xyz on a copy of sp+0x70
        if (rayIdx == 0) {
            // 401fe570-58c: currentPos = basePos + scaledX * dir1
            vec4f scaled = vmulbc_x(dir1, vec4f{scaledX, 0.0f, 0.0f, 0.0f});  // vmulbc.xyz.x
            currentPos.x = basePos.x + scaled.x;
            currentPos.y = basePos.y + scaled.y;
            currentPos.z = basePos.z + scaled.z;
        } else {
            vec4f scaled2 = vmulbc_x(dir2, vec4f{scaledY, 0.0f, 0.0f, 0.0f});  // vmulbc.xyz.x
            if (rayIdx == 1) {
                // 401fe5a0-5bc: currentPos = basePos + scaledY * dir2
                currentPos.x = basePos.x + scaled2.x;
                currentPos.y = basePos.y + scaled2.y;
                currentPos.z = basePos.z + scaled2.z;
            } else {
                // 401fe5c8-5ec: currentPos = basePos - scaledY * dir2
                currentPos.x = basePos.x - scaled2.x;
                currentPos.y = basePos.y - scaled2.y;
                currentPos.z = basePos.z - scaled2.z;
            }
            // 401fe5f0-60c: shared tail (cases 1 and 2 only): currentPos += scaledX * dir1
            vec4f scaled1 = vmulbc_x(dir1, vec4f{scaledX, 0.0f, 0.0f, 0.0f});
            currentPos.x += scaled1.x;
            currentPos.y += scaled1.y;
            currentPos.z += scaled1.z;
        }

        alignas(16) uint8_t resultBuffer[0x50];  // sp+32 scratch (a0)
        const int64_t hit = ::manager::ClipCollisionDirectCallBack(
            reinterpret_cast<int32_t*>(resultBuffer), reinterpret_cast<float*>(&basePos),
            reinterpret_cast<float*>(&currentPos),
            static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->bossColiGroup)),  // a3
            nullptr, nullptr, nullptr,                                                           // t0/t1/t2 = 0
            aomcc_clip_ccdRecFn(::kernel::name_registry::handleOf(
                ::kernel::name_registry::fn::gamecore::AtkThreeRayJudgeFuncCallBack)),  // t3
            nullptr);                                                                   // 0(sp) = 0
        if (hit != 0) {
            return 0;  // 401fe644-650
        }
    }
    return 1;  // 401fe660
}

}  // namespace gamecore
