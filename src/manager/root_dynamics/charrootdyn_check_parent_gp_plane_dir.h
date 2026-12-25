#pragma once

#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/math/ios_math_constants.h"
#include <cmath>
#include <cstring>
#include "../character/character_class_struct.h"

// Exact port of charrootdyn_checkParentGPPlaneDir (RETAIL MANAGER 0x40264C20)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4025F4D8 -- character class +0xD70 -> +0xE34, finder +0xD60 -> +0xE20; collision finder entries +0x8 -> +0xC
// UPGRADED: mods -- charrootdyn_checkParentGPPlaneDir is hookable
inline int32_t charrootdyn_checkParentGPPlaneDir(uint8_t* outHit, ::manager::CharacterClass* charClass,
                                                 float liftHeight) {
    AOM_MOD_HOOK(charrootdyn_checkParentGPPlaneDir, outHit, charClass, liftHeight);
    using namespace vu0;

    alignas(16) float fwdDir[4];
    alignas(16) float rayStart[4];
    alignas(16) float rayEnd[4];
    alignas(16) float liftOfs[4];

    if (charClass->layout.hasGeometryPointer == 0) {
        return 0;
    }

    store(fwdDir, quat_axis_z(load(::kernel::ps2mem::ps2ptr<uint8_t>(charClass->layout.quatPtr.addr))));
    const float* plane = ::manager::GetGeometryPointerSurfacePlane(&charClass->layout.geometryPointer);
    ::manager::GetPlaneFittingVector(fwdDir, plane, fwdDir);

    vec4f vf5 = normalize3(load(fwdDir));
    store(fwdDir, vf5);
    vf5 = load(fwdDir);
    vf5 = vmove_xyz(vf5, vmulbc_x(vf5, qmtc2(charClass->collisionRadius)));
    store(fwdDir, vf5);

    // 4025f594: the HI16/LO16 reloc names 'ZeroPoint' (sect=0 import); the decoded 0x40033080 is +0x10 stale.
    std::memcpy(liftOfs, ::ZeroPoint, 16);
    liftOfs[1] = liftHeight;
    const vec4f vf8 = load(liftOfs);
    const vec4f vf18 = vmove_w(load(::kernel::ps2mem::ps2ptr<uint8_t>(charClass->layout.posPtr.addr)), VF00);
    vec4f vf14, vf15, vf16;
    quat_matrix_rows(load(::kernel::ps2mem::ps2ptr<uint8_t>(charClass->layout.quatPtr.addr)), vf14, vf15, vf16);
    vec4f acc = vmulabc_x(vf14, vf8);
    acc = vmaddabc_y(acc, vf15, vf8);
    acc = vmaddabc_z(acc, vf16, vf8);
    store(rayStart, vmaddbc_w(acc, vf18, vf8));

    vf5 = load(rayStart);
    store(rayEnd, vmove_xyz(vf5, vadd(vf5, load(fwdDir))));

    int32_t* const finder = &charClass->collisionFinderCount;
    ::manager::CollisionFinder* const finderObj = reinterpret_cast<::manager::CollisionFinder*>(finder);
    const int32_t* const hit = ::manager::ClipCollisionFinder(outHit, rayStart, rayEnd, finder);
    if (hit == nullptr)
        return 0;
    // v0 is the hit's PS2 address: an 8-byte entry of the surface list whose PS2 word is finderObj->entryArray.addr,
    // indexed from the same base the finder forms from that word.
    const int32_t* const list = ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(finderObj->entryArray.addr));
    return static_cast<int32_t>(static_cast<uint32_t>(finderObj->entryArray.addr) +
                                static_cast<uint32_t>((hit - list) * 4));
}
