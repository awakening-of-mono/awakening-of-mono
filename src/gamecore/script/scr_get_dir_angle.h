#pragma once

#include "../ios/isys_accessors.h"

#include <cstdint>
#include "../../kernel/math/ios_math.h"
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls
#include "../../manager/character/character_class_struct.h"

namespace manager {
inline void CharaCtrlSetOutsideScriptCtrlStatus(uint8_t* obj, int bitIndex);
}

namespace gamecore {

extern int DldSysUndefSymbol;  // Global marker value
extern void _gameFlagCls(uint32_t flagId);

// Forward declarations for crack animation
extern void* GAMECORE_TIME_SCALE_ADDR;  // 0x40100210

// Exact port of SCRGetTargetPosXZDirOnMyCtrlGeo (RETAIL GAMECORE 0x401420A8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4013C3B8 -- character class offsets
// UPGRADED: mods -- SCRGetTargetPosXZDirOnMyCtrlGeo is hookable
inline void SCRGetTargetPosXZDirOnMyCtrlGeo(float* outDir,          // output normalized direction (X,0,Z,W)
                                            uint64_t charObj,       // character object ID
                                            const float* targetPos  // target position (world space)
) {
    AOM_MOD_HOOK(SCRGetTargetPosXZDirOnMyCtrlGeo, outDir, charObj, targetPos);
    using namespace kernel;
    using namespace vu0;

    ::manager::CharacterClass* charData =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(charObj)));
    float* charPos = ::kernel::ps2mem::ps2ptr<float>(  // 4013c3d8 lw v1,308(v0)
        charData->layout.posPtr.addr);

    // 4013c3e4: vsub.xyzw, all four lanes, into outDir.
    store(outDir, vsub(load(targetPos), load(charPos)));

    // The rotation rows of the class quaternion with row3 = vf0, then the
    // MMI-transposed rigid inverse in place: columns c0..c2 (w 0) and the translation row vf29.
    vec4f r0, r1, r2;
    quat_matrix_rows(load(charData->rootQuaternion), r0, r1, r2);
    const vec4f c0 = {r0.x, r1.x, r2.x, 0.0f};
    const vec4f c1 = {r0.y, r1.y, r2.y, 0.0f};
    const vec4f c2 = {r0.z, r1.z, r2.z, 0.0f};
    vec4f vf28 = vmulbc_xyz_x(VF00, vsubbc_w(VF00, VF00));  // vsubbc.x.w vf25: -1; row3 = vf0
    vf28.w = vsub(vf28, vf28).w;
    vec4f vf29 = mat4_mul_vec4(c0, c1, c2, VF00, vf28);
    vf29.w = vsub(vf29, vf29).w;
    vf29.w = vadd(vf29, VF00).w;

    store(outDir, mat4_mul_vec4(c0, c1, c2, vf29, load(outDir)));  // 4013c4f8..4013c508
    outDir[1] = 0.0f;                                              // 4013c50c sw zero,4(s0)

    // 4013c524 vsqrt Q,vf7w over the vmulabc.w dot; 4013c544 div.s; vmulbc.xyz.x keeps w. No zero guard.
    vec4f v = load(outDir);
    const float len = vsqrt(dot3(v, v));
    const float invLen = ::vu0::ps2_div(1.0f, len);
    store(outDir, vmulbc_xyz_x(v, qmtc2(invLen)));
}

// Exact port of SCRGetLocalDirZ (PREVIEW GAMECORE 0x4013CAE0):
// UPGRADED: mods -- SCRGetLocalDirZ is hookable

inline void SCRGetLocalDirZ(void* outDir, void* obj) {
    AOM_MOD_HOOK(SCRGetLocalDirZ, outDir, obj);
    ::manager::GAMEUTIL_get_local_directionZ(
        reinterpret_cast<float*>(static_cast<std::uint8_t*>(outDir)),
        static_cast<int32_t>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(obj))));  // tail call
}

// Exact port of SCRGetXZAngle (PREVIEW GAMECORE 0x4013C740):
// UPGRADED: mods -- SCRGetXZAngle is hookable
// Returns atan2 angle from X and Z components of a vector (horizontal plane angle).
// Loads X from offset 0 and Z from offset 8, then calls KERNEL iosGetATan2fExact(x, z).
// Used by script to determine facing direction in the XZ plane.
inline float SCRGetXZAngle(void* vectorPtr) {
    AOM_MOD_HOOK(SCRGetXZAngle, vectorPtr);
    float x = static_cast<const float*>(vectorPtr)[0];
    float z = static_cast<const float*>(vectorPtr)[2];
    return ::kernel::iosGetATan2fExact(x, z);
}

// Exact port of SCRGetDir (RETAIL GAMECORE 0x40142548)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4013C9A8 -- character class offsets
// UPGRADED: mods -- SCRGetDir is hookable
inline void SCRGetDir(void* outPtr, uint32_t charId) {
    AOM_MOD_HOOK(SCRGetDir, outPtr, charId);
    using namespace vu0;

    // Call GetCharacterClass to get character data pointer
    ::manager::CharacterClass* charData =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(charId)));

    vec4f vf4 = load(charData->rootQuaternion);

    // VU0 sequence: quaternion to direction vector
    // vmul.xyzw vf5,vf4,vf4 — component-wise square
    vec4f vf5 = vmul(vf4, vf4);

    // vmr32.xyzw vf6,vf4 — rotate: (x,y,z,w) -> (y,z,w,x)
    vec4f vf6 = vmr32(vf4);

    // vmul.xyzw vf7,vf6,vf4
    vec4f vf7 = vmul(vf6, vf4);

    // vmr32.xyzw vf6,vf6 — rotate vf6 again
    vf6 = vmr32(vf6);

    // vmul.xyzw vf8,vf6,vf4
    vec4f vf8 = vmul(vf6, vf4);

    // Masked broadcast operations to build result in vf6:
    // vsubbc.z.x vf6,vf0,vf5: vf6.z = vf0.z - vf5.x = 0 - qx²
    vf6.z = VF00.z - vf5.x;

    // vsubbc.z.y vf6,vf6,vf5: vf6.z = vf6.z - vf5.y
    vf6.z = vf6.z - vf5.y;

    vf6.y = vf7.y + vf7.w;

    vf6.x = vf8.x - vf8.y;

    // vsub.w vf6,vf0,vf0: vf6.w = vf0.w - vf0.w = 1 - 1 = 0
    vf6.w = VF00.w - VF00.w;

    // vadd.w vf5,vf0,vf0: vf5.w = vf0.w + vf0.w = 1 + 1 = 2
    vf5.w = VF00.w + VF00.w;

    // vmulbc.xyz.w vf6,vf6,vf5: vf6.xyz *= vf5.w
    vf6 = vmulbc_xyz_w(vf6, vf5);

    // vaddbc.z.w vf6,vf6,vf0: vf6.z += vf0.w = vf6.z + 1
    vf6.z = vf6.z + VF00.w;

    // sqc2 vf6,0(s0) — store result
    store(outPtr, vf6);
}

}  // namespace gamecore
