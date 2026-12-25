#pragma once

#include <cstdint>
#include <cmath>
#include <cstring>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../motion/move_ctrl_work_struct.h"
#include "user_path_work_struct.h"
#include "../../manager/geometry/layout_class_struct.h"

// Attack passage point calculator with VU0 quaternion and distance ops.
// State machine: state 1→2→3→(0) for attack position computation.

inline int32_t chkAttainExecLayout(const uint8_t* dataStruct, const uint8_t* targetPoint,
                                   const ::manager::LayoutClass* layout, const ::manager::CharacterClass* quatSource);

namespace gamecore {
inline uintptr_t getPathColiGroup(uint32_t pathWork);
inline void setRouteLockPathWork(::gamecore::UserPathWork* work, int value);
}  // namespace gamecore

// Exact port of getCalcAttackPassagePoint2 (PREVIEW GAMECORE 0x401E1E20)
// UPGRADED: mods -- getCalcAttackPassagePoint2 is hookable
inline int32_t getCalcAttackPassagePoint2(uint8_t* out, uint8_t* obj) {
    AOM_MOD_HOOK(getCalcAttackPassagePoint2, out, obj);
    using namespace ::vu0;
    // Each normalise is vmul.xyz, the vmulabc.w sum, vrsqrt and vmulq.xyz; a zero vector stays zero.
    ::gamecore::BirdTmpWork* const tmp = reinterpret_cast<::gamecore::BirdTmpWork*>(obj);
    uint8_t* passagePos = reinterpret_cast<std::uint8_t*>(tmp->passagePos);
    ::gamecore::BirdCtrlWork* birdCtrl = tmp->birdCtrlWork.get();
    const uint32_t pathWorkAddr = tmp->base.pathWork.addr;
    ::gamecore::UserPathWork* const pathWork = ::kernel::ps2mem::ps2ptr<::gamecore::UserPathWork>(pathWorkAddr);

    vec4f dir =
        vsub(load(passagePos),
             load(::kernel::ps2mem::ps2ptr<uint8_t>(
                 ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(tmp->base.layoutClass.addr)->posPtr.addr)));  // sp+0
    dir.y = 0.0f;
    dir = normalize3(dir);  // 0x401e1e88
    // 0x401e1e9c vmul.xyz + vaddbc.x.y/.x.z, 0x401e1eb4 c.eq.s
    if (dot3(dir, dir) == 0.0f) {
        dir = vsub(load(passagePos),
                   load(::kernel::ps2mem::ps2ptr<uint8_t>(
                       ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(tmp->base.layoutClass.addr)->prevPosPtr.addr)));
        dir.y = 0.0f;
        dir = normalize3(dir);  // 0x401e1ef0
    }

    // 0x401e1f04..0x401e1f68: the quaternion at +0xD0's Z axis, flattened and normalised into
    // sp+16.  Nothing in the body reads sp+16 again.
    {
        const float* q = tmp->orientQuat;
        vec4f axis;
        axis.x = 2.0f * (q[2] * q[0] - q[3] * q[1]);
        axis.y = 0.0f;
        axis.z = 2.0f * ((0.0f - q[0] * q[0]) - q[1] * q[1]) + 1.0f;
        axis.w = 0.0f;
        alignas(16) float axisOut[4];      // sp+16
        store(axisOut, normalize3(axis));  // 0x401e1f5c
    }

    uint8_t* routeAttackPos = reinterpret_cast<std::uint8_t*>(birdCtrl->routeAttackPos);
    const int32_t state = birdCtrl->routeAttackMode;
    if (state == 1) {
        const float negD = -birdCtrl->routeAttackRadius;   // neg.s
        vec4f t = vmulbc_xyz_x(dir, qmtc2(negD));          // sp+80
        t.y = ps2_fadd(t.y, birdCtrl->routeAttackHeight);  // add.s
        vec4f pt = vadd_xyz(load(passagePos), t);          // sp+32
        pt.w = 1.0f;
        birdCtrl->routeAttackMode = 2;
        store(routeAttackPos, pt);  // 0x401e20e4, the jal's delay slot
        ::gamecore::setRouteLockPathWork(pathWork, 1);
    } else if (state == 2) {
        bool advance = ::chkAttainExecLayout(
                           ::kernel::ps2mem::ps2ptr<uint8_t>(pathWorkAddr), routeAttackPos,
                           ::kernel::ps2mem::ps2ptr<const ::manager::LayoutClass>(tmp->base.layoutClass.addr),
                           ::kernel::ps2mem::ps2ptr<const ::manager::CharacterClass>(tmp->base.characterClass.addr)) ==
                       ::gamecore::kAttainExecInside;
        if (!advance) {
            const vec4f d =
                vsub(load(passagePos),
                     load(::kernel::ps2mem::ps2ptr<uint8_t>(
                         ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(tmp->base.layoutClass.addr)->posPtr.addr)));
            const vec4f dd = vmul(d, d);                   // vmul.xz, vaddbc.x.z
            const float dist = vsqrt(vaddbc_z(dd, dd).x);  // 0x401e2128 vsqrt Q,vf7x
            if (dist < birdCtrl->routeAttackRadius) {
                advance = true;
            } else {
                const uintptr_t group = ::gamecore::getPathColiGroup(pathWorkAddr);
                alignas(16) uint8_t colOut[80];  // sp+96
                const int64_t hit = ::manager::ClipCollisionDirect(
                    reinterpret_cast<int32_t*>(colOut),
                    reinterpret_cast<float*>(::kernel::ps2mem::ps2ptr<uint8_t>(
                        ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(tmp->base.layoutClass.addr)->posPtr.addr)),
                    reinterpret_cast<float*>(passagePos), static_cast<int32_t>(group));
                if (hit == 0) {  // 0x401e21a8
                    const float negD = -birdCtrl->routeAttackRadius;
                    vec4f t = vmulbc_xyz_x(dir, qmtc2(negD));          // sp+176
                    t.y = ps2_fadd(t.y, birdCtrl->routeAttackHeight);  // 0x401e21d4 add.s
                    vec4f pt = vadd_xyz(load(passagePos), t);
                    pt.w = 1.0f;
                    store(routeAttackPos, pt);
                } else {
                    advance = true;
                }
            }
        }
        if (advance) {  // 0x401e2170
            birdCtrl->routeAttackMode = 3;
            std::memcpy(routeAttackPos, passagePos, 16);
            std::memcpy(birdCtrl->attackStartPos,
                        ::kernel::ps2mem::ps2ptr<uint8_t>(
                            ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(tmp->base.layoutClass.addr)->posPtr.addr),
                        16);
            alignas(16) uint8_t sub[16];
            std::memcpy(sub,
                        ::kernel::ps2mem::ps2ptr<uint8_t>(
                            ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(tmp->base.layoutClass.addr)->quatPtr.addr),
                        16);
            birdCtrl->attackModeTime = 0.0f;
            std::memcpy(birdCtrl->attackStartQuat, sub, 16);
        }
    } else if (state == 3) {
        vec4f va = vsub(
            load(routeAttackPos),
            load(::kernel::ps2mem::ps2ptr<uint8_t>(
                ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(tmp->base.layoutClass.addr)->posPtr.addr)));  // sp+48
        vec4f vb = vsub(load(routeAttackPos), load(birdCtrl->attackStartPos));                                 // sp+64
        vb.y = 0.0f;
        va.y = 0.0f;
        va = normalize3(va);  // 0x401e1fe8
        vb = normalize3(vb);  // 0x401e200c
        // 0x401e2024: vaddabc.x.x ACC,vf0,vf6 then vmaddabc by vf7.x = 1 -- the x->y->z dot.
        const float ab = dot3(va, vb);
        const uint32_t kBits = 0x3D4CCCCCu;  // 0x401e2040/44, one ulp below 0.05f
        float k;
        std::memcpy(&k, &kBits, 4);
        if (ab < k) {
            birdCtrl->routeAttackMode = 0;
            birdCtrl->routeAttack = 0;
            ::gamecore::setRouteLockPathWork(pathWork, 0);
        }
    }

    // 0x401e2204: out = M(+0x20) * s3
    store(out, mat4_mul_vec4(load(tmp->base.invRotMatrix[0]), load(tmp->base.invRotMatrix[1]),
                             load(tmp->base.invRotMatrix[2]), load(tmp->base.invRotMatrix[3]), load(routeAttackPos)));
    return 1;
}
