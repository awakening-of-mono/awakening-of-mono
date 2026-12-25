#pragma once
#include "script_tasks_point_decls.h"
#include "../../../kernel/math/ios_math_constants.h"  // ::ZeroPoint
#include <cstring>
#include "../../path/user_path_work_struct.h"
#include "../../../manager/geometry/layout_class_struct.h"

namespace gamecore {

// Exact port of setAttainRangeData (RETAIL GAMECORE 0x401F8D40)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401D9DA8 -- user path work offsets
// UPGRADED: mods -- setAttainRangeData is hookable
// UNRECOVERABLE: the relative ORDER of the GPR (a0/a1) and FP (f12..f15) parameters.
// `(pathWork, f12..f15, vec)` and `(f12..f15, path, range)` compile to byte-identical PS2
// code.  CHOICE, tie-broken by CLAUDE.md rule 8 ("keep existing call sites consistent"):
// FLOATS FIRST -- seven of the eight live call sites already spell it that way.
//
// The stores are `swc1`, so the host stores through `float*`, not `uint32_t*`.
// (Before 2026-09-04 this took four `uint32_t` bit patterns and stored raw
// words.  That is observationally equal ONLY while every caller also spells the
// constant as bits -- and callers on both spellings existed in the tree, so one
// side was always passing an integer where a float was meant.)
inline void setAttainRangeData(float innerRadius, float outerRadius, float halfArcAngle, float rangeHeight,
                               intptr_t pathInfoRaw, const void* rangeData) {
    AOM_MOD_HOOK(setAttainRangeData, innerRadius, outerRadius, halfArcAngle, rangeHeight, pathInfoRaw, rangeData);
    ::gamecore::UserPathWork* const pathInfo = reinterpret_cast<::gamecore::UserPathWork*>(pathInfoRaw);
    vu0::store(&pathInfo->attainRange[0], vu0::load(rangeData));
    pathInfo->attainRange[4] = innerRadius;
    pathInfo->attainRange[5] = outerRadius;
    pathInfo->attainRange[6] = halfArcAngle;
    pathInfo->attainRange[7] = rangeHeight;
}

// Exact port of calcAttainRangeData (PREVIEW GAMECORE 0x401DE6A8):
// UPGRADED: mods -- calcAttainRangeData is hookable
//   Computes range metrics from input bounds, storing in output structure.
//   If valid range: computes center point via trig functions and measures distance
//   from origin using VU0, applies scaling based on scaleFlag parameter.
inline void calcAttainRangeData(intptr_t output, const void* input, int scaleFlag) {
    AOM_MOD_HOOK(calcAttainRangeData, output, input, scaleFlag);
    using namespace vu0;

    // Copy 32 bytes from input to output
    const uint64_t* src = reinterpret_cast<const uint64_t*>(input);
    uint64_t* dst = reinterpret_cast<uint64_t*>(output);
    dst[0] = src[0];
    dst[1] = src[1];
    dst[2] = src[2];
    dst[3] = src[3];

    float* out_f = reinterpret_cast<float*>(output);

    // Check if range is valid (out[6] < 0.7 approximately, exact constant from asm)
    constexpr uint32_t threshold_bits = 0x4016cbe3;
    const float threshold = *reinterpret_cast<const float*>(&threshold_bits);

    if (out_f[6] < threshold) {
        const float lower = out_f[4];                                                             // +0x10
        const float upper = out_f[5];                                                             // +0x14
        alignas(16) float point[4] = {0.0f, 0.0f, ps2_fmul(ps2_fadd(lower, upper), 0.5f), 1.0f};  // sp+16
        float halfRange = ps2_fmul(ps2_fsub(upper, lower), 0.5f);                                 // f21

        alignas(16) float lineDir[4];  // sp+32
        lineDir[0] = -::kernel::iosGetSinf(out_f[6]);
        lineDir[1] = 0.0f;
        lineDir[2] = ::kernel::iosGetCosf(out_f[6]);
        lineDir[3] = 1.0f;

        // 0x401de774: a1 = ZeroPoint by reloc name.
        alignas(16) float foot[4];  // sp+0
        ::kernel::iosGetLengthPointToLine(foot, ::ZeroPoint, lineDir, point);

        const vec4f d = vsub(load(foot), load(point));
        const float distance = vsqrt(dot3(d, d));  // 0x401de798 vsqrt Q,vf7w
        if (distance < halfRange)                  // bc1tl: mov.s f21,f0
            halfRange = distance;

        constexpr uint32_t const1_bits = 0x40490fda;
        float const1;
        std::memcpy(&const1, &const1_bits, 4);
        out_f[5] = halfRange;
        out_f[6] = const1;
        reinterpret_cast<uint32_t*>(output)[4] = 0;
    }

    // Apply scaling based on scaleFlag
    float scale_factor;
    if (scaleFlag != 0) {
        constexpr uint32_t scale1_bits = 0x3f333333;  // ~0.7
        scale_factor = *reinterpret_cast<const float*>(&scale1_bits);
    } else {
        constexpr uint32_t scale2_bits = 0x3f4ccccc;  // ~0.8
        scale_factor = *reinterpret_cast<const float*>(&scale2_bits);
    }

    out_f[5] *= scale_factor;
    out_f[4] *= scale_factor;

    // Clear first two elements
    reinterpret_cast<uint32_t*>(output)[2] = 0;
    reinterpret_cast<uint32_t*>(output)[0] = 0;
}

// Exact port of setAttainmentObj (RETAIL GAMECORE 0x401F8E58)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401D9E90 -- user path work offsets; returns at once
// when the object is already the attainment object
// UPGRADED: mods -- setAttainmentObj is hookable
// Sets object-based attainment, attaching the path work link to obj data +0x118.
inline void setAttainmentObj(intptr_t pathInfoRaw, intptr_t obj) {
    AOM_MOD_HOOK(setAttainmentObj, pathInfoRaw, obj);
    ::gamecore::UserPathWork* const pathInfo = reinterpret_cast<::gamecore::UserPathWork*>(pathInfoRaw);
    if (static_cast<int32_t>(obj) == pathInfo->attainObj) {
        return;
    }
    pathInfo->attainUpdate = 1;
    if (pathInfo->attainLinked != 0) {
        pathInfo->attainLinked = 0;
        ::manager::DeleteTwoWayLink(static_cast<int32_t>(reinterpret_cast<int64_t>(&pathInfo->attainLink)));
    }
    pathInfo->attainObj = static_cast<int32_t>(obj);
    if (obj != 0) {
        uint8_t* objData = reinterpret_cast<uint8_t*>(
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj))));
        ::manager::AddTwoWayLinkNext(
            static_cast<int32_t>(reinterpret_cast<uintptr_t>(objData + offsetof(::manager::LayoutClass, vColLinks))),
            reinterpret_cast<int64_t>(&pathInfo->attainLink));
        pathInfo->attainLinked = 1;
    }
    pathInfo->tempAttain = 0;
    pathInfo->attainDirOn = 0;
    pathInfo->attainLock = 0;
    vu0::store(pathInfo->attainOffset, vu0::VF00);
}

