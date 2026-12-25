#pragma once

#include "../../../kernel/math/ios_math_constants.h"
#include "scr_condition_decls.h"
#include "../../../kernel/memory/ps2_memory.h"  // kernel::ps2mem::ps2ptr — sub-64KB routes to the low-RAM shadow
#include "../../../manager/geometry/layout_class_struct.h"
#include "../../path/user_path_work_struct.h"

namespace gamecore {
// Exact port of SCRConditionOverLengthXZPlayerFromGp (RETAIL GAMECORE 0x40220080)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401FDB20 -- script control work offsets
// UPGRADED: mods -- SCRConditionOverLengthXZPlayerFromGp is hookable
inline uint64_t SCRConditionOverLengthXZPlayerFromGp(float minDist, void* charaObj) {
    AOM_MOD_HOOK(SCRConditionOverLengthXZPlayerFromGp, minDist, charaObj);
    uintptr_t ctrlWork = reinterpret_cast<uintptr_t>(getSCRDataCtrlWork(charaObj));
    ::gamecore::UserPathWorkEx* const pathWork = reinterpret_cast<::gamecore::UserPathWorkEx*>(ctrlWork);
    uint32_t pointIdx = static_cast<uint32_t>(pathWork->gpIdx);
    uint32_t areaIdx = static_cast<uint32_t>(pathWork->gpAreaType);

    void* goalData = getGoalPointDataByAreaIdx(reinterpret_cast<void*>(ctrlWork), pointIdx, areaIdx);
    if (goalData == nullptr) {
        return 0;
    }

    ::manager::LayoutClass* layout = ::manager::GetLayoutClass(static_cast<uint8_t*>(charaObj));

    using namespace vu0;
    const vec4f vf5 = load(::kernel::ps2mem::ps2ptr<uint8_t>(layout->posPtr.addr));
    const vec4f vf6 = load(goalData);
    vec4f vf7 = vsub(vf5, vf6);
    vf7 = vmul(vf7, vf7);
    vf7.x = vaddbc_z(vf7, vf7).x;
    const float distance = vsqrt(vf7.x);

    return (minDist <= distance) ? 1 : 0;
}

// Exact port of SCRConditionLessLengthXZPlayerFromGp (RETAIL GAMECORE 0x40220118)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401FDBB8 -- script control work offsets
// UPGRADED: mods -- SCRConditionLessLengthXZPlayerFromGp is hookable
inline uint64_t SCRConditionLessLengthXZPlayerFromGp(float maxDist, void* charaObj) {
    AOM_MOD_HOOK(SCRConditionLessLengthXZPlayerFromGp, maxDist, charaObj);
    uintptr_t ctrlWork = reinterpret_cast<uintptr_t>(getSCRDataCtrlWork(charaObj));
    ::gamecore::UserPathWorkEx* const pathWork = reinterpret_cast<::gamecore::UserPathWorkEx*>(ctrlWork);
    uint32_t areaIdx = static_cast<uint32_t>(pathWork->gpAreaType);
    uint32_t pointIdx = static_cast<uint32_t>(pathWork->gpIdx);

    void* goalData = getGoalPointDataByAreaIdx(reinterpret_cast<void*>(ctrlWork), pointIdx, areaIdx);
    if (goalData == nullptr) {
        return 0;
    }

    ::manager::LayoutClass* layout = ::manager::GetLayoutClass(static_cast<uint8_t*>(charaObj));

    using namespace vu0;
    const vec4f vf5 = load(::kernel::ps2mem::ps2ptr<uint8_t>(layout->posPtr.addr));
    const vec4f vf6 = load(goalData);
    vec4f vf7 = vsub(vf5, vf6);
    vf7 = vmul(vf7, vf7);
    vf7.x = vaddbc_z(vf7, vf7).x;
    const float distance = vsqrt(vf7.x);

    return (distance <= maxDist) ? 1 : 0;
}

}  // namespace gamecore
