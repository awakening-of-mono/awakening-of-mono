#pragma once
#include "script_conditions_path_decls.h"
#include "../../../kernel/math/ios_math_constants.h"  // ::ZeroPoint {0,0,0,1} — the reloc-named constant
#include <cstring>
#include "../../../manager/character/character_class_struct.h"
#include "../../../manager/geometry/layout_class_struct.h"
#include "../scr_data_ctrl_work_struct.h"

namespace manager {
int64_t ClipCollisionDirectCallBack(int32_t* out, float* pos, float* ray, int32_t params,
                                    int32_t (*filterCb)(void*, void*),
                                    int32_t (*preCb)(void*, void*, void*, void*, float),
                                    int32_t (*sweepCb)(void*, void*, void*), int32_t (*recCb)(void*, void*),
                                    void* userArg);
}  // namespace manager

namespace gamecore {
// GAMECORE 0x4013BA20, the filterCb all three call sites install (script/scr_condition_send_damage.h).
inline int32_t rejectSameObjFilter(void* obj, void* excludeObj);
}  // namespace gamecore

namespace gamecore {

// Exact port of SCRConditionRootAnglePlayerWorldXZ (RETAIL GAMECORE 0x4021EB48)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401FC888 -- script control work and character class offsets; degrees times pi/180 (0x3C8EFA35)
// UPGRADED: mods -- SCRConditionRootAnglePlayerWorldXZ is hookable
inline int32_t SCRConditionRootAnglePlayerWorldXZ(float minDeg, float maxDeg, int32_t entity) {
    AOM_MOD_HOOK(SCRConditionRootAnglePlayerWorldXZ, minDeg, maxDeg, entity);
#include "../../../kernel/math/vu0_intrinsics.h"
    using namespace vu0;

    ::gamecore::SCRDataCtrlWork* s2 =
        getSCRDataCtrlWork(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(entity)));
    ::manager::LayoutClass* parentObj =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(entity)));
    uint8_t* quatData =
        reinterpret_cast<uint8_t*>(&reinterpret_cast<::manager::CharacterClass*>(
                                        reinterpret_cast<uint8_t*>(::manager::GetCharacterClass(
                                            ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(entity)))))
                                        ->rootQuaternion);

    // +0x134/+0x138 are 4-byte PS2 pointer fields (`lw`): a host 8-byte read
    // would carry the neighbouring field in its upper word.
    uint8_t* colGeom = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(parentObj->posPtr.addr));

    // Rows of the quaternion held inline in the character class, row 3 = the position with
    // w = 1; then inverted in place -- 3x3 transposed (pextlw/pcpyld, vf0 as the 4th row),
    // translation -row3 through it, w forced to 1.
    vec4f r0, r1, r2;
    quat_matrix_rows(load(quatData), r0, r1, r2);
    vec4f negT = vmulbc_xyz_x(vmove_w(load(colGeom), VF00), vsubbc_w(VF00, VF00));
    negT.w = vsub(negT, negT).w;
    const vec4f inv0 = {r0.x, r1.x, r2.x, VF00.x};
    const vec4f inv1 = {r0.y, r1.y, r2.y, VF00.y};
    const vec4f inv2 = {r0.z, r1.z, r2.z, VF00.z};
    vec4f inv3 = mat4_mul_vec4(inv0, inv1, inv2, VF00, negT);
    inv3.w = vsub(inv3, inv3).w;
    inv3.w = vadd(inv3, VF00).w;

    // A four-byte PS2 pointer word (`lw`).
    ::manager::LayoutClass* playerData = s2->playerLayout.get();
    uint8_t* playerPos = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(playerData->posPtr.addr));
    vec4f transformed = mat4_mul_vec4(inv0, inv1, inv2, inv3, load(playerPos));
    transformed.y = 0.0f;
    transformed = vmove_xyz(transformed, vmulq(transformed, vrsqrt(VF00.w, dot3(transformed, transformed))));

    // atan2(x, z) to get yaw angle
    float angle = ::kernel::iosGetATan2fExact(transformed.x, transformed.z);

    constexpr std::uint32_t kDegToRadBits = 0x3c8efa35u;
    float degToRad;
    std::memcpy(&degToRad, &kDegToRadBits, sizeof degToRad);
    float f20_rad = ps2_fmul(minDeg, degToRad);
    if (!(f20_rad <= angle)) {
        return 0;
    }
    float f21_rad = ps2_fmul(maxDeg, degToRad);
    return (angle <= f21_rad) ? 1 : 0;
}