// Exact port of setAttainmentPosAndDirPosAndLock (RETAIL GAMECORE 0x401F9068)
// UPGRADED: mods -- setAttainmentPosAndDirPosAndLock is hookable
inline void setAttainmentPosAndDirPosAndLock(intptr_t pathInfoRaw, const void* pos, const void* dirPos) {
    AOM_MOD_HOOK(setAttainmentPosAndDirPosAndLock, pathInfoRaw, pos, dirPos);
    ::gamecore::UserPathWork* const pathInfo = reinterpret_cast<::gamecore::UserPathWork*>(pathInfoRaw);
    // Validate position (16-byte vec4 check)
    int valid = std::memcmp(reinterpret_cast<const void*>(&pathInfo->attainPos[0]), pos, 16);

    if (valid != 0) {
        // Copy position
        vu0::store(pathInfo->attainPos, vu0::load(pos));
        reinterpret_cast<uint32_t&>(pathInfo->attainPos[3]) = 0x3f800000;  // 1.0f
        pathInfo->attainUpdate = 1;
    }

    if (pathInfo->attainLinked != 0) {  // 401f90c0/401f90c4
        ::manager::DeleteTwoWayLink(
            static_cast<int32_t>(reinterpret_cast<int64_t>(&pathInfo->attainLink)));  // 401f90cc (a0 from 401f90a0)
        pathInfo->attainLinked = 0;                                                   // 401f90d0 (delay slot)
    }

    // Set flags
    pathInfo->attainObj = 0;
    pathInfo->tempAttain = 0;
    pathInfo->attainLock = 0;

    // Copy prev direction to backup
    vu0::store(pathInfo->prevAttainDir, vu0::load(pathInfo->attainDir));

    // Set lock flag
    pathInfo->attainDirOn = 1;

    // VU0: Compute normalized direction from pos to dirPos
    vu0::vec4f vf5 = vu0::load(dirPos);
    vu0::vec4f vf6 = vu0::load(pos);
    vu0::vec4f vf7 = vu0::vsub(vf5, vf6);  // dirPos - pos

    // Normalize
    vu0::vec4f vf7_sq = vu0::vmul(vf7, vf7);  // self-multiply for lengthÂ²
    float lenSq = vf7_sq.x + vf7_sq.y + vf7_sq.z;
    float invLen = vu0::vrsqrt(vu0::VF00.w, lenSq);
    vf5 = vu0::vmulq(vf7, invLen);  // normalize

    // Store direction and set w=1.0
    vu0::store(pathInfo->attainDir, vf5);
    pathInfo->attainLock = 1;
    reinterpret_cast<uint32_t&>(pathInfo->attainDir[3]) = 0x3f800000;  // 1.0f
}

