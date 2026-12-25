#pragma once

#include "../../kernel/math/vu0_intrinsics.h"
#include <cstring>
#include <cstdint>
#include "../character/character_class_struct.h"

// Host fn-ptr for the collision-filter callback wired below
extern "C" std::int64_t collisionSurfTypeExclude30CB(std::int32_t* entry,
                                                     std::int32_t unusedFilterArg);  // 0x4025f688

// ClipCollisionFinderCallBack (0x402A09F0)
namespace manager {
inline int32_t* ClipCollisionFinderCallBack(uint8_t* rayCtx, const float* rayParams, const int32_t* raySegment,
                                            int32_t* collDB, void* filterCB, int32_t filterParam);
}

namespace manager {

// Exact port of charrootdyn_checkIYplane4D (RETAIL MANAGER 0x40262830)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4025D078 -- character class offsets
// UPGRADED: mods -- charrootdyn_checkIYplane4D is hookable
inline int32_t charrootdyn_checkIYplane4D(uint8_t* outHit, ::manager::CharacterClass* charClass, float offsetZ,
                                          float offsetX) {
    AOM_MOD_HOOK(charrootdyn_checkIYplane4D, outHit, charClass, offsetZ, offsetX);
    using namespace vu0;

    alignas(16) float rayParams[4] = {};
    alignas(16) float rayEnd[4] = {};
    alignas(16) float probeOfs[4] = {};
    alignas(16) float rotMat[16] = {};

    // 4025D088: load pointers from a1
    // 400ad090 `lw v0,316(a3)`.  The note below names +0x134/+0x138 only; +0x13c is the
    // same 4-byte shape and was left behind by that pass.
    uint8_t* ptr_316 = ::kernel::ps2mem::ps2ptr<uint8_t>(charClass->layout.quatPtr.addr);  // 0x13C
    // +0x134/+0x138 are 4-byte PS2 pointer fields (`lw`): a host 8-byte read
    // would carry the neighbouring field in its upper word.
    uint8_t* ptr_308 =
        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(charClass->layout.posPtr.addr));  // 0x134
    uint8_t* ptr_312 =
        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(charClass->layout.prevPosPtr.addr));  // 0x138

    // 4025D094-4025D0F0: quaternion-to-matrix conversion (same pattern as motrootdyn_startcharnodeparent)
    vec4f q = load(ptr_316);

    // Convert quaternion to rotation matrix
    float x = q.x, y = q.y, z = q.z, w = q.w;
    float x2 = x * x, y2 = y * y, z2 = z * z;
    float xy = x * y, xz = x * z, yz = y * z;
    float wx = w * x, wy = w * y, wz = w * z;

    vec4f row0 = {1.0f - 2.0f * (y2 + z2), 2.0f * (xy - wz), 2.0f * (xz + wy), 0.0f};
    vec4f row1 = {2.0f * (xy + wz), 1.0f - 2.0f * (x2 + z2), 2.0f * (yz - wx), 0.0f};
    vec4f row2 = {2.0f * (xz - wy), 2.0f * (yz + wx), 1.0f - 2.0f * (x2 + y2), 0.0f};
    vec4f row3 = load(ptr_308);
    row3.w = VF00.w;  // = 1.0f

    // 4025D0F4-4025D108: store matrix to sp+64 (rows 0..2), row3 at sp+112.
    store(rotMat, row0);
    store(&rotMat[4], row1);
    store(&rotMat[8], row2);
    store(&rotMat[12], row3);

    float* const glob = iyPlaneScratch();
    glob[0] = offsetX;
    glob[2] = offsetZ;

    // 4025D124-4025D148: transform the cell's quad by the matrix → sp+48
    vec4f vf8 = load(glob);
    vec4f r0 = load(rotMat);
    vec4f r1 = load(&rotMat[4]);
    vec4f r2 = load(&rotMat[8]);
    vec4f r3 = load(&rotMat[12]);
    vec4f vf10_a = mat4_mul_vec4(r0, r1, r2, r3, vf8);
    store(probeOfs, vf10_a);

    // 4025D14C-4025D15C: add position from ptr_312 to transformed point → sp+16.
    // 400ad158 `vadd.xyz vf5,vf5,vf6` -- lane w stays as loaded from ptr_312.
    vec4f vf5 = load(ptr_312);
    vec4f vf6 = load(probeOfs);
    vf5.x += vf6.x;
    vf5.y += vf6.y;
    vf5.z += vf6.z;
    store(rayParams, vf5);

    float f0 = charClass->collisionRadius;
    f0 = -f0;  // neg.s f0, f0

    // ZeroPoint = (0,0,0,1); reloc-trap fix (decoded 0x40033080 = wrong slot), see op1-camera-up-reloc-trap
    // base is ZeroPoint so w=1 is preserved after y is overwritten -> {0,-f0,0,1}
    vec4f y_axis = {0.0f, 0.0f, 0.0f, 1.0f};
    vec4f vf8_b = y_axis;
    vf8_b.y = f0;  // replace y component

    // 4025D180-4025D1A4: transform vf8_b by matrix → sp+32
    r0 = load(rotMat);
    r1 = load(&rotMat[4]);
    r2 = load(&rotMat[8]);
    r3 = load(&rotMat[12]);
    vec4f vf10_b = mat4_mul_vec4(r0, r1, r2, r3, vf8_b);
    store(rayEnd, vf10_b);

    // 4025D1A8-4025D1B4: add sp+48 and sp+32 → sp+32.
    // 400ad1b0 `vadd.xyz vf5,vf5,vf6` -- lane w stays as stored by the transform.
    vf5 = load(rayEnd);
    vf6 = load(probeOfs);
    vf5.x += vf6.x;
    vf5.y += vf6.y;
    vf5.z += vf6.z;
    store(rayEnd, vf5);

    // 4025D1B8-4025D1C8: tail call ClipCollisionFinderCallBack
    int32_t* result = ::manager::ClipCollisionFinderCallBack(
        outHit, rayParams, reinterpret_cast<const int32_t*>(rayEnd), &charClass->collisionFinderCount,
        reinterpret_cast<void*>(&collisionSurfTypeExclude30CB), 0);
    // result is a 1:1-arena pointer (its value IS the PS2 collision-entry address, <=32 bits),
    // so narrowing to the int32 hit-code is lossless — explicit 2-step to say so (no C4311).
    return static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(result));
}

}  // namespace manager