// Exact port of SCRConditionSendDamageToCollisionObject2 (RETAIL GAMECORE 0x4013F740)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4013A310 -- script control work offsets; the angle threshold times pi/180 (0x3C8EFA35)
// UPGRADED: mods -- SCRConditionSendDamageToCollisionObject2 is hookable
//   UNRECOVERABLE: PS2 EABI draws GPR and FP argument registers from independent pools,
//   so the interleaving of int/float parameters is undecidable from the bytes.
//   Kept as (float angleThreshold, float lateralOffset, float forwardDistance,
//   int32_t entity, uint32_t attrMask, uint32_t attrValue) to match existing call sites.
inline int32_t SCRConditionSendDamageToCollisionObject2(float angleThreshold,   // f12 -> f20
                                                        float lateralOffset,    // f13 (negated to f1 for left offset)
                                                        float forwardDistance,  // f14
                                                        int32_t entity,         // a0 -> s4
                                                        uint32_t attrMask,      // t0 -> s5
                                                        uint32_t attrValue) {   // t1 -> s7
    AOM_MOD_HOOK(SCRConditionSendDamageToCollisionObject2, angleThreshold, lateralOffset, forwardDistance, entity,
                 attrMask, attrValue);
    using namespace vu0;

    float negLateral = -lateralOffset;
    // Stack frame: sp+96  = center (0, 0, forwardDistance, 1)
    //              sp+112 = right  (lateralOffset, 0, forwardDistance, 1)
    //              sp+128 = left   (-lateralOffset, 0, forwardDistance, 1)
    alignas(16) float centerOffset[4] = {0.0f, 0.0f, forwardDistance, 1.0f};
    alignas(16) float rightOffset[4] = {lateralOffset, 0.0f, forwardDistance, 1.0f};
    alignas(16) float leftOffset[4] = {negLateral, 0.0f, forwardDistance, 1.0f};

    const float* const s2_zeroPoint = ::ZeroPoint;

    // Stack layout: sp+16 = scratch (80 bytes), sp+144 = matrix (64 bytes),
    //               sp+208 = transformedGlobal, sp+224 = transformedOffset
    // Low-4GB arena: scratch goes out as a 4-byte word.
    static thread_local const std::uintptr_t s_scratch = ::kernel::ps2mem::createPartition(sizeof(uint8_t) * 80, 0x10);
    uint8_t* const scratch = reinterpret_cast<uint8_t*>(s_scratch);
    alignas(16) float matrix[16];            // sp+144
    alignas(16) float transformedGlobal[4];  // sp+208 = s1
    alignas(16) float transformedOffset[4];  // sp+224 = s0

    ::manager::LayoutClass* layoutClass =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(entity)));

    // ====== ITERATION 1: CENTER RAY ======

    ::manager::LayoutClass* v0_lc = layoutClass;
    uint32_t a1_collGeomAddr = v0_lc->posPtr.addr;
    uint32_t v1_quatAddr = v0_lc->quatPtr.addr;

    {
        vec4f vf12 = {VF00.x + VF00.w, VF00.y + VF00.w, VF00.z + VF00.w, 0.0f};

        vec4f vf11 = load(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(v1_quatAddr)));

        // vmr32.w vf14/vf15/vf16,vf0 — ONLY lane .w written (= vf0.x = 0)
        vec4f vf14 = {0.0f, 0.0f, 0.0f, vmr32(VF00).w};
        vec4f vf15 = {0.0f, 0.0f, 0.0f, vmr32(VF00).w};
        vec4f vf16 = {0.0f, 0.0f, 0.0f, vmr32(VF00).w};

        vec4f ACC = vopmula(vf11, vf12);
        vf11.x = ACC.x + VF00.x * VF00.x;
        vf11.y = ACC.y + VF00.y * VF00.y;
        vf11.z = ACC.z + VF00.z * VF00.z;  // vf11 = (q.y, q.z, q.x, q.w)

        vec4f vf10;
        vf10.x = ACC.x + vf11.x * vf12.x;
        vf10.y = ACC.y + vf11.y * vf12.y;
        vf10.z = ACC.z + vf11.z * vf12.z;
        vf10.w = 0.0f;

        vec4f vf13 = {vf11.x * vf10.x, vf11.y * vf10.y, vf11.z * vf10.z, 0.0f};

        ACC = vopmula(vf11, vf10);
        vf15.x = ACC.x + vf10.x * vf11.w;
        vf15.y = ACC.y + vf10.y * vf11.w;
        vf15.z = ACC.z + vf10.z * vf11.w;
        vf16.x = ACC.x - vf10.x * vf11.w;
        vf16.y = ACC.y - vf10.y * vf11.w;
        vf16.z = ACC.z - vf10.z * vf11.w;

        ACC = vopmula(vf13, vf12);
        vec4f vf17;
        vf17.x = ACC.x + vf13.x * vf12.x;
        vf17.y = ACC.y + vf13.y * vf12.y;
        vf17.z = ACC.z + vf13.z * vf12.z;
        vf17.w = 0.0f;

        ACC = vopmula(vf15, vf12);
        vf15.x = ACC.x + VF00.x * VF00.x;
        vf15.y = ACC.y + VF00.y * VF00.y;
        vf15.z = ACC.z + VF00.z * VF00.z;

        vf14.x = vf12.x - vf17.x;
        vf14.y = vf12.y - vf17.y;
        vf14.z = vf12.z - vf17.z;

        // lane shuffle (each vmove reads current values)
        vf17 = vmove_yz(vf17, vf14);
        vf14 = vmove_y(vf14, vf16);
        vf16 = vmove_y(vf16, vf15);
        vf15 = vmove_y(vf15, vf17);
        vf14 = vmove_z(vf14, vf15);
        vf15 = vmove_z(vf15, vf16);
        vf16 = vmove_z(vf16, vf17);

        // sqc2 vf14/vf15/vf16 to sp+144 (matrix rows 0-2)
        store(reinterpret_cast<uint8_t*>(matrix) + 0, vf14);
        store(reinterpret_cast<uint8_t*>(matrix) + 16, vf15);
        store(reinterpret_cast<uint8_t*>(matrix) + 32, vf16);

        vec4f vf4 = load(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(a1_collGeomAddr)));
        vf4.w = VF00.w;
        store(reinterpret_cast<uint8_t*>(matrix) + 48, vf4);
    }

    // Step 2: transform global direction
    {
        vec4f vf8 = load(s2_zeroPoint);  // lqc2 vf8,0(s2) — ZeroPoint {0,0,0,1}
        // load matrix rows
        vec4f vf14 = load(reinterpret_cast<uint8_t*>(matrix) + 0);
        vec4f vf15 = load(reinterpret_cast<uint8_t*>(matrix) + 16);
        vec4f vf16 = load(reinterpret_cast<uint8_t*>(matrix) + 32);
        vec4f vf17 = load(reinterpret_cast<uint8_t*>(matrix) + 48);
        // mat4×vec4 via vmulabc.x + vmaddabc.y/z + vmaddbc.w chain
        vec4f ACC2 = vmulabc_x(vf14, vf8);
        ACC2 = vmaddabc_y(ACC2, vf15, vf8);
        ACC2 = vmaddabc_z(ACC2, vf16, vf8);
        vec4f vf10_global = vmaddbc_w(ACC2, vf17, vf8);
        store(reinterpret_cast<uint8_t*>(transformedGlobal), vf10_global);
    }

    // Step 3: transform this iteration's offset vector (CENTER)
    {
        vec4f vf8 = load(reinterpret_cast<uint8_t*>(centerOffset));
        vec4f vf14 = load(reinterpret_cast<uint8_t*>(matrix) + 0);
        vec4f vf15 = load(reinterpret_cast<uint8_t*>(matrix) + 16);
        vec4f vf16 = load(reinterpret_cast<uint8_t*>(matrix) + 32);
        vec4f vf17 = load(reinterpret_cast<uint8_t*>(matrix) + 48);
        vec4f ACC3 = vmulabc_x(vf14, vf8);
        ACC3 = vmaddabc_y(ACC3, vf15, vf8);
        ACC3 = vmaddabc_z(ACC3, vf16, vf8);
        vec4f vf10_offset = vmaddbc_w(ACC3, vf17, vf8);
        store(reinterpret_cast<uint8_t*>(transformedOffset), vf10_offset);
    }

    // Steps 4-7; false goes on to the next ray.
    const bool sentRay1 = [&]() {
        // Step 4: collision check
        {
            const ::gamecore::SCRDataCtrlWork* ctrl =
                getSCRDataCtrlWork(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(entity)));
            const uint32_t userArgWord = ctrl->playerObj.addr;
            int64_t v0_hit = ::manager::ClipCollisionDirectCallBack(
                reinterpret_cast<int32_t*>(scratch), transformedGlobal, transformedOffset,
                static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->bossColiGroup)),
                &::gamecore::rejectSameObjFilter, nullptr, nullptr, nullptr,
                reinterpret_cast<void*>(static_cast<uintptr_t>(userArgWord)));
            if (v0_hit == 0) {
                return false;
            }
        }

        // Step 5: attribute mask/value test
        {
            uint64_t v0_attr = nico_GetGeometryPointerAttr(scratch);
            // attribute mask/value logic
            // if (attrMask == -1) v0 = 1; else if (attrValue == -1) v0 = (attr & mask != 0) else v0 = (attr & mask == value)
            bool v0_match;
            if (attrMask == 0xFFFFFFFF) {
                v0_match = true;
            } else {
                uint64_t masked = v0_attr & static_cast<uint64_t>(attrMask);
                if (attrValue == 0xFFFFFFFF) {
                    v0_match = masked != 0;
                } else {
                    v0_match = masked == static_cast<uint64_t>(attrValue);
                }
            }
            if (!v0_match) {
                return false;
            }
        }

        // Step 6: angle check
        {
            ::manager::LayoutClass* layoutClass2 =
                ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(entity)));
            uint32_t v1_quatAddr2 = layoutClass2->quatPtr.addr;

            alignas(16) float forwardRow[4];  // sp+240 = s1
            alignas(16) float hitDir[4];      // sp+256 = s0

            // compute ONE matrix row from quat (direct formula, NOT full rebuild)
            // This is the forward-facing row: {2(qz*qx - qw*qy), 2(qy*qz + qx*qw), 1 - 2(qx^2 + qy^2), 0}
            {
                vec4f vf4 = load(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(v1_quatAddr2)));
                vec4f vf5 = {vf4.x * vf4.x, vf4.y * vf4.y, vf4.z * vf4.z, vf4.w * vf4.w};
                vec4f vf6 = vmr32(vf4);
                vec4f vf7 = {vf6.x * vf4.x, vf6.y * vf4.y, vf6.z * vf4.z, vf6.w * vf4.w};
                vf6 = vmr32(vf6);
                vec4f vf8_q = {vf6.x * vf4.x, vf6.y * vf4.y, vf6.z * vf4.z, vf6.w * vf4.w};
                vf6.z = VF00.x - vf5.x;
                vf6.z = vf6.z - vf5.y;
                vf6.y = vf7.y + vf7.w;
                vf6.x = vf8_q.x - vf8_q.y;
                vf6.w = VF00.w - VF00.w;
                vf5.w = VF00.w + VF00.w;
                vf6.x = vf6.x * vf5.w;
                vf6.y = vf6.y * vf5.w;
                vf6.z = vf6.z * vf5.w;
                vf6.z = vf6.z + VF00.w;
                store(reinterpret_cast<uint8_t*>(forwardRow), vf6);
            }

            // normalize hit direction
            {
                uint32_t a0_collGeom2 = layoutClass2->posPtr.addr;
                uint8_t* v0_scratchPlus64 = scratch + 64;
                // vf7 = scratch[64] - collGeom[0] (hit point - entity pos)
                vec4f vf5_hitPt = load(v0_scratchPlus64);
                vec4f vf6_entPos = load(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(a0_collGeom2)));
                vec4f vf7 = vsub(vf5_hitPt, vf6_entPos);
                store(reinterpret_cast<uint8_t*>(hitDir), vf7);
                // normalize (vmul.xyz vf7,vf5,vf5; dot via vmulabc/vmaddabc/vmaddbc; vrsqrt; vmulq)
                vec4f vf5_load = load(reinterpret_cast<uint8_t*>(hitDir));
                vec4f vf7_sq = {vf5_load.x * vf5_load.x, vf5_load.y * vf5_load.y, vf5_load.z * vf5_load.z, 0.0f};
                // Dot product into vf7.w
                vec4f ACC_dot = vmulabc_x(VF00, vf7_sq);
                ACC_dot = vmaddabc_y(ACC_dot, VF00, vf7_sq);
                vf7_sq.w = vmaddbc_z(ACC_dot, VF00, vf7_sq).w;  // vf7.w = dot
                float Q = vrsqrt(VF00.w, vf7_sq.w);
                vec4f vf5_norm = {vf5_load.x * Q, vf5_load.y * Q, vf5_load.z * Q, vf5_load.w};
                store(reinterpret_cast<uint8_t*>(hitDir), vf5_norm);
            }

            // compute cos(angleThreshold) via iosGetCosf
            float f0_cosThreshold;
            {
                const float kDegToRad = 0x1.1df46ap-6f;  // bit pattern 0x3C8EFA35
                float f12_rad = angleThreshold * kDegToRad;
                f0_cosThreshold = ::kernel::iosGetCosf(f12_rad);
            }

            // dot product of forwardRow and hitDir
            float f1_dot;
            {
                vec4f vf5_fwd = load(reinterpret_cast<uint8_t*>(forwardRow));
                vec4f vf6_hit = load(reinterpret_cast<uint8_t*>(hitDir));
                vec4f vf7_one;
                vf7_one.x = VF00.x + VF00.w;
                vec4f vf6_prod = {vf5_fwd.x * vf6_hit.x, vf5_fwd.y * vf6_hit.y, vf5_fwd.z * vf6_hit.z, 0.0f};
                // dot via vaddabc.x.x + vmaddabc.x.y + vmaddbc.x.z
                vec4f ACC_dot2 = vaddabc_x(VF00, vf6_prod);          // ACC.x = 0 + vf6.x
                ACC_dot2 = vmaddabc_y(ACC_dot2, vf7_one, vf6_prod);  // ACC.x += 1 * vf6.y
                vf6_prod = vmaddbc_z(ACC_dot2, vf7_one, vf6_prod);   // vf6.x = ACC.x + 1 * vf6.z = dot
                f1_dot = vf6_prod.x;
            }

            if (!(f0_cosThreshold < f1_dot)) {
                return false;
            }
        }

        // Step 7: send damage and return 1
        {
            uint64_t v0_targetObj =
                ::manager::GetGeometryPointerObject(reinterpret_cast<::manager::GeometryPointer*>(scratch));
            ::manager::SendCharaAttackMsg(0.0f, entity, static_cast<std::int32_t>(v0_targetObj),
                                          reinterpret_cast<::manager::GeometryPointer*>(scratch),
                                          ::manager::kDamageWeaponNone);
            return true;
        }
    }();
    if (sentRay1)
        return 1;

    // ====== ITERATION 2: RIGHT RAY ======

    layoutClass = ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(entity)));

    // Reload addresses
    v0_lc = layoutClass;
    uint32_t a1_collGeomAddr2 = v0_lc->posPtr.addr;
    uint32_t v1_quatAddr_i2 = v0_lc->quatPtr.addr;

    // Step 1: quaternion -> 3x3 matrix (structurally identical to iter1)
    {
        vec4f vf12 = {VF00.x + VF00.w, VF00.y + VF00.w, VF00.z + VF00.w, 0.0f};
        vec4f vf11 = load(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(v1_quatAddr_i2)));
        vec4f vf14 = {0.0f, 0.0f, 0.0f, vmr32(VF00).w};
        vec4f vf15 = {0.0f, 0.0f, 0.0f, vmr32(VF00).w};
        vec4f vf16 = {0.0f, 0.0f, 0.0f, vmr32(VF00).w};

        vec4f ACC = vopmula(vf11, vf12);
        vf11.x = ACC.x + VF00.x * VF00.x;
        vf11.y = ACC.y + VF00.y * VF00.y;
        vf11.z = ACC.z + VF00.z * VF00.z;

        vec4f vf10;
        vf10.x = ACC.x + vf11.x * vf12.x;
        vf10.y = ACC.y + vf11.y * vf12.y;
        vf10.z = ACC.z + vf11.z * vf12.z;
        vf10.w = 0.0f;

        vec4f vf13 = {vf11.x * vf10.x, vf11.y * vf10.y, vf11.z * vf10.z, 0.0f};

        ACC = vopmula(vf11, vf10);
        vf15.x = ACC.x + vf10.x * vf11.w;
        vf15.y = ACC.y + vf10.y * vf11.w;
        vf15.z = ACC.z + vf10.z * vf11.w;
        vf16.x = ACC.x - vf10.x * vf11.w;
        vf16.y = ACC.y - vf10.y * vf11.w;
        vf16.z = ACC.z - vf10.z * vf11.w;

        ACC = vopmula(vf13, vf12);
        vec4f vf17;
        vf17.x = ACC.x + vf13.x * vf12.x;
        vf17.y = ACC.y + vf13.y * vf12.y;
        vf17.z = ACC.z + vf13.z * vf12.z;
        vf17.w = 0.0f;

        ACC = vopmula(vf15, vf12);
        vf15.x = ACC.x + VF00.x * VF00.x;
        vf15.y = ACC.y + VF00.y * VF00.y;
        vf15.z = ACC.z + VF00.z * VF00.z;

        vf14.x = vf12.x - vf17.x;
        vf14.y = vf12.y - vf17.y;
        vf14.z = vf12.z - vf17.z;

        vf17 = vmove_yz(vf17, vf14);
        vf14 = vmove_y(vf14, vf16);
        vf16 = vmove_y(vf16, vf15);
        vf15 = vmove_y(vf15, vf17);
        vf14 = vmove_z(vf14, vf15);
        vf15 = vmove_z(vf15, vf16);
        vf16 = vmove_z(vf16, vf17);

        store(reinterpret_cast<uint8_t*>(matrix) + 0, vf14);
        store(reinterpret_cast<uint8_t*>(matrix) + 16, vf15);
        store(reinterpret_cast<uint8_t*>(matrix) + 32, vf16);

        vec4f vf4 = load(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(a1_collGeomAddr2)));
        vf4.w = VF00.w;
        store(reinterpret_cast<uint8_t*>(matrix) + 48, vf4);
    }

    // Step 2: transform global direction
    {
        vec4f vf8 = load(s2_zeroPoint);  // lqc2 vf8,0(s2) — ZeroPoint {0,0,0,1}
        vec4f vf14 = load(reinterpret_cast<uint8_t*>(matrix) + 0);
        vec4f vf15 = load(reinterpret_cast<uint8_t*>(matrix) + 16);
        vec4f vf16 = load(reinterpret_cast<uint8_t*>(matrix) + 32);
        vec4f vf17 = load(reinterpret_cast<uint8_t*>(matrix) + 48);
        vec4f ACC2 = vmulabc_x(vf14, vf8);
        ACC2 = vmaddabc_y(ACC2, vf15, vf8);
        ACC2 = vmaddabc_z(ACC2, vf16, vf8);
        vec4f vf10_global2 = vmaddbc_w(ACC2, vf17, vf8);
        store(reinterpret_cast<uint8_t*>(transformedGlobal), vf10_global2);
    }

    // Step 3: transform RIGHT offset vector (sp+112)
    {
        vec4f vf8 = load(reinterpret_cast<uint8_t*>(rightOffset));
        vec4f vf14 = load(reinterpret_cast<uint8_t*>(matrix) + 0);
        vec4f vf15 = load(reinterpret_cast<uint8_t*>(matrix) + 16);
        vec4f vf16 = load(reinterpret_cast<uint8_t*>(matrix) + 32);
        vec4f vf17 = load(reinterpret_cast<uint8_t*>(matrix) + 48);
        vec4f ACC3 = vmulabc_x(vf14, vf8);
        ACC3 = vmaddabc_y(ACC3, vf15, vf8);
        ACC3 = vmaddabc_z(ACC3, vf16, vf8);
        vec4f vf10_offset2 = vmaddbc_w(ACC3, vf17, vf8);
        store(reinterpret_cast<uint8_t*>(transformedOffset), vf10_offset2);
    }

    // Steps 4-7; false goes on to the next ray.
    const bool sentRay2 = [&]() {
        // Step 4: collision check
        {
            const ::gamecore::SCRDataCtrlWork* ctrl2 =
                getSCRDataCtrlWork(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(entity)));
            const uint32_t userArgWord2 = ctrl2->playerObj.addr;
            int64_t v0_hit2 = ::manager::ClipCollisionDirectCallBack(
                reinterpret_cast<int32_t*>(scratch), transformedGlobal, transformedOffset,
                static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->bossColiGroup)),
                &::gamecore::rejectSameObjFilter, nullptr, nullptr, nullptr,
                reinterpret_cast<void*>(static_cast<uintptr_t>(userArgWord2)));
            if (v0_hit2 == 0) {
                return false;
            }
        }

        // Step 5: attribute test
        {
            uint64_t v0_attr2 = nico_GetGeometryPointerAttr(scratch);
            bool v0_match2;
            if (attrMask == 0xFFFFFFFF) {
                v0_match2 = true;
            } else {
                uint64_t masked = v0_attr2 & static_cast<uint64_t>(attrMask);
                if (attrValue == 0xFFFFFFFF) {
                    v0_match2 = masked != 0;
                } else {
                    v0_match2 = masked == static_cast<uint64_t>(attrValue);
                }
            }
            if (!v0_match2) {
                return false;
            }
        }

        // Step 6: angle check
        {
            ::manager::LayoutClass* layoutClass3 =
                ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(entity)));
            uint32_t v1_quatAddr3 = layoutClass3->quatPtr.addr;

            alignas(16) float forwardRow2[4];
            alignas(16) float hitDir2[4];

            {
                vec4f vf4 = load(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(v1_quatAddr3)));
                vec4f vf5 = {vf4.x * vf4.x, vf4.y * vf4.y, vf4.z * vf4.z, vf4.w * vf4.w};
                vec4f vf6 = vmr32(vf4);
                vec4f vf7 = {vf6.x * vf4.x, vf6.y * vf4.y, vf6.z * vf4.z, vf6.w * vf4.w};
                vf6 = vmr32(vf6);
                vec4f vf8_q2 = {vf6.x * vf4.x, vf6.y * vf4.y, vf6.z * vf4.z, vf6.w * vf4.w};
                vf6.z = VF00.x - vf5.x;
                vf6.z = vf6.z - vf5.y;
                vf6.y = vf7.y + vf7.w;
                vf6.x = vf8_q2.x - vf8_q2.y;
                vf6.w = VF00.w - VF00.w;
                vf5.w = VF00.w + VF00.w;
                vf6.x = vf6.x * vf5.w;
                vf6.y = vf6.y * vf5.w;
                vf6.z = vf6.z * vf5.w;
                vf6.z = vf6.z + VF00.w;
                store(reinterpret_cast<uint8_t*>(forwardRow2), vf6);
            }

            {
                uint32_t a0_collGeom3 = layoutClass3->posPtr.addr;
                // `scratch` is a HOST stack buffer, so its address is 64-bit: truncating it to
                // uint32_t and re-widening produced a garbage pointer (and the cast itself was
                // ill-formed, C2440).  s6 is sp+0x10 and this is s6+0x40 -- pointer arithmetic.
                uint8_t* v0_scratchPlus64_2 = scratch + 64;
                vec4f vf5_hitPt2 = load(v0_scratchPlus64_2);
                vec4f vf6_entPos2 = load(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(a0_collGeom3)));
                vec4f vf7_2 = vsub(vf5_hitPt2, vf6_entPos2);
                store(reinterpret_cast<uint8_t*>(hitDir2), vf7_2);
                vec4f vf5_load2 = load(reinterpret_cast<uint8_t*>(hitDir2));
                vec4f vf7_sq2 = {vf5_load2.x * vf5_load2.x, vf5_load2.y * vf5_load2.y, vf5_load2.z * vf5_load2.z, 0.0f};
                vec4f ACC_dot_i2 = vmulabc_x(VF00, vf7_sq2);
                ACC_dot_i2 = vmaddabc_y(ACC_dot_i2, VF00, vf7_sq2);
                vf7_sq2.w = vmaddbc_z(ACC_dot_i2, VF00, vf7_sq2).w;
                float Q2 = vrsqrt(VF00.w, vf7_sq2.w);
                vec4f vf5_norm2 = {vf5_load2.x * Q2, vf5_load2.y * Q2, vf5_load2.z * Q2, vf5_load2.w};
                store(reinterpret_cast<uint8_t*>(hitDir2), vf5_norm2);
            }

            float f0_cosThreshold2;
            {
                const float kDegToRad = 0x1.1df46ap-6f;  // bit pattern 0x3C8EFA35
                float f12_rad2 = angleThreshold * kDegToRad;
                f0_cosThreshold2 = ::kernel::iosGetCosf(f12_rad2);
            }

            float f1_dot2;
            {
                vec4f vf5_fwd2 = load(reinterpret_cast<uint8_t*>(forwardRow2));
                vec4f vf6_hit2 = load(reinterpret_cast<uint8_t*>(hitDir2));
                vec4f vf7_one2;
                vf7_one2.x = VF00.x + VF00.w;
                vec4f vf6_prod2 = {vf5_fwd2.x * vf6_hit2.x, vf5_fwd2.y * vf6_hit2.y, vf5_fwd2.z * vf6_hit2.z, 0.0f};
                vec4f ACC_dot2_i2 = vaddabc_x(VF00, vf6_prod2);
                ACC_dot2_i2 = vmaddabc_y(ACC_dot2_i2, vf7_one2, vf6_prod2);
                vf6_prod2 = vmaddbc_z(ACC_dot2_i2, vf7_one2, vf6_prod2);
                f1_dot2 = vf6_prod2.x;
            }

            if (!(f0_cosThreshold2 < f1_dot2)) {
                return false;
            }
        }

        // Step 7: send damage and return 1
        {
            uint64_t v0_targetObj2 =
                ::manager::GetGeometryPointerObject(reinterpret_cast<::manager::GeometryPointer*>(scratch));
            ::manager::SendCharaAttackMsg(0.0f, entity, static_cast<std::int32_t>(v0_targetObj2),
                                          reinterpret_cast<::manager::GeometryPointer*>(scratch),
                                          ::manager::kDamageWeaponNone);
            return true;
        }
    }();
    if (sentRay2)
        return 1;

    // ====== ITERATION 3: LEFT RAY ======

    layoutClass = ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(entity)));

    // Reload addresses
    v0_lc = layoutClass;
    uint32_t a1_collGeomAddr3 = v0_lc->posPtr.addr;
    uint32_t v1_quatAddr_i3 = v0_lc->quatPtr.addr;

    // Step 1: quaternion -> 3x3 matrix (structurally identical)
    {
        vec4f vf12 = {VF00.x + VF00.w, VF00.y + VF00.w, VF00.z + VF00.w, 0.0f};
        vec4f vf11 = load(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(v1_quatAddr_i3)));
        vec4f vf14 = {0.0f, 0.0f, 0.0f, vmr32(VF00).w};
        vec4f vf15 = {0.0f, 0.0f, 0.0f, vmr32(VF00).w};
        vec4f vf16 = {0.0f, 0.0f, 0.0f, vmr32(VF00).w};

        vec4f ACC = vopmula(vf11, vf12);
        vf11.x = ACC.x + VF00.x * VF00.x;
        vf11.y = ACC.y + VF00.y * VF00.y;
        vf11.z = ACC.z + VF00.z * VF00.z;

        vec4f vf10;
        vf10.x = ACC.x + vf11.x * vf12.x;
        vf10.y = ACC.y + vf11.y * vf12.y;
        vf10.z = ACC.z + vf11.z * vf12.z;
        vf10.w = 0.0f;

        vec4f vf13 = {vf11.x * vf10.x, vf11.y * vf10.y, vf11.z * vf10.z, 0.0f};

        ACC = vopmula(vf11, vf10);
        vf15.x = ACC.x + vf10.x * vf11.w;
        vf15.y = ACC.y + vf10.y * vf11.w;
        vf15.z = ACC.z + vf10.z * vf11.w;
        vf16.x = ACC.x - vf10.x * vf11.w;
        vf16.y = ACC.y - vf10.y * vf11.w;
        vf16.z = ACC.z - vf10.z * vf11.w;

        ACC = vopmula(vf13, vf12);
        vec4f vf17;
        vf17.x = ACC.x + vf13.x * vf12.x;
        vf17.y = ACC.y + vf13.y * vf12.y;
        vf17.z = ACC.z + vf13.z * vf12.z;
        vf17.w = 0.0f;

        ACC = vopmula(vf15, vf12);
        vf15.x = ACC.x + VF00.x * VF00.x;
        vf15.y = ACC.y + VF00.y * VF00.y;
        vf15.z = ACC.z + VF00.z * VF00.z;

        vf14.x = vf12.x - vf17.x;
        vf14.y = vf12.y - vf17.y;
        vf14.z = vf12.z - vf17.z;

        vf17 = vmove_yz(vf17, vf14);
        vf14 = vmove_y(vf14, vf16);
        vf16 = vmove_y(vf16, vf15);
        vf15 = vmove_y(vf15, vf17);
        vf14 = vmove_z(vf14, vf15);
        vf15 = vmove_z(vf15, vf16);
        vf16 = vmove_z(vf16, vf17);

        store(reinterpret_cast<uint8_t*>(matrix) + 0, vf14);
        store(reinterpret_cast<uint8_t*>(matrix) + 16, vf15);
        store(reinterpret_cast<uint8_t*>(matrix) + 32, vf16);

        vec4f vf4 = load(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(a1_collGeomAddr3)));
        vf4.w = VF00.w;
        store(reinterpret_cast<uint8_t*>(matrix) + 48, vf4);
    }

    // Step 2: transform global direction
    {
        vec4f vf8 = load(s2_zeroPoint);  // lqc2 vf8,0(s2) — ZeroPoint {0,0,0,1}
        vec4f vf14 = load(reinterpret_cast<uint8_t*>(matrix) + 0);
        vec4f vf15 = load(reinterpret_cast<uint8_t*>(matrix) + 16);
        vec4f vf16 = load(reinterpret_cast<uint8_t*>(matrix) + 32);
        vec4f vf17 = load(reinterpret_cast<uint8_t*>(matrix) + 48);
        vec4f ACC2 = vmulabc_x(vf14, vf8);
        ACC2 = vmaddabc_y(ACC2, vf15, vf8);
        ACC2 = vmaddabc_z(ACC2, vf16, vf8);
        vec4f vf10_global3 = vmaddbc_w(ACC2, vf17, vf8);
        store(reinterpret_cast<uint8_t*>(transformedGlobal), vf10_global3);
    }

    // Step 3: transform LEFT offset vector (sp+128)
    {
        vec4f vf8 = load(reinterpret_cast<uint8_t*>(leftOffset));
        vec4f vf14 = load(reinterpret_cast<uint8_t*>(matrix) + 0);
        vec4f vf15 = load(reinterpret_cast<uint8_t*>(matrix) + 16);
        vec4f vf16 = load(reinterpret_cast<uint8_t*>(matrix) + 32);
        vec4f vf17 = load(reinterpret_cast<uint8_t*>(matrix) + 48);
        vec4f ACC3 = vmulabc_x(vf14, vf8);
        ACC3 = vmaddabc_y(ACC3, vf15, vf8);
        ACC3 = vmaddabc_z(ACC3, vf16, vf8);
        vec4f vf10_offset3 = vmaddbc_w(ACC3, vf17, vf8);
        store(reinterpret_cast<uint8_t*>(transformedOffset), vf10_offset3);
    }

    // Step 4: collision check
    {
        const ::gamecore::SCRDataCtrlWork* ctrl3 =
            getSCRDataCtrlWork(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(entity)));
        const uint32_t userArgWord3 = ctrl3->playerObj.addr;
        int64_t v0_hit3 = ::manager::ClipCollisionDirectCallBack(
            reinterpret_cast<int32_t*>(scratch), transformedGlobal, transformedOffset,
            static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->bossColiGroup)),
            &::gamecore::rejectSameObjFilter, nullptr, nullptr, nullptr,
            reinterpret_cast<void*>(static_cast<uintptr_t>(userArgWord3)));
        if (v0_hit3 == 0) {
            return 0;
        }
    }

    // Step 5: attribute test
    {
        uint64_t v0_attr3 = nico_GetGeometryPointerAttr(scratch);
        bool v0_match3;
        if (attrMask == 0xFFFFFFFF) {
            v0_match3 = true;
        } else {
            uint64_t masked = v0_attr3 & static_cast<uint64_t>(attrMask);
            if (attrValue == 0xFFFFFFFF) {
                v0_match3 = masked != 0;
            } else {
                v0_match3 = masked == static_cast<uint64_t>(attrValue);
            }
        }
        if (!v0_match3) {
            return 0;
        }
    }

    // Step 6: angle check
    {
        ::manager::LayoutClass* layoutClass4 =
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(entity)));
        uint32_t v1_quatAddr4 = layoutClass4->quatPtr.addr;

        alignas(16) float forwardRow3[4];
        alignas(16) float hitDir3[4];

        {
            vec4f vf4 = load(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(v1_quatAddr4)));
            vec4f vf5 = {vf4.x * vf4.x, vf4.y * vf4.y, vf4.z * vf4.z, vf4.w * vf4.w};
            vec4f vf6 = vmr32(vf4);
            vec4f vf7 = {vf6.x * vf4.x, vf6.y * vf4.y, vf6.z * vf4.z, vf6.w * vf4.w};
            vf6 = vmr32(vf6);
            vec4f vf8_q3 = {vf6.x * vf4.x, vf6.y * vf4.y, vf6.z * vf4.z, vf6.w * vf4.w};
            vf6.z = VF00.x - vf5.x;
            vf6.z = vf6.z - vf5.y;
            vf6.y = vf7.y + vf7.w;
            vf6.x = vf8_q3.x - vf8_q3.y;
            vf6.w = VF00.w - VF00.w;
            vf5.w = VF00.w + VF00.w;
            vf6.x = vf6.x * vf5.w;
            vf6.y = vf6.y * vf5.w;
            vf6.z = vf6.z * vf5.w;
            vf6.z = vf6.z + VF00.w;
            store(reinterpret_cast<uint8_t*>(forwardRow3), vf6);
        }

        {
            uint32_t a0_collGeom4 = layoutClass4->posPtr.addr;
            // `scratch` is a HOST stack buffer, so its address is 64-bit: truncating it to
            // uint32_t and re-widening produced a garbage pointer (and the cast itself was
            // ill-formed, C2440).  s6 is sp+0x10 and this is s6+0x40 -- pointer arithmetic.
            uint8_t* v0_scratchPlus64_3 = scratch + 64;
            vec4f vf5_hitPt3 = load(v0_scratchPlus64_3);
            vec4f vf6_entPos3 = load(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(a0_collGeom4)));
            vec4f vf7_3 = vsub(vf5_hitPt3, vf6_entPos3);
            store(reinterpret_cast<uint8_t*>(hitDir3), vf7_3);
            vec4f vf5_load3 = load(reinterpret_cast<uint8_t*>(hitDir3));
            vec4f vf7_sq3 = {vf5_load3.x * vf5_load3.x, vf5_load3.y * vf5_load3.y, vf5_load3.z * vf5_load3.z, 0.0f};
            vec4f ACC_dot_i3 = vmulabc_x(VF00, vf7_sq3);
            ACC_dot_i3 = vmaddabc_y(ACC_dot_i3, VF00, vf7_sq3);
            vf7_sq3.w = vmaddbc_z(ACC_dot_i3, VF00, vf7_sq3).w;
            float Q3 = vrsqrt(VF00.w, vf7_sq3.w);
            vec4f vf5_norm3 = {vf5_load3.x * Q3, vf5_load3.y * Q3, vf5_load3.z * Q3, vf5_load3.w};
            store(reinterpret_cast<uint8_t*>(hitDir3), vf5_norm3);
        }

        float f0_cosThreshold3;
        {
            const float kDegToRad = 0x1.1df46ap-6f;  // bit pattern 0x3C8EFA35
            float f12_rad3 = angleThreshold * kDegToRad;
            f0_cosThreshold3 = ::kernel::iosGetCosf(f12_rad3);
        }

        float f1_dot3;
        {
            vec4f vf5_fwd3 = load(reinterpret_cast<uint8_t*>(forwardRow3));
            vec4f vf6_hit3 = load(reinterpret_cast<uint8_t*>(hitDir3));
            vec4f vf7_one3;
            vf7_one3.x = VF00.x + VF00.w;
            vec4f vf6_prod3 = {vf5_fwd3.x * vf6_hit3.x, vf5_fwd3.y * vf6_hit3.y, vf5_fwd3.z * vf6_hit3.z, 0.0f};
            vec4f ACC_dot2_i3 = vaddabc_x(VF00, vf6_prod3);
            ACC_dot2_i3 = vmaddabc_y(ACC_dot2_i3, vf7_one3, vf6_prod3);
            vf6_prod3 = vmaddbc_z(ACC_dot2_i3, vf7_one3, vf6_prod3);
            f1_dot3 = vf6_prod3.x;
        }

        if (!(f0_cosThreshold3 < f1_dot3)) {
            // Angle fails, return 0
            return 0;
        }
    }

    // Step 7: send damage and return 1
    {
        uint64_t v0_targetObj3 =
            ::manager::GetGeometryPointerObject(reinterpret_cast<::manager::GeometryPointer*>(scratch));
        ::manager::SendCharaAttackMsg(0.0f, entity, static_cast<std::int32_t>(v0_targetObj3),
                                      reinterpret_cast<::manager::GeometryPointer*>(scratch),
                                      ::manager::kDamageWeaponNone);
        return 1;
    }

    // epilogue (restore registers, return)
    // Unreachable: all paths above return explicitly
}

}  // namespace gamecore
