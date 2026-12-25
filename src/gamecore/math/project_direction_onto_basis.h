#pragma once

#include <cmath>
#include <cstdint>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/math/ios_math_constants.h"  // ::ZeroPoint {0,0,0,1} — the KERNEL constant the
                                                   // 0x401c14c4/14d8 reloc pair NAMES (see :~200)
#include "../camera/camera_follow_rot_struct.h"
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls

//   UNRECOVERABLE: PS2 EABI draws GPR and FP argument registers from INDEPENDENT
//   pools, so the disassembly cannot say whether f12's float precedes or follows
//   a0/a1's two pointers in the source-level parameter list.  CHOICE: float
//   first, as the callee's own definition
//   spells it.  The tie-breaker is that definition — the entity being called —
//   and it is the only declaration of this name in the tree, so no other site
//   can disagree with the choice.
//
// ⚠ ACTIVATION BLOCKER: the callee's file probed 50 errors and was
// NOT in the build, so **do not add this file to gamecore_active.h until that
// home is in the build**, or this name becomes a bodyless capture and LNK2019s.
// Today the gate holds for free: the GAMEUTIL_get_local_directionY call below is
// still unresolved, so this file is blocked on its own account regardless.
// ---------------------------------------------------------------------------
float getDirectionalSpeed(float speed, uintptr_t positiveCntrlAddr, uintptr_t negativeCntrlAddr);

// Exact port of projectDirectionOntoBasis (RETAIL GAMECORE 0x401DFE58)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401C1398 -- the option-space origin is ZeroVector (was ZeroPoint)
// UPGRADED: mods -- projectDirectionOntoBasis is hookable
inline void projectDirectionOntoBasis(uint8_t* obj, uint8_t* vec1, uint8_t* vec2, uint8_t* outObj, uint32_t objHandle) {
    AOM_MOD_HOOK(projectDirectionOntoBasis, obj, vec1, vec2, outObj, objHandle);
    using namespace vu0;

    vec4f basis_x, basis_y, basis_z;

    ::manager::GAMEUTIL_get_local_directionX(&basis_x.x, static_cast<int32_t>(objHandle));

    ::manager::GAMEUTIL_get_local_directionY(&basis_y.x, static_cast<int32_t>(objHandle));

    ::manager::GAMEUTIL_get_local_directionZ(reinterpret_cast<float*>(reinterpret_cast<uint8_t*>(&basis_z)),
                                             static_cast<int32_t>(objHandle));

    // 401c1404-401c1410: vf5 = lq(vec1), vf6 = lq(vec2), vsub.xyz, sq to sp+0.
    // The store/reload is a full quad, so lane w survives as vec1.w.
    vec4f v1 = load(vec1);
    vec4f v2 = load(vec2);

    vec4f diff;
    diff.x = v1.x - v2.x;
    diff.y = v1.y - v2.y;
    diff.z = v1.z - v2.z;
    diff.w = v1.w;

    // 401c141c-401c1434, repeated per basis: vaddw.x vf7,vf0,vf0 sets vf7.x = 1,
    // then vmul.xyz + vaddabc.x.x/vmaddabc.x.y/vmaddbc.x.z accumulates
    // p.x + p.y + p.z into vf6.x, which `qmfc2 v0,vf6` reads (low lane).
    vec4f prod = vmul(diff, basis_x);
    float dot_x = prod.x + prod.y + prod.z;  // 401c1438 swc1 f12,64(sp)

    prod = vmul(diff, basis_y);
    float dot_y = prod.x + prod.y + prod.z;  // 401c1460 swc1 f0,68(sp)

    prod = vmul(diff, basis_z);
    float dot_z = prod.x + prod.y + prod.z;  // 401c1490 swc1 f1,72(sp)

    ::gamecore::CameraFollowRot* const followRot = reinterpret_cast<::gamecore::CameraFollowRot*>(outObj);
    float dotProducts[4];   // sp+64 .. sp+76
    dotProducts[3] = 0.0f;  // 401c1498
    dotProducts[0] = ::getDirectionalSpeed(dot_x, reinterpret_cast<uintptr_t>(followRot->motionFilter[0].value),
                                           reinterpret_cast<uintptr_t>(followRot->motionFilter[1].value));
    dotProducts[1] = ::getDirectionalSpeed(dot_y, reinterpret_cast<uintptr_t>(followRot->motionFilter[2].value),
                                           reinterpret_cast<uintptr_t>(followRot->motionFilter[3].value));
    dotProducts[2] = ::getDirectionalSpeed(dot_z, reinterpret_cast<uintptr_t>(followRot->motionFilter[4].value),
                                           reinterpret_cast<uintptr_t>(followRot->motionFilter[5].value));

    // a0=s7, a1=ZeroVector, a2=sp+64, a3=1, t0=s5(basisX),
    (void)::manager::GAMEUTIL_get_offset_position_by_option_space(
        reinterpret_cast<float*>(obj),
        reinterpret_cast<const float*>(reinterpret_cast<uint8_t*>(const_cast<float*>(::ZeroVector))),
        reinterpret_cast<const float*>(reinterpret_cast<uint8_t*>(dotProducts)), static_cast<int32_t>(1),
        reinterpret_cast<const float*>(reinterpret_cast<uint8_t*>(&basis_x)),
        reinterpret_cast<const float*>(reinterpret_cast<uint8_t*>(&basis_y)),
        reinterpret_cast<const float*>(reinterpret_cast<uint8_t*>(&basis_z)));
}

#include "../player/player_common.h"
// === end transitional wrapper ===
