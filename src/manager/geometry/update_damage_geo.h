#pragma once

#include <cstdint>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../game_util.h"
#include "../motion/motion_resource_time.h"
#include "layout_class_struct.h"
#include "../animation/object_animation_frame_struct.h"

namespace manager {

void SendDamageLetter(int32_t ownerObj, int32_t targetObj, int32_t damageDef, const float* posData);
void SendDamageCylinderLetter(int32_t ownerObj, int32_t targetObj, int32_t damageDef, const float* posData,
                              const float* quatData, const float* radiusData);
void SendDamageBoxLetter(int32_t ownerObj, int32_t targetObj, int32_t damageDef, const float* posData,
                         const float* quatData, const float* extentData);

// Exact port of updateDamageGeo (PREVIEW MANAGER 0x40284A70), 268 instructions (image 0x400D4A70..0x400D4E9C).
// UPGRADED: mods -- updateDamageGeo is hookable
inline int32_t updateDamageGeo(int32_t obj, int32_t targetObj, int32_t nodeIndex, uint8_t* geoData, int32_t damageFlags,
                               int32_t selector) {
    AOM_MOD_HOOK(updateDamageGeo, obj, targetObj, nodeIndex, geoData, damageFlags, selector);
    using namespace vu0;
    using ::kernel::ps2mem::ps2ptr;
    // 0x40310858 (each `lw a1,2136(v0)` is a LO16 against MANAGER section 6, base 0x40309A80, addend 0x6DD8)
    // holds the damage-letter type every arm sends.
    alignas(16) float scaledSize[4];
    alignas(16) float nodeMatrix[16];
    alignas(16) float sphereNodePos[4];
    alignas(16) float nodeQuat[4];
    alignas(16) float sphereNodeQuat[4];
    alignas(16) float nodePos[4];
    alignas(16) float damageSphere[4];
    bool updated = false;  // s6

    // s1: All1Vector (the reloc names it), or targetObj's layout scale at +0x90 (movn @0x40284ad0).
    const float* scale = ::All1Vector;
    if (targetObj != 0) {
        ::manager::LayoutClass* const lc = GetLayoutClass(ps2ptr<uint8_t>(static_cast<uint32_t>(targetObj)));
        if (lc != nullptr)
            scale = &lc->scale[0];
    }

    const ::manager::ObjectAnimationFrame* const frame =
        reinterpret_cast<const ::manager::ObjectAnimationFrame*>(geoData);
    if (selector == kAnimTrackDamage) {
        uint8_t* const localCenter = geoData + 16;
        if (!(0.001f < frame->damage.size[1]))  // 0x3A83126E, c.olt.s @0x40284af4
            return 0;
        store(scaledSize,
              vmove_xyz(load(frame->damage.size), vmul(load(frame->damage.size), load(scale))));  // vmul.xyz
        ::manager::LayoutClass* const objLayout = GetLayoutClass(ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
        ::manager::LayoutClass* const targetLayout = GetLayoutClass(ps2ptr<uint8_t>(static_cast<uint32_t>(targetObj)));
        uint8_t* const posOut = ps2ptr<uint8_t>(objLayout->posPtr.addr);  // s1

        const uint8_t* rows;  // s0
        if (nodeIndex > 0 && (nodeIndex & ::manager::kMotionOptionNode) == 0) {
            rows = reinterpret_cast<const uint8_t*>(&targetLayout->nodeMatrices4.get()[nodeIndex]);
        } else {
            GetMotionNodeQuaternionPosToolCoord(sphereNodeQuat, sphereNodePos, targetObj, nodeIndex,
                                                1);  // jal @0x40284b64
            vec4f r0, r1, r2;
            quat_matrix_rows(load(sphereNodeQuat), r0, r1, r2);
            store(nodeMatrix, r0);
            store(&nodeMatrix[4], r1);
            store(&nodeMatrix[8], r2);
            store(&nodeMatrix[12], vmove_w(load(sphereNodePos), VF00));  // vmove.w vf4,vf0
            rows = reinterpret_cast<const uint8_t*>(nodeMatrix);
        }
        store(posOut, mat4_mul_vec4(load(rows), load(rows + 16), load(rows + 32), load(rows + 48), load(localCenter)));

        std::memcpy(damageSphere, posOut, 16);            // lq/sq @0x40284c28/40
        damageSphere[3] = ps2_fmul(scaledSize[1], 0.5f);  // delay slot @0x40284c4c
        updated = true;
        SendDamageLetter(targetObj, ::info()->damageRecvGroup, damageFlags, damageSphere);  // jal @0x40284c48
        return updated;
    }

    uint8_t* const localCenter = geoData + 16;
    if (!(0.001f < frame->scale[1]))  // c.olt.s @0x40284c68
        return 0;
    store(scaledSize, vmove_xyz(load(geoData + 48), vmul(load(geoData + 48), load(scale))));  // vmul.xyz
    ::manager::LayoutClass* const objLayout = GetLayoutClass(ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
    uint8_t* const quatOut = ps2ptr<uint8_t>(objLayout->quatPtr.addr);  // s1
    ::manager::LayoutClass* const targetLayout = GetLayoutClass(ps2ptr<uint8_t>(static_cast<uint32_t>(targetObj)));
    uint8_t* const posOut = ps2ptr<uint8_t>(objLayout->posPtr.addr);  // s4, delay slot

    const uint8_t* quatSrc;  // s0
    const uint8_t* rows;     // a1
    if (nodeIndex < 0 || (nodeIndex > 0 && (nodeIndex & ::manager::kMotionOptionNode) != 0)) {
        GetMotionNodeQuaternionPosToolCoord(nodeQuat, nodePos, targetObj, nodeIndex, 1);  // jal @0x40284cfc
        vec4f r0, r1, r2;
        quat_matrix_rows(load(nodeQuat), r0, r1, r2);
        store(nodeMatrix, r0);
        store(&nodeMatrix[4], r1);
        store(&nodeMatrix[8], r2);
        store(&nodeMatrix[12], vmove_w(load(nodePos), VF00));  // vmove.w vf4,vf0
        quatSrc = reinterpret_cast<const uint8_t*>(nodeQuat);
        rows = reinterpret_cast<const uint8_t*>(nodeMatrix);
    } else {
        quatSrc = ps2ptr<uint8_t>(targetLayout->nodeQuats.addr) + (nodeIndex << 4);
        rows = reinterpret_cast<const uint8_t*>(&targetLayout->nodeMatrices4.get()[nodeIndex]);
    }
    // The Hamilton block (vf11 = *s0, vf12 = *(geo+32)) is quat_mul(vf12, vf11).
    store(quatOut, quat_mul(load(geoData + 32), load(quatSrc)));
    {
        const vec4f q = load(quatOut);
        vec4f n = vmul(q, q);
        n.x = vaddbc_y(n, n).x;
        n.x = vaddbc_z(n, n).x;
        n.x = vaddbc_w(n, n).x;
        store(quatOut, vmulq(q, vrsqrt(VF00.w, n.x)));  // vrsqrt Q,vf0w,vf15x; vmulq.xyzw
    }
    store(posOut, mat4_mul_vec4(load(rows), load(rows + 16), load(rows + 32), load(rows + 48), load(localCenter)));

    const int32_t letterType = ::info()->damageRecvGroup;
    if (selector == kAnimTrackDamageCylinder) {
        SendDamageCylinderLetter(targetObj, letterType, damageFlags, reinterpret_cast<float*>(posOut),
                                 reinterpret_cast<float*>(quatOut), scaledSize);  // jal @0x40284e60
    } else if (selector == kAnimTrackDamageBox) {
        SendDamageBoxLetter(targetObj, letterType, damageFlags, reinterpret_cast<float*>(posOut),
                            reinterpret_cast<float*>(quatOut), scaledSize);  // jal @0x40284e34
    }
    updated = true;  // every path sets s6 = 1, the bnel @0x40284e14 in its likely delay slot
    return updated;
}

}  // namespace manager