// Exact port of setAttainmentObjAndDir (RETAIL GAMECORE 0x401F92C0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401DA100 -- user path work offsets; the object part
// is skipped when the object is already the attainment object
// UPGRADED: mods -- setAttainmentObjAndDir is hookable
// Sets object-based attainment and replaces the direction vector at +0xb0.
inline void setAttainmentObjAndDir(intptr_t pathInfoRaw, intptr_t obj, const void* dir) {
    AOM_MOD_HOOK(setAttainmentObjAndDir, pathInfoRaw, obj, dir);
    ::gamecore::UserPathWork* const pathInfo = reinterpret_cast<::gamecore::UserPathWork*>(pathInfoRaw);
    if (static_cast<int32_t>(obj) != pathInfo->attainObj) {
        pathInfo->attainUpdate = 1;
        if (pathInfo->attainLinked != 0) {
            pathInfo->attainLinked = 0;
            ::manager::DeleteTwoWayLink(static_cast<int32_t>(reinterpret_cast<int64_t>(&pathInfo->attainLink)));
        }
        pathInfo->attainObj = static_cast<int32_t>(obj);
        if (obj != 0) {
            uint8_t* objData = reinterpret_cast<uint8_t*>(
                ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj))));
            ::manager::AddTwoWayLinkNext(static_cast<int32_t>(reinterpret_cast<uintptr_t>(
                                             objData + offsetof(::manager::LayoutClass, vColLinks))),
                                         reinterpret_cast<int64_t>(&pathInfo->attainLink));
            pathInfo->attainLinked = 1;
        }
        pathInfo->tempAttain = 0;
        pathInfo->attainDirOn = 0;
        pathInfo->attainLock = 0;
        vu0::store(pathInfo->attainOffset, vu0::VF00);
    }
    const vu0::vec4f prevDir = vu0::load(pathInfo->attainDir);
    pathInfo->attainLock = 0;
    pathInfo->attainDirOn = 1;
    vu0::store(pathInfo->prevAttainDir, prevDir);
    vu0::store(pathInfo->attainDir, vu0::load(dir));
    reinterpret_cast<uint32_t&>(pathInfo->attainDir[3]) = 0x3f800000;
}

// Exact port of setAttainmentObjAndOffset (RETAIL GAMECORE 0x401F9380)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401DA1B8 -- user path work offsets
// UPGRADED: mods -- setAttainmentObjAndOffset is hookable
// Sets object-based attainment and copies the supplied offset vector to +0xd0.
inline void setAttainmentObjAndOffset(intptr_t pathInfoRaw, intptr_t obj, const void* offset) {
    AOM_MOD_HOOK(setAttainmentObjAndOffset, pathInfoRaw, obj, offset);
    ::gamecore::UserPathWork* const pathInfo = reinterpret_cast<::gamecore::UserPathWork*>(pathInfoRaw);
    pathInfo->attainUpdate = 1;
    if (pathInfo->attainLinked != 0) {
        pathInfo->attainLinked = 0;
        ::manager::DeleteTwoWayLink(static_cast<int32_t>(reinterpret_cast<int64_t>(&pathInfo->attainLink)));
    }
    pathInfo->attainObj = static_cast<int32_t>(obj);
    if (obj != 0) {
        uint8_t* objData = reinterpret_cast<uint8_t*>(
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj))));
        ::manager::AddTwoWayLinkNext(
            static_cast<int32_t>(reinterpret_cast<uintptr_t>(objData + offsetof(::manager::LayoutClass, vColLinks))),
            reinterpret_cast<int64_t>(&pathInfo->attainLink));
        pathInfo->attainLinked = 1;
    }
    pathInfo->tempAttain = 0;
    pathInfo->attainDirOn = 0;
    pathInfo->attainLock = 0;
    vu0::store(pathInfo->attainOffset, vu0::load(offset));
}

// Exact port of setAttainModePathWork (PREVIEW GAMECORE 0x401DA248):
// UPGRADED: mods -- setAttainModePathWork is hookable
//   *(undefined4 *)(pathInfoRaw + 0xe0) = mode;
inline void setAttainModePathWork(intptr_t pathInfoRaw, uint32_t mode) {
    AOM_MOD_HOOK(setAttainModePathWork, pathInfoRaw, mode);
    ::gamecore::UserPathWork* const pathInfo = reinterpret_cast<::gamecore::UserPathWork*>(pathInfoRaw);
    pathInfo->attainMode = mode;
}

}  // namespace gamecore
